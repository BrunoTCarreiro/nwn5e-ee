// The Floating Disk's part and texture reading (#39), moved out of build.js so the VFX Bench's Composer reads the same
// way: a part's meshes in its model's space (a game model, a weapon's pieces, a model file of yours, or a shape), a
// texture found in the game or beside a part's file, and a dyed texture (one the game has only as a PLT) baked from the
// game's palettes. Node only: it runs the mesh reader (mdlmesh.exe, README.md).
//
//   const R = require("./reader.js");
//   const exe = R.ensureReader({ repo, reader });
//   const rd = R.create({ game, core, gameData, reader: exe });   // core: the bench's core.js; gameData: spell_bench\game_data.js
//   rd.part(part)  rd.findTexture(name, besideDirs)  rd.image(name, besideDirs)  rd.pltOnly(name)  rd.bake(plt, colours)  rd.close()
"use strict";
const fs = require("fs");
const os = require("os");
const path = require("path");
const { execFileSync } = require("child_process");
const F = require("./floatdisk.js");

// The mesh reader: `reader` when given (it must exist), else <repo>\build\floatdisk\mdlmesh.exe, built by
// build_mdlmesh.bat (VS 2019 Build Tools, as build.bat) when it's missing or older than its sources. `log` says so.
function ensureReader({ repo, reader, log = console.log }) {
  const own = path.join(repo, "build", "floatdisk", "mdlmesh.exe");
  const need = (file, what) => {
    if (!fs.existsSync(file)) throw new Error(`${what} isn't there: ${file}`);
    return file;
  };
  if (reader && path.resolve(reader) !== path.resolve(own)) return need(path.resolve(reader), "the mesh reader (--reader / NWN5E_MDLMESH)");
  const sources = [path.join(__dirname, "mdlmesh.cpp"), path.join(repo, "src", "data", "vfx_model.cpp"), path.join(repo, "src", "data", "vfx_model.h"),
    path.join(repo, "src", "data", "tile_columns.cpp"), path.join(repo, "src", "data", "tile_columns.h")];
  const built = fs.existsSync(own) ? fs.statSync(own).mtimeMs : 0;
  if (built && sources.every((s) => fs.statSync(s).mtimeMs <= built)) return own;
  log(built ? "mdlmesh is older than its sources: rebuilding" : "building mdlmesh (build_mdlmesh.bat)");
  try {
    execFileSync("cmd.exe", ["/d", "/c", path.join(__dirname, "build_mdlmesh.bat")], { stdio: ["ignore", "pipe", "pipe"], windowsHide: true });
  } catch (e) {
    throw new Error("build_mdlmesh.bat failed:\n" + String((e.stdout || "") + (e.stderr || "")).trim());
  }
  return need(own, "mdlmesh after build_mdlmesh.bat");
}

function create({ game, core, gameData, reader }) {
  const res = gameData.resources(game);
  let tmp = null;
  const tmpDir = () => tmp || (tmp = fs.mkdtempSync(path.join(os.tmpdir(), "n5_floatdisk-")));

  // One model's bytes through the reader: its meshes in the model's space.
  const read = (bytes, label) => {
    const dir = tmpDir();
    const file = path.join(dir, "part" + fs.readdirSync(dir).length + ".mdl");
    fs.writeFileSync(file, bytes);
    let text;
    try {
      text = execFileSync(reader, [file], { encoding: "utf8", maxBuffer: 64 << 20, windowsHide: true });
    } catch (e) {
      throw new Error(`${label}: the reader couldn't read it - ${String(e.stderr || e.message).trim()}`);
    }
    return F.modelSpaceMeshes(core.readDraft(text.replace(/\r/g, "")), label);
  };
  const gameModel = (name, label) => {
    const bytes = res(name, 2002);
    if (!bytes) throw new Error(`${label}: no such model in the game (${game})`);
    return read(bytes, name === label ? label : `${label} (${name})`);
  };

  // A part's meshes and box: a game model, a weapon's pieces read one by one and merged, a model file of yours (ASCII -
  // made readable for the reader first - or compiled), or a shape (floatdisk.js makes it from its numbers: no mesh
  // reader; its `textures` too, the soft one files.js's shapeTextures writes). A shape's library texture the game has
  // only as a PLT (a dyed texture) is refused - a shape takes no dyes, so nothing would bake it. -> { meshes, lo, hi }
  function part(p) {
    const label = F.partLabel(p);
    if (p.source.kind === "shape") {
      const t = p.source.shape.texture;
      if (t !== "soft" && t !== "none" && pltOnly(t)) {
        throw new Error(`${label}: texture ${t} is one the game has only as a PLT (a dyed texture); a shape takes no dyes - pick a TGA or DDS`);
      }
      return F.shapeModel(p.source.shape);
    }
    if (p.source.kind === "model") return gameModel(p.source.model, label);
    if (p.source.kind === "models") return F.mergeModels(p.source.models.map((m) => gameModel(m, label)));
    if (!fs.existsSync(p.source.file)) throw new Error(`${label}: no such file (${p.source.file})`);
    let bytes = fs.readFileSync(p.source.file);
    if (bytes.length >= 4 && bytes.readUInt32LE(0) !== 0) bytes = Buffer.from(F.readableAscii(bytes.toString("latin1"), label), "latin1");
    return read(bytes, label);
  }

  // A texture by name: the game's (its archives or ovr\: TGA, DDS or PLT), else beside a part's own file - then shipped
  // beside the models. -> { where: "game" } | { where: "beside", copies: [paths] } | null
  function findTexture(name, besideDirs) {
    if (res(name, 3) || res(name, 2033) || res(name, 6)) return { where: "game" };
    for (const ext of [".tga", ".dds", ".plt"]) if (fs.existsSync(path.join(game, "ovr", name + ext))) return { where: "game" };
    for (const dir of besideDirs) {
      const found = F.texturesBeside(name, fs.existsSync(dir) ? fs.readdirSync(dir) : []);
      if (found.image) return { where: "beside", copies: [found.image, found.txi].filter(Boolean).map((f) => path.join(dir, f)) };
    }
    return null;
  }

  // A texture's pictures, for the bench: the game's (ovr\ first, then its archives: TGA 3, DDS 2033, PLT 6, TXI 2022), else
  // beside a part's file. -> { where, tga, dds, plt (the PLT's bytes, or null), txi } | null
  function image(name, besideDirs) {
    const ovr = (ext) => {
      const file = path.join(game, "ovr", name + ext);
      return fs.existsSync(file) ? fs.readFileSync(file) : null;
    };
    const tga = ovr(".tga") || res(name, 3) || null, dds = ovr(".dds") || res(name, 2033) || null;
    const plt = ovr(".plt") || res(name, 6) || null, txi = ovr(".txi") || res(name, 2022) || null;
    if (tga || dds || plt) return { where: "game", tga, dds, plt, txi: txi ? txi.toString("latin1") : "" };
    for (const dir of besideDirs || []) {
      const found = F.texturesBeside(name, fs.existsSync(dir) ? fs.readdirSync(dir) : []);
      if (!found.image) continue;
      const bytes = fs.readFileSync(path.join(dir, found.image));
      const isDds = found.image.toLowerCase().endsWith(".dds");
      return { where: "beside", tga: isDds ? null : bytes, dds: isDds ? bytes : null, plt: null,
        txi: found.txi ? fs.readFileSync(path.join(dir, found.txi)).toString("latin1") : "" };
    }
    return null;
  }

  // --- dyed textures ------------------------------------------------------------------------------------------------
  // True when the game has `name` only as a PLT (a dyed texture: no TGA, no DDS), as image(name, []) finds it. Kept per name.
  const onlyPlt = new Map();
  function pltOnly(name) {
    const key = String(name).toLowerCase();
    if (!onlyPlt.has(key)) {
      const img = image(key, []);
      onlyPlt.set(key, !!(img && img.plt && !img.tga && !img.dds));
    }
    return onlyPlt.get(key);
  }
  // The game's palettes the bake paints from (floatdisk.js's PLT_PALETTES), read once: name -> its picture, top-down
  // RGBA - the DDS when there is one (core.decodeDds), else the TGA (core.decodeTga).
  let palettes = null;
  function gamePalettes() {
    if (palettes) return palettes;
    const out = {};
    for (const pal of new Set(Object.values(F.PLT_PALETTES))) {
      const img = image(pal, []);
      if (!img || (!img.dds && !img.tga)) throw new Error(`${pal}: no such palette in the game`);
      out[pal] = img.dds ? core.decodeDds(img.dds) : core.decodeTga(img.tga);
    }
    return (palettes = out);
  }
  // A PLT-only texture baked in `colours` (a layer left out is its default) -> { name (F.bakedName), image (top-down
  // RGBA), bytes (its 24-bit TGA) }.
  function bake(plt, colours) {
    const name = String(plt).toLowerCase();
    if (!pltOnly(name)) throw new Error(`${plt}: not a texture the game has only as a PLT`);
    const picture = F.bakePlt(F.readPlt(image(name, []).plt), gamePalettes(), colours);
    return { name: F.bakedName(name, colours), image: picture, bytes: F.tgaBytes(picture) };
  }

  function close() {
    if (tmp) fs.rmSync(tmp, { recursive: true, force: true });
    tmp = null;
  }

  return { res, part, findTexture, image, pltOnly, bake, close };
}

module.exports = { ensureReader, create };
