#!/usr/bin/env node
// The Composer's project generator end to end (build.js, with floatdisk.js and reader.js), on a temporary copy - needs
// the game, prints "skip" without it:
//   node tools\data\composer\check_build.js [--game <folder>] [--tools <nwn5e-tools>]
// The copy is <tmp>\n5_cpbuild-*\tools\data\floatdisk and \composer (the folders) and <tmp>\...\data\files, \rows,
// \looks (empty; build.js's repo root is three folders up from itself), and a saved\ for the spell meshes - so the real
// worktree's data\ and tools\data\composer\ are never written.
"use strict";
const assert = require("assert");
const crypto = require("crypto");
const fs = require("fs");
const os = require("os");
const path = require("path");
const { spawnSync } = require("child_process");
const P = require("./project.js");
const F = require("../floatdisk/floatdisk.js");
const R = require("../floatdisk/reader.js");

const REPO = path.resolve(__dirname, "..", "..", "..");
const argv = process.argv.slice(2);
const option = (name, fallback) => {
  const i = argv.indexOf("--" + name);
  return i >= 0 && i + 1 < argv.length ? argv[i + 1] : fallback;
};
const TOOLS = path.resolve(option("tools", process.env.NWN5E_TOOLS || path.join(REPO, "..", "nwn5e-tools")));
const READER = path.join(REPO, "build", "floatdisk", "mdlmesh.exe");
const GAME = require(path.join(TOOLS, "anim_helper", "helper.js")).findGameDir({ game: option("game", ""), buildDir: path.join(TOOLS, "..", "nwn5e-ee", "build") });
if (!fs.existsSync(path.join(GAME, "data", "nwn_base.key"))) {
  console.log("skip: no game at " + GAME);
  process.exit(0);
}
global.window = global.window || {};  // core.js runs in the page and under node
const core = require(path.join(TOOLS, "vfx_bench", "public", "core.js"));
const gameData = require(path.join(TOOLS, "spell_bench", "game_data.js"));

// --- the copy -----------------------------------------------------------------------------------------------------
const root = fs.mkdtempSync(path.join(os.tmpdir(), "n5_cpbuild-"));
const folder = path.join(root, "tools", "data", "composer");
const FILES = path.join(root, "data", "files"), ROWS = path.join(root, "data", "rows"), LOOKS = path.join(root, "data", "looks");
const SAVED = path.join(root, "saved");
fs.cpSync(path.join(REPO, "tools", "data", "floatdisk"), path.join(root, "tools", "data", "floatdisk"), { recursive: true });
fs.cpSync(__dirname, folder, { recursive: true });
for (const dir of [FILES, ROWS, LOOKS, SAVED]) fs.mkdirSync(dir, { recursive: true });

// A project in the copy's tools\data\composer; build.js on it, the copy's data\ and saved\ its targets.
const project = (name, json) => {
  const file = path.join(folder, name + ".json");
  fs.writeFileSync(file, P.projectText(Object.assign({ _about: ["a check's project"], name }, json)));
  return file;
};
function build(file, args = []) {
  const r = spawnSync(process.execPath, [path.join(folder, "build.js"), file, "--game", GAME, "--tools", TOOLS, "--reader", READER,
    "--files", FILES, "--rows", ROWS, ...args], { encoding: "utf8", maxBuffer: 64 << 20, windowsHide: true });
  return { code: r.status, out: r.stdout || "", err: r.stderr || "" };
}
const json = (r) => {
  try {
    return JSON.parse(r.out.trim());
  } catch (e) {
    throw new Error("build.js printed no JSON" + (r.err ? " (" + r.err.trim() + ")" : ""));
  }
};
const ok = (r) => {
  assert.strictEqual(r.code, 0, "build.js exited " + r.code + ": " + r.err.trim());
  return json(r);
};
const refused = (r, pattern) => {
  assert.strictEqual(r.code, 1, "build.js exited " + r.code + " (refused expected)");
  const j = json(r);
  assert.match(j.error, pattern);
  assert.ok(r.err.includes("composer: " + j.error), "stderr says composer: <error>");
  return j;
};
const snapshot = () => {
  const s = {};
  for (const dir of [FILES, ROWS, LOOKS, SAVED]) {
    for (const f of fs.readdirSync(dir)) {
      const file = path.join(dir, f), st = fs.statSync(file);
      s[file] = st.mtimeMs + ":" + crypto.createHash("sha1").update(fs.readFileSync(file)).digest("hex");
    }
  }
  return s;
};
const marked = (file) => F.carriesMark(fs.readFileSync(file), P.MARK);
const near = (a, b, eps) => assert.ok(Math.abs(a - b) <= eps, `${a} is not ${b}`);
const tok = (s) => [...s.matchAll(/"([^"]*)"|(\S+)/g)].map((m) => (m[1] !== undefined ? m[1] : m[2]));
// A model's or a draft's vertices' lowest z.
const lowestZ = (text) => {
  let low = Infinity;
  const l = text.split(/\r?\n/);
  for (let i = 0; i < l.length; i++) {
    const m = l[i].match(/^  verts (\d+)$/);
    if (m) for (let k = 1; k <= +m[1]; k++) low = Math.min(low, Number(l[i + k].trim().split(/\s+/)[2]));
  }
  return low;
};
const CIRCLE = { shape: "circle", diameter: 1, height: 0.3 };
const THROUGH = { copy: null, use: null, walk: "through" };
const PILE = project("chkpile", { kind: "placeable", guide: CIRCLE, placeable: THROUGH, variants: [
  { name: "1", row: 14100, parts: [{ model: "plc_b04", at: [0, 0, 0] }] },
  { name: "2", row: 14101, parts: [{ model: "plc_a03", at: [0, 0, 0], scale: 0.5 }, { model: "plc_b06", at: [0.2, 0.1, 0] }] },
] });

// --- the checks ---------------------------------------------------------------------------------------------------
let failed = 0;
function check(name, fn) {
  try {
    fn();
    console.log("ok   " + name);
  } catch (e) {
    failed++;
    console.log("FAIL " + name + ": " + e.message);
  }
}

try {
  check("a placeable builds its model, pwk and rows", () => {
    const j = ok(build(PILE, ["--json"]));
    assert.strictEqual(j.kind, "placeable");
    assert.strictEqual(j.check, false);
    // The variants as the stage shows them (A2's stage fields, F7): the parts on the guide's height.
    assert.deepStrictEqual(j.variants.map((v) => [v.name, v.model, v.row, v.parts, v.list.length]),
      [["1", "plc_n5chkpile_1", 14100, 1, 1], ["2", "plc_n5chkpile_2", 14101, 2, 2]]);
    for (const v of j.variants) {
      assert.ok(v.meshes > 0 && v.triangles > 0 && v.tall > 0, JSON.stringify(v));
      assert.ok(Math.abs(v.top - v.tall - CIRCLE.height) <= 0.0015, `top ${v.top}, tall ${v.tall}`);
      for (const x of v.list) assert.ok(x.from === 0 && x.to > 0 && x.size.length === 3 && x.past >= 0, JSON.stringify(x));
    }
    assert.strictEqual(j.variants[0].list[0].label, "plc_b04");
    // Four model files and the rows file, new, each with the Composer's mark.
    const names = ["plc_n5chkpile_1.mdl", "plc_n5chkpile_1.pwk", "plc_n5chkpile_2.mdl", "plc_n5chkpile_2.pwk"];
    assert.deepStrictEqual(fs.readdirSync(FILES).sort(), names);
    assert.deepStrictEqual(fs.readdirSync(ROWS), ["placeables.chkpile.txt"]);
    assert.deepStrictEqual(j.files.map((f) => [f.state, path.basename(f.file)]), [...names, "placeables.chkpile.txt"].map((f) => ["new", f]));
    for (const f of names) assert.ok(marked(path.join(FILES, f)), f + " has no mark");
    assert.ok(marked(path.join(ROWS, "placeables.chkpile.txt")), "the rows have no mark");
    // The model's base on the ground: the parts lowered by the guide's height. Its use point the default, no ground mesh.
    const mdl = fs.readFileSync(path.join(FILES, "plc_n5chkpile_2.mdl"), "latin1");
    assert.ok(Math.abs(lowestZ(mdl)) <= 1e-4, "the lowest point at z " + lowestZ(mdl));
    assert.ok(mdl.includes("\r\nnewmodel plc_n5chkpile_2\r\n") && mdl.includes("\r\nnode dummy n5chkpile_2_hand\r\n"));
    const pwk = fs.readFileSync(path.join(FILES, "plc_n5chkpile_1.pwk"), "latin1");
    assert.ok(pwk.includes("node dummy n5chkpile_1_pwk_use01\r\n  parent plc_n5chkpile_1_pwk\r\n  position 0 -0.6 0\r\n"), pwk);
    assert.ok(!pwk.includes("node trimesh") && !pwk.includes("_use02"));
    // The rows: LootBag1's (row 13, plc_b04's, the first placeable part's) with Label and ModelName changed.
    const table = gameData.gameTable(GAME, "placeables"), source = table.rows.get(13);
    assert.strictEqual(source.Label, "LootBag1");
    const l = fs.readFileSync(path.join(ROWS, "placeables.chkpile.txt"), "latin1").split(/\r?\n/).filter((x) => x.trim() && !x.startsWith("#"));
    assert.deepStrictEqual(tok(l[0]), table.columns);
    assert.strictEqual(l.length, 3);
    [[14100, "N5_Chkpile_1", "plc_n5chkpile_1"], [14101, "N5_Chkpile_2", "plc_n5chkpile_2"]].forEach(([row, label, model], k) => {
      const t = tok(l[k + 1]);
      assert.strictEqual(t[0], String(row));
      table.columns.forEach((c, i) => {
        const want = c === "Label" ? label : c === "ModelName" ? model : source[c];
        assert.strictEqual(t[i + 1], want, `row ${row} ${c}`);
      });
    });
  });

  check("a second build changes nothing", () => {
    const before = snapshot();
    const j = ok(build(PILE, ["--json"]));
    assert.strictEqual(j.files.length, 5);
    assert.ok(j.files.every((f) => f.state === "unchanged"), JSON.stringify(j.files));
    assert.deepStrictEqual(j.unused, []);
    assert.deepStrictEqual(snapshot(), before);
  });

  check("a row another rows file sets is refused, nothing written", () => {
    const other = path.join(ROWS, "placeables.other.txt");
    fs.writeFileSync(other, "# someone's rows\r\n       Label     ModelName\r\n14101  Theirs    plc_theirs\r\n");
    try {
      const before = snapshot();
      refused(build(PILE, ["--json"]), /variants\[1\]\.row: 14101 .*placeables\.other\.txt/);
      // A new project's row that another project's rows file sets: refused, and none of its files appear.
      const row = project("chkrow", { kind: "placeable", guide: CIRCLE, placeable: THROUGH, variants: [{ name: "1", row: 14100, parts: [{ model: "plc_b04", at: [0, 0, 0] }] }] });
      refused(build(row, ["--json"]), /variants\[0\]\.row: 14100 .*placeables\.chkpile\.txt/);
      assert.deepStrictEqual(snapshot(), before);
    } finally {
      fs.rmSync(other, { force: true });
    }
  });

  check("Blocks with no guide is refused", () => {
    const before = snapshot();
    const settings = { copy: null, use: [0, -0.8], walk: "blocks" };
    const parts = [{ model: "plc_b04", at: [0, 0, 0] }];
    const none = project("chkblock", { kind: "placeable", guide: { shape: "none", height: 0 }, placeable: settings, variants: [{ name: "1", row: 14150, parts }] });
    refused(build(none, ["--json"]), /Blocks/);
    assert.deepStrictEqual(snapshot(), before);
    // With a guide it builds: its outline is the ground mesh, then the use point.
    const rect = project("chkblock", { kind: "placeable", guide: { shape: "rect", width: 1, length: 0.8, height: 0 }, placeable: settings, variants: [{ name: "1", row: 14150, parts }] });
    ok(build(rect, ["--json"]));
    const pwk = fs.readFileSync(path.join(FILES, "plc_n5chkblock.pwk"), "latin1").split("\r\n");
    const at = pwk.indexOf("node trimesh PLC_N5CHKBLOCK_wg");
    assert.ok(at > 0, "no ground mesh");
    assert.deepStrictEqual(pwk.slice(at + 5, at + 12), ["  verts 4", "    0.5 0.4 0", "    -0.5 0.4 0", "    -0.5 -0.4 0", "    0.5 -0.4 0", "  faces 2", "    0 1 2  1  0 0 0  7"]);
    assert.ok(pwk.indexOf("node dummy n5chkblock_pwk_use01") > at && pwk.includes("  position 0 -0.8 0"));
  });

  check("a spell mesh writes its draft into --saved", () => {
    const mesh = project("chkmesh", { kind: "spellmesh", guide: { shape: "circle", diameter: 0.5, height: -0.2 }, variants: [{ name: "1", parts: [{ model: "plc_b06", at: [0, 0, 0] }] }] });
    const before = snapshot();
    refused(build(mesh, ["--json"]), /--saved/);
    assert.deepStrictEqual(snapshot(), before);
    const j = ok(build(mesh, ["--json", "--saved", SAVED]));
    assert.strictEqual(j.kind, "spellmesh");
    assert.deepStrictEqual(j.variants.map((v) => [v.name, v.model, v.row, v.parts]), [["1", "n5m_chkmesh", null, 1]]);
    assert.deepStrictEqual(j.files.map((f) => [f.state, path.basename(f.file)]), [["new", "n5m_chkmesh.vfx"]]);
    const text = fs.readFileSync(path.join(SAVED, "n5m_chkmesh.vfx"), "latin1");
    assert.ok(text.startsWith(P.MARK + "\r\n") && !/[^\r]\n/.test(text), "the mark first, CRLF");
    const fx = core.readDraft(text.replace(/\r/g, ""));
    assert.strictEqual(fx.name, "n5m_chkmesh");
    assert.strictEqual(fx.planes.length, j.variants[0].meshes);
    assert.strictEqual(fx.planes.reduce((n, p) => n + p.faces.length / 3, 0), j.variants[0].triangles);
    // Its origin the guide's centre at its height: the part's base at z 0, though the guide sits below the ground.
    let low = Infinity;
    for (const p of fx.planes) for (let i = 2; i < p.verts.length; i += 3) low = Math.min(low, p.verts[i]);
    assert.ok(Math.abs(low) <= 1e-4, "the lowest point at z " + low);
    assert.ok(Math.abs(j.variants[0].top - j.variants[0].tall - -0.2) <= 0.0015);
    // Nothing in data\ for a spell mesh.
    const after = snapshot();
    for (const f of Object.keys(after)) if (!f.startsWith(SAVED)) assert.strictEqual(after[f], before[f], f);
  });

  check("a file in the way it didn't make is refused", () => {
    const theirs = path.join(FILES, "plc_n5chkway.mdl");
    fs.writeFileSync(theirs, "#MAXMODEL ASCII\r\n# someone's model\r\nnewmodel plc_n5chkway\r\n");
    const before = snapshot();
    const way = project("chkway", { kind: "placeable", guide: CIRCLE, placeable: THROUGH, variants: [{ name: "1", row: 14160, parts: [{ model: "plc_b04", at: [0, 0, 0] }] }] });
    refused(build(way, ["--json"]), /^data\/files\/plc_n5chkway\.mdl is there and wasn't made by this generator/);
    assert.deepStrictEqual(snapshot(), before);
    assert.ok(!fs.existsSync(path.join(FILES, "plc_n5chkway.pwk")) && !fs.existsSync(path.join(ROWS, "placeables.chkway.txt")));
  });

  check("a second variant renames the model: the old files are listed unused, not deleted", () => {
    const parts = [{ model: "plc_b04", at: [0, 0, 0] }];
    const one = project("chkren", { kind: "placeable", guide: CIRCLE, placeable: THROUGH, variants: [{ name: "1", row: 14170, parts }] });
    ok(build(one, ["--json"]));
    const two = project("chkren", { kind: "placeable", guide: CIRCLE, placeable: THROUGH, variants: [{ name: "1", row: 14170, parts }, { name: "2", row: 14171, parts }] });
    const j = ok(build(two, ["--json"]));
    assert.deepStrictEqual(j.variants.map((v) => v.model), ["plc_n5chkren_1", "plc_n5chkren_2"]);
    assert.deepStrictEqual(j.unused.map((f) => path.basename(f)).sort(), ["plc_n5chkren.mdl", "plc_n5chkren.pwk"]);
    assert.ok(fs.existsSync(path.join(FILES, "plc_n5chkren.mdl")));
    assert.match(build(two, []).out, /no longer used: .*plc_n5chkren\.mdl/);
  });

  check("an own file's part: read from this folder wherever the project is, its texture shipped", () => {
    // A 12-triangle ASCII cube, its texture a 2 x 2 TGA beside it, neither in the game; the project in another folder, as
    // the VFX Bench's temporary copy is (F2).
    const parts = path.join(folder, "parts");
    fs.mkdirSync(parts, { recursive: true });
    const v = [[-0.2, -0.2, 0], [0.2, -0.2, 0], [0.2, 0.2, 0], [-0.2, 0.2, 0], [-0.2, -0.2, 0.4], [0.2, -0.2, 0.4], [0.2, 0.2, 0.4], [-0.2, 0.2, 0.4]];
    const f = [[0, 2, 1], [0, 3, 2], [4, 5, 6], [4, 6, 7], [0, 1, 5], [0, 5, 4], [1, 2, 6], [1, 6, 5], [2, 3, 7], [2, 7, 6], [3, 0, 4], [3, 4, 7]];
    fs.writeFileSync(path.join(parts, "n5_chkcrate.mdl"), ["newmodel n5_chkcrate", "setsupermodel n5_chkcrate null", "classification placeable",
      "beginmodelgeom n5_chkcrate", "node dummy n5_chkcrate", "  parent NULL", "endnode", "node trimesh box", "  parent n5_chkcrate",
      "  position 0 0 0", "  orientation 0 0 0 0", "  bitmap n5_chkcrate", "  verts 8", ...v.map((p) => "    " + p.join(" ")),
      "  tverts 8", ...v.map((p) => `    ${p[0] + 0.5} ${p[1] + 0.5} 0`), "  faces 12", ...f.map((t) => `    ${t.join(" ")} 1 ${t.join(" ")} 1`),
      "endnode", "endmodelgeom n5_chkcrate", "donemodel n5_chkcrate", ""].join("\r\n"));
    const tga = (shade) => Buffer.concat([Buffer.from([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 2, 0, 32, 8]), Buffer.alloc(16, shade)]);
    fs.writeFileSync(path.join(parts, "n5_chkcrate.tga"), tga(0x80));
    const elsewhere = path.join(root, "elsewhere");
    fs.mkdirSync(elsewhere, { recursive: true });
    const own = (file, json) => {
      fs.writeFileSync(path.join(elsewhere, file), P.projectText(Object.assign({ _about: ["a check's project"] }, json)));
      return path.join(elsewhere, file);
    };
    const part = [{ file: "parts/n5_chkcrate.mdl", at: [0, 0, 0] }];
    const pile = own("n5_composer-1.json", { kind: "placeable", name: "chkown", guide: CIRCLE, placeable: THROUGH, variants: [{ name: "1", row: 14190, parts: part }] });
    const j = ok(build(pile, ["--json"]));
    assert.deepStrictEqual([j.variants[0].triangles, j.variants[0].list[0].label], [12, "parts/n5_chkcrate.mdl"]);
    assert.deepStrictEqual(j.shipped.map((s) => s.texture), ["n5_chkcrate"]);
    assert.ok(j.files.some((x) => x.state === "new" && x.file === "data/files/n5_chkcrate.tga"), JSON.stringify(j.files));
    assert.ok(fs.readFileSync(path.join(FILES, "n5_chkcrate.tga")).equals(tga(0x80)));
    assert.ok(fs.readFileSync(path.join(folder, "made.txt"), "utf8").split("\n").includes("data/files/n5_chkcrate.tga"), "made.txt lists it");
    assert.ok(fs.readFileSync(path.join(FILES, "plc_n5chkown.mdl"), "latin1").includes("\r\n  bitmap n5_chkcrate\r\n"));
    // A spell mesh's copy goes beside its draft; changed beside the part, it's rewritten there (the marked draft names it).
    const mesh = own("n5_composer-2.json", { kind: "spellmesh", name: "chkownm", guide: CIRCLE, variants: [{ name: "1", parts: part }] });
    const states = (r) => Object.fromEntries(json(r).files.map((x) => [path.basename(x.file), x.state]));
    assert.deepStrictEqual(states(build(mesh, ["--json", "--saved", SAVED])), { "n5m_chkownm.vfx": "new", "n5_chkcrate.tga": "new" });
    fs.writeFileSync(path.join(parts, "n5_chkcrate.tga"), tga(0x40));
    assert.deepStrictEqual(states(build(mesh, ["--json", "--saved", SAVED])), { "n5m_chkownm.vfx": "unchanged", "n5_chkcrate.tga": "rebuilt" });
    assert.deepStrictEqual(states(build(pile, ["--json"]))["n5_chkcrate.tga"], "rebuilt");  // made.txt's
    // Without a marked draft naming it, a different copy in saved\ is someone's.
    fs.rmSync(path.join(SAVED, "n5m_chkownm.vfx"));
    fs.writeFileSync(path.join(parts, "n5_chkcrate.tga"), tga(0x20));
    const before = snapshot();
    refused(build(mesh, ["--json", "--saved", SAVED]), /n5_chkcrate\.tga is there and wasn't made by this generator/);
    assert.deepStrictEqual(snapshot(), before);
  });

  check("--check writes nothing and needs no row yet", () => {
    const before = snapshot();
    const fresh = project("chknew", { kind: "placeable", guide: CIRCLE, placeable: THROUGH, variants: [{ name: "1", parts: [{ model: "plc_b04", at: [0, 0, 0] }] }] });
    const j = ok(build(fresh, ["--check", "--json"]));
    assert.strictEqual(j.check, true);
    assert.deepStrictEqual(j.variants.map((v) => [v.model, v.row, v.parts]), [["plc_n5chknew", null, 1]]);
    assert.deepStrictEqual(j.files, []);
    refused(build(fresh, ["--json"]), /variants\[0\]\.row: none yet/);
    const empty = project("chknew", { kind: "placeable", guide: CIRCLE, placeable: THROUGH, variants: [{ name: "1", row: 14180, parts: [] }] });
    refused(build(empty, ["--check", "--json"]), /variants\[0\]\.parts: at least one part/);
    assert.deepStrictEqual(snapshot(), before);
  });

  // A dyed part (its texture the game has only as a PLT): baked from the game's palettes into a texture of its own.
  const DEF = "n5p_2cd3d725dedb", LEATHER = F.bakedName("helm_011", { leather1: 7 });  // helm_001 at the defaults; helm_011 leather 1 7
  const rd = R.create({ game: GAME, core, gameData, reader: null });
  const byName = (j) => Object.fromEntries(j.files.map((x) => [path.basename(x.file), x.state]));
  check("a placeable's dyed part is baked into data\\files beside its model; the model names it, made.txt doesn't list it", () => {
    const made = path.join(folder, "made.txt"), madeText = () => (fs.existsSync(made) ? fs.readFileSync(made, "utf8") : "");
    const kept = madeText();
    // Row 14151: 14150 is chkblock's now (Blocks, above), and a row another rows file sets is refused.
    const helm = project("chkhelm", { kind: "placeable", guide: CIRCLE, placeable: THROUGH, variants: [{ name: "1", row: 14151, parts: [
      { model: "helm_001", at: [0, 0, 0] }, { model: "helm_011", at: [0.3, 0, 0], colours: { leather1: 7 } }] }] });
    const said = build(helm, ["--check"]).out;
    for (const line of [`  texture ${DEF}: helm_001 dyed with metal 1 0, metal 2 3, leather 1 3, leather 2 2, cloth 1 22, cloth 2 23 - baked into data/files`,
      `  texture ${LEATHER}: helm_011 dyed with metal 1 0, metal 2 3, leather 1 7, leather 2 2, cloth 1 22, cloth 2 23 - baked into data/files`]) {
      assert.ok(said.split(/\r?\n/).includes(line), "no line: " + line + "\n" + said);
    }
    const j = ok(build(helm, ["--json"]));
    assert.deepStrictEqual(j.baked, [{ texture: DEF, plt: "helm_001", colours: {} }, { texture: LEATHER, plt: "helm_011", colours: { leather1: 7 } }]);
    const mdl = fs.readFileSync(path.join(FILES, "plc_n5chkhelm.mdl"), "latin1");
    for (const name of [DEF, LEATHER]) assert.ok(mdl.includes(`\r\n  bitmap ${name}\r\n`), "plc_n5chkhelm.mdl doesn't name " + name);
    assert.ok(!/\r\n  bitmap helm_0(01|11)\r\n/i.test(mdl), "plc_n5chkhelm.mdl still names a PLT");
    // Both in data\files, new, reader.js's bakes; neither in saved\ nor made.txt.
    const states = byName(j);
    for (const [name, plt, colours] of [[DEF, "helm_001", F.readColours()], [LEATHER, "helm_011", F.readColours({ leather1: 7 })]]) {
      assert.strictEqual(states[name + ".tga"], "new", name);
      assert.ok(j.files.some((x) => x.file === `data/files/${name}.tga`), name + " isn't named from the repo's root");
      assert.ok(fs.readFileSync(path.join(FILES, name + ".tga")).equals(rd.bake(plt, colours).bytes), name + " isn't reader.js's bake");
      assert.ok(!fs.existsSync(path.join(SAVED, name + ".tga")), name + " is in saved\\");
    }
    assert.strictEqual(madeText(), kept, "made.txt changed");
    // Built again: every state unchanged.
    const again = ok(build(helm, ["--json"]));
    assert.ok(again.files.length && again.files.every((x) => x.state === "unchanged"), JSON.stringify(again.files));
  });

  check("a spell mesh's dyed part: its draft names the baked texture, baked beside it into --saved", () => {
    const mesh = project("chkhelmm", { kind: "spellmesh", guide: { shape: "circle", diameter: 0.5, height: 0 }, variants: [{ name: "1", parts: [{ model: "helm_001", at: [0, 0, 0] }] }] });
    assert.ok(build(mesh, ["--check", "--saved", SAVED]).out.split(/\r?\n/).includes(
      `  texture ${DEF}: helm_001 dyed with metal 1 0, metal 2 3, leather 1 3, leather 2 2, cloth 1 22, cloth 2 23 - baked into ${SAVED}`));
    const files = snapshot();
    const j = ok(build(mesh, ["--json", "--saved", SAVED]));
    assert.deepStrictEqual(j.baked, [{ texture: DEF, plt: "helm_001", colours: {} }]);
    const planes = core.readDraft(fs.readFileSync(path.join(SAVED, "n5m_chkhelmm.vfx"), "latin1").replace(/\r/g, "")).planes;
    assert.ok(planes.some((p) => p.bitmap === DEF) && !planes.some((p) => /^helm_001$/i.test(p.bitmap)), "the draft's bitmaps: " + planes.map((p) => p.bitmap));
    assert.deepStrictEqual(byName(j), { "n5m_chkhelmm.vfx": "new", [DEF + ".tga"]: "new" });
    assert.ok(fs.readFileSync(path.join(SAVED, DEF + ".tga")).equals(rd.bake("helm_001", F.readColours()).bytes));
    // Nothing in data\ for a spell mesh.
    const after = snapshot();
    for (const f of Object.keys(after)) if (!f.startsWith(SAVED)) assert.strictEqual(after[f], files[f], f);
    // Built again: unchanged. A file of the baked name there is the bake's (the name fixes its bytes): rewritten.
    assert.deepStrictEqual(byName(ok(build(mesh, ["--json", "--saved", SAVED]))), { "n5m_chkhelmm.vfx": "unchanged", [DEF + ".tga"]: "unchanged" });
    fs.writeFileSync(path.join(SAVED, DEF + ".tga"), "not a bake");
    assert.deepStrictEqual(byName(ok(build(mesh, ["--json", "--saved", SAVED]))), { "n5m_chkhelmm.vfx": "unchanged", [DEF + ".tga"]: "rebuilt" });
  });

  // A shape part (floatdisk.js's shapeModel): its mesh made from numbers - no mesh reader, no game model - and its soft
  // texture (n5s_ and 12 hex digits of its colour: original) generated and written beside what names it.
  const SOFT = "n5s_8c757fb28f99", GOLD = "n5s_a3caa0709dda";  // the default colour's, and [1, 0.85, 0.4]'s
  const softBytes = (colour) => F.tgaBytes(F.shapeTexture({ colour }), { alpha: true });
  const madeTxt = () => (fs.existsSync(path.join(folder, "made.txt")) ? fs.readFileSync(path.join(folder, "made.txt"), "utf8") : "");
  const shapeFiles = () => [FILES, SAVED].flatMap((dir) => fs.readdirSync(dir).filter((f) => /^n5s_/i.test(f)).map((f) => path.join(dir, f)));
  const lines = (file, list) => {
    const text = fs.readFileSync(file, "latin1");
    for (const l of list) assert.ok(text.includes(`\r\n${l}\r\n`), `${path.basename(file)} has no line "${l}"`);
  };
  // chkdome: a spell mesh, Zone of Truth's 9.14 m circle and its dome. chkdomep: a placeable, a 1 m dome in gold.
  // (DC: the soft-texture checks below give their domes Repeat up 2 - v tiles, so the soft texture is its colour's own, as
  // before DC; a still dome within one repeat is clamped, its own name and TXI: DC's checks.)
  const TILED = { repeat_up: 2 };
  const zone = (shape) => project("chkdome", { kind: "spellmesh", guide: { shape: "circle", diameter: 9.14, height: 0 }, variants: [{ name: "1", parts: [
    { note: "zone", shape: Object.assign({ type: "dome", radius: 4.57 }, shape), at: [0, 0, 0] }] }] });
  const gold = (shape) => project("chkdomep", { kind: "placeable", guide: { shape: "circle", diameter: 2, height: 0 }, placeable: THROUGH, variants: [
    { name: "1", row: 14152, parts: [{ shape: Object.assign({ type: "dome", radius: 1, colour: [1, 0.85, 0.4] }, shape), at: [0, 0, 0] }] }] });
  const draftPlanes = (file) => {
    const text = fs.readFileSync(file, "latin1");
    assert.ok(text.startsWith(P.MARK + "\r\n"), path.basename(file) + ": no mark line first");
    return core.readDraft(text.slice(P.MARK.length + 2).replace(/\r/g, "")).planes;
  };

  check("a spell mesh's dome: its draft and its soft texture into --saved", () => {
    const file = zone(TILED);
    const files = snapshot(), kept = madeTxt();
    assert.ok(build(file, ["--check", "--saved", SAVED]).out.split(/\r?\n/).includes(
      `  texture ${SOFT}: a shape's soft texture, colour 0.6 0.8 1 - written into ${SAVED}`), "no summary line for " + SOFT);
    const j = ok(build(file, ["--json", "--saved", SAVED]));
    assert.deepStrictEqual([j.variants[0].meshes, j.variants[0].triangles, j.variants[0].tall], [1, 960, 4.57]);
    assert.deepStrictEqual(j.shapes, [{ texture: SOFT, colour: [0.6, 0.8, 1] }]);
    assert.deepStrictEqual(byName(j), { "n5m_chkdome.vfx": "new", [SOFT + ".tga"]: "new" });
    // The draft: one plane, both sides of the dome, naming its texture; its material what the model writer writes
    // (alpha read back as the game's reader reads it, a float: 0.35's).
    const planes = draftPlanes(path.join(SAVED, "n5m_chkdome.vfx"));
    assert.strictEqual(planes.length, 1);
    const p = planes[0];
    assert.deepStrictEqual([p.bitmap, p.alpha, p.selfillum, p.verts.length / 3, p.faces.length / 3], [SOFT, Math.fround(0.35), [1, 1, 1], 592, 960]);
    // T1b: see-through in game - "transparencyhint = 1" (T1's draft line), as a placeable's dome model has it.
    assert.ok(fs.readFileSync(path.join(SAVED, "n5m_chkdome.vfx"), "latin1").includes("\r\nalpha = 0.35\r\ntransparencyhint = 1\r\nverts = "),
      "n5m_chkdome.vfx's dome has no \"transparencyhint = 1\" after its alpha");
    assert.strictEqual(p.transparencyhint, 1);
    // Its texture beside it: 128 x 128 with 8 alpha bits (18 + 128 x 128 x 4 bytes), floatdisk.js's own.
    const tga = fs.readFileSync(path.join(SAVED, SOFT + ".tga"));
    assert.deepStrictEqual([tga.length, tga[16], tga[17]], [65554, 32, 8]);
    assert.ok(tga.equals(softBytes([0.6, 0.8, 1])), SOFT + ".tga isn't floatdisk.js's soft texture");
    // Built again: unchanged. A file of its name there is the generator's (the name fixes its bytes): rewritten.
    const again = ok(build(file, ["--json", "--saved", SAVED]));
    assert.ok(again.files.length && again.files.every((x) => x.state === "unchanged"), JSON.stringify(again.files));
    fs.writeFileSync(path.join(SAVED, SOFT + ".tga"), "not a texture");
    assert.deepStrictEqual(byName(ok(build(file, ["--json", "--saved", SAVED]))), { "n5m_chkdome.vfx": "unchanged", [SOFT + ".tga"]: "rebuilt" });
    // Nothing in data\ for a spell mesh, nothing in made.txt.
    const after = snapshot();
    for (const f of Object.keys(after)) if (!f.startsWith(SAVED)) assert.strictEqual(after[f], files[f], f);
    assert.strictEqual(madeTxt(), kept, "made.txt changed");
  });

  check("a placeable's dome: its model is see-through (transparencyhint 1) and names its texture, written beside it", () => {
    const kept = madeTxt();
    const file = gold(TILED);
    assert.ok(build(file, ["--check"]).out.split(/\r?\n/).includes(`  texture ${GOLD}: a shape's soft texture, colour 1 0.85 0.4 - written into data/files`),
      "no summary line for " + GOLD);
    const j = ok(build(file, ["--json"]));
    assert.deepStrictEqual(j.shapes, [{ texture: GOLD, colour: [1, 0.85, 0.4] }]);
    lines(path.join(FILES, "plc_n5chkdomep.mdl"), ["  bitmap " + GOLD, "  alpha 0.35", "  transparencyhint 1", "  selfillumcolor 1 1 1"]);
    // Its two sides' smoothing groups reach the model: the inside's 480 faces in group 2, and first.
    const mdl = fs.readFileSync(path.join(FILES, "plc_n5chkdomep.mdl"), "latin1").split("\r\n");
    const at = mdl.indexOf("  faces 960");
    assert.ok(at > 0, "plc_n5chkdomep.mdl has no \"faces 960\"");
    const groups = mdl.slice(at + 1, at + 961).map((l) => l.trim().split(/\s+/)[3]);
    assert.deepStrictEqual([groups.filter((g) => g === "2").length, groups.filter((g) => g === "1").length, groups[0]], [480, 480, "2"]);
    // Its texture in data\files, new, named from the repo's root; not in saved\, not in made.txt.
    assert.ok(j.files.some((x) => x.state === "new" && x.file === `data/files/${GOLD}.tga`), JSON.stringify(j.files));
    assert.ok(fs.readFileSync(path.join(FILES, GOLD + ".tga")).equals(softBytes([1, 0.85, 0.4])), GOLD + ".tga isn't floatdisk.js's soft texture");
    assert.ok(!fs.existsSync(path.join(SAVED, GOLD + ".tga")), GOLD + " is in saved\\");
    assert.strictEqual(madeTxt(), kept, "made.txt changed");
    const again = ok(build(file, ["--json"]));
    assert.ok(again.files.length && again.files.every((x) => x.state === "unchanged"), JSON.stringify(again.files));
  });

  // M1b (the design's addendum (b)): an Additive shape's soft texture has its own name (its blend hashed in) and a TXI
  // beside it - "blending additive", so the game draws it on its additive path - written wherever the texture is: beside
  // a spell mesh's drafts in --saved, beside a placeable's models in data\files. A Normal one has none.
  check("an Additive dome: its soft texture and its TXI beside a spell mesh's draft and a placeable's model; Normal writes none; the names differ", () => {
    const ADD = "n5s_617b220c1144", GOLD_ADD = "n5s_438a32a94ebf";  // the default colour's and gold's, Additive
    assert.deepStrictEqual([F.shapeTextureName({ colour: [0.6, 0.8, 1], blend: "additive" }), F.shapeTextureName({ colour: [1, 0.85, 0.4], blend: "additive" })], [ADD, GOLD_ADD]);
    for (const f of shapeFiles()) fs.rmSync(f);
    const kept = madeTxt();
    // A spell mesh: Zone of Truth's dome at Opacity 0.1, Additive.
    const file = zone(Object.assign({ alpha: 0.1, blend: "additive" }, TILED));
    assert.ok(build(file, ["--check", "--saved", SAVED]).out.split(/\r?\n/).includes(
      `  texture ${ADD}: a shape's soft texture, colour 0.6 0.8 1, additive (${ADD}.txi beside it: blending additive) - written into ${SAVED}`), "no summary line for " + ADD);
    const j = ok(build(file, ["--json", "--saved", SAVED]));
    assert.deepStrictEqual(j.shapes, [{ texture: ADD, colour: [0.6, 0.8, 1], blend: "additive" }]);
    assert.deepStrictEqual(byName(j), { "n5m_chkdome.vfx": "rebuilt", [ADD + ".tga"]: "new", [ADD + ".txi"]: "new" });  // (its draft: the check's above)
    assert.strictEqual(fs.readFileSync(path.join(SAVED, ADD + ".txi"), "latin1"), "blending additive\n");
    assert.ok(fs.readFileSync(path.join(SAVED, ADD + ".tga")).equals(softBytes([0.6, 0.8, 1])), ADD + ".tga isn't floatdisk.js's soft texture");
    const p = draftPlanes(path.join(SAVED, "n5m_chkdome.vfx"))[0];
    assert.deepStrictEqual([p.bitmap, p.alpha, p.transparencyhint], [ADD, Math.fround(0.1), 1]);
    // Built again: unchanged; a TXI of its name there is the generator's - rewritten.
    assert.ok(ok(build(file, ["--json", "--saved", SAVED])).files.every((x) => x.state === "unchanged"));
    fs.writeFileSync(path.join(SAVED, ADD + ".txi"), "blending punchthrough\r\n");
    assert.deepStrictEqual(byName(ok(build(file, ["--json", "--saved", SAVED]))), { "n5m_chkdome.vfx": "unchanged", [ADD + ".tga"]: "unchanged", [ADD + ".txi"]: "rebuilt" });
    // Back to Normal: the default colour's own texture, no TXI written (the Additive one's files are left as they are -
    // they're named apart, so the game never reads its TXI for the Normal texture).
    const n = ok(build(zone(Object.assign({ alpha: 0.1 }, TILED)), ["--json", "--saved", SAVED]));
    assert.deepStrictEqual(n.shapes, [{ texture: SOFT, colour: [0.6, 0.8, 1] }]);
    assert.ok(!n.files.some((x) => /\.txi$/i.test(x.file)), JSON.stringify(n.files));
    assert.ok(!fs.existsSync(path.join(SAVED, SOFT + ".txi")), "a Normal soft texture got a TXI");
    // A placeable's: beside its model in data\files, git-ignored there as its TGA (/data/files/n5s_*); not in made.txt.
    const g = ok(build(gold(Object.assign({ blend: "additive" }, TILED)), ["--json"]));
    assert.deepStrictEqual(g.shapes, [{ texture: GOLD_ADD, colour: [1, 0.85, 0.4], blend: "additive" }]);
    assert.ok(g.files.some((x) => x.file === `data/files/${GOLD_ADD}.txi`) && g.files.some((x) => x.file === `data/files/${GOLD_ADD}.tga`), JSON.stringify(g.files));
    assert.strictEqual(fs.readFileSync(path.join(FILES, GOLD_ADD + ".txi"), "latin1"), "blending additive\n");
    lines(path.join(FILES, "plc_n5chkdomep.mdl"), ["  bitmap " + GOLD_ADD, "  transparencyhint 1"]);
    assert.ok(!fs.existsSync(path.join(SAVED, GOLD_ADD + ".txi")), GOLD_ADD + ".txi is in saved\\");
    assert.strictEqual(madeTxt(), kept, "made.txt changed");
    const ignored = spawnSync("git", ["check-ignore", "-q", "--no-index", `data/files/${GOLD_ADD}.txi`], { cwd: REPO, windowsHide: true }).status;
    assert.strictEqual(ignored, 0, `data/files/${GOLD_ADD}.txi isn't git-ignored`);
  });

  check("a dome without a texture: bitmap NULL, its colour as its material, no texture written", () => {
    for (const f of shapeFiles()) fs.rmSync(f);  // the checks' above (this copy's): none may come back
    const j = ok(build(gold({ texture: "none" }), ["--json"]));
    lines(path.join(FILES, "plc_n5chkdomep.mdl"), ["  bitmap NULL", "  diffuse 1 0.85 0.4"]);
    assert.deepStrictEqual(j.shapes, []);
    assert.ok(!j.files.some((x) => /n5s_/i.test(x.file)), JSON.stringify(j.files));
    assert.deepStrictEqual(shapeFiles(), []);
  });

  check("a dome with a library texture: its model and its draft name it, no texture written", () => {
    for (const f of shapeFiles()) fs.rmSync(f);
    const LIB = "fxpa_symbl_001";  // the game's own: named, nothing generated or copied
    const j = ok(build(gold({ texture: LIB }), ["--json"]));
    // At Glow 1 (the default) lit by itself (M1, the owner's Q3): selfillum its colour, no ambient or diffuse.
    lines(path.join(FILES, "plc_n5chkdomep.mdl"), ["  bitmap " + LIB, "  ambient 0 0 0", "  diffuse 0 0 0", "  transparencyhint 1", "  selfillumcolor 1 0.85 0.4"]);
    assert.deepStrictEqual(j.shapes, []);
    const m = ok(build(zone({ texture: LIB }), ["--json", "--saved", SAVED]));
    assert.deepStrictEqual(m.shapes, []);
    assert.deepStrictEqual(draftPlanes(path.join(SAVED, "n5m_chkdome.vfx")).map((p) => [p.bitmap, p.diffuse, p.ambient, p.selfillum]),
      [[LIB, [0, 0, 0], [0, 0, 0], [0.6, 0.8, 1].map(Math.fround)]]);
    assert.ok(![...j.files, ...m.files].some((x) => /n5s_/i.test(x.file)), JSON.stringify([...j.files, ...m.files]));
    assert.deepStrictEqual(shapeFiles(), []);
  });

  check("a dome with a texture the game has only as a PLT is refused (a shape takes no dyes), nothing written", () => {
    const before = snapshot(), kept = madeTxt();
    for (const r of [build(gold({ texture: "helm_001" }), ["--json"]), build(zone({ texture: "helm_001" }), ["--json", "--saved", SAVED])]) {
      refused(r, /^dome [\d.]+ m: texture helm_001 is one the game has only as a PLT \(a dyed texture\); a shape takes no dyes - pick a TGA or DDS$/);
    }
    assert.deepStrictEqual(snapshot(), before);
    assert.strictEqual(madeTxt(), kept, "made.txt changed");
  });

  // T1b (the owner, 2026-11-18: see-through meshes cut away in game - "go"): a game part's meshes keep their model's own
  // transparencyhint, through the mesh reader (vfx_model.cpp reads the compiled header's) - ptm_lantern03, the game's
  // lantern: its inner panes 2, its outer panes 1, the rest 0 (its damage box, render 0, isn't drawn) - in a placeable's
  // model and in a spell mesh's draft alike.
  check("a game part's meshes keep their model's transparencyhint (ptm_lantern03: inner panes 2, outer panes 1, the rest 0)", () => {
    const parts = [{ model: "ptm_lantern03", at: [0, 0, 0], scale: 0.5 }];
    const want = (name) => (/glass\di_lntrn3$/i.test(name) ? 2 : /glass\d_lntrn3$/i.test(name) ? 1 : 0);
    const counts = (list) => [list.length, list.filter(([, h]) => h === 2).length, list.filter(([, h]) => h === 1).length];
    ok(build(project("chklamp", { kind: "placeable", guide: { shape: "circle", diameter: 2, height: 0 }, placeable: THROUGH, variants: [
      { name: "1", row: 14154, parts }] }), ["--json"]));
    const nodes = fs.readFileSync(path.join(FILES, "plc_n5chklamp.mdl"), "latin1").split("\r\nnode trimesh ").slice(1).map((n) => {
      const l = n.split("\r\n"), hint = l.filter((x) => x.startsWith("  transparencyhint "));
      assert.strictEqual(hint.length, 1, l[0] + ": " + hint.length + " transparencyhint lines");
      return [l[0], Number(hint[0].slice(19))];
    });
    for (const [name, hint] of nodes) assert.strictEqual(hint, want(name), name);
    assert.deepStrictEqual(counts(nodes), [34, 6, 6]);  // 35 meshes, the damage box not drawn
    ok(build(project("chklampm", { kind: "spellmesh", guide: { shape: "circle", diameter: 0.5, height: 0 }, variants: [{ name: "1", parts }] }),
      ["--json", "--saved", SAVED]));
    const planes = draftPlanes(path.join(SAVED, "n5m_chklampm.vfx")).map((p) => [p.name, p.transparencyhint]);
    for (const [name, hint] of planes) assert.strictEqual(hint, want(name), name);
    assert.deepStrictEqual(counts(planes), [34, 6, 6]);
  });

  // M1 (#39; the owner, 2026-11-18: "tinting options" for the textures): a part's tint multiplies every one of its meshes'
  // ambient, diffuse and selfillum (floatdisk.js placePart) - the game's crate, plc_a03, once as it is (variant 1) and once
  // tinted [0.5, 1, 0.5] (variant 2): every mesh of the tinted one has its material halved in r and b, its g as it was
  // (to the 0.00001 the writers keep), in a placeable's model and in a spell mesh's draft alike; its hints kept.
  check("a tinted crate: every mesh of its model and its draft has its material times the tint (halved in r and b)", () => {
    const TINT = [0.5, 1, 0.5];
    const crate = (tint) => [Object.assign({ model: "plc_a03", at: [0, 0, 0] }, tint ? { tint } : {})];
    const times = (got, plain) => got.length === 3 && got.every((v, k) => Math.abs(v - plain[k] * TINT[k]) <= 1e-5);
    const materialsOf = (file) => fs.readFileSync(file, "latin1").split("\r\nnode trimesh ").slice(1).map((n) => {
      const l = n.split("\r\n"), at = (k) => { const x = l.find((s) => s.startsWith(`  ${k} `)); return x ? x.trim().split(/\s+/).slice(1).map(Number) : null; };
      return { name: l[0], ambient: at("ambient"), diffuse: at("diffuse"), selfillum: at("selfillumcolor"), hint: at("transparencyhint") };
    });
    const same = (plain, tinted, what) => {
      assert.ok(plain.length > 0, what + ": no mesh");
      assert.deepStrictEqual(tinted.map((m) => [m.name, m.hint]), plain.map((m) => [m.name, m.hint]), what + ": the meshes and their hints");
      plain.forEach((m, i) => {
        for (const k of ["ambient", "diffuse", "selfillum"]) assert.ok(times(tinted[i][k], m[k]), `${what}: ${m.name}'s ${k} ${tinted[i][k]} for ${m[k]}`);
      });
      assert.ok(plain.some((m, i) => m.diffuse[0] > 0 && tinted[i].diffuse[0] < m.diffuse[0] && tinted[i].diffuse[1] === m.diffuse[1]), what + ": no diffuse halved");
    };
    ok(build(project("chktint", { kind: "placeable", guide: { shape: "circle", diameter: 2, height: 0 }, placeable: THROUGH, variants: [
      { name: "1", row: 14155, parts: crate() }, { name: "2", row: 14156, parts: crate(TINT) }] }), ["--json"]));
    same(materialsOf(path.join(FILES, "plc_n5chktint_1.mdl")), materialsOf(path.join(FILES, "plc_n5chktint_2.mdl")), "the placeable's model");
    ok(build(project("chktintm", { kind: "spellmesh", guide: { shape: "circle", diameter: 2, height: 0 }, variants: [
      { name: "1", parts: crate() }, { name: "2", parts: crate(TINT) }] }), ["--json", "--saved", SAVED]));
    const planes = (k) => draftPlanes(path.join(SAVED, `n5m_chktintm_${k}.vfx`)).map((p) => ({ name: p.name, ambient: p.ambient, diffuse: p.diffuse,
      selfillum: p.selfillum, hint: p.transparencyhint }));
    same(planes(1), planes(2), "the spell mesh's draft");
    // The project file keeps the tint as written; its untinted part has none.
    const saved = JSON.parse(fs.readFileSync(path.join(folder, "chktint.json"), "utf8"));
    assert.deepStrictEqual(saved.variants.map((v) => v.parts[0].tint), [undefined, TINT]);
  });

  // M1's review: a mesh at the draft's defaults (ambient 0.2, diffuse 0.8: a model with no material lines - a file of the
  // check's own, its texture the game's fxpa_symbl_001) is drawn at full in game as a spell mesh's plane (WriteVfxModel
  // writes "ambient 1 1 1" / "diffuse 1 1 1" for one), so tinted it's lifted to full before its tint: its draft carries
  // 1 1 0.999 for a tint of 1 1 0.999 (not 0.2 0.2 0.1998, which the game would draw as it is, darker than untinted).
  // Untinted, the draft has no material line (as before: the game lifts it). A placeable's model is written as it is
  // (meshLines: the game draws its 0.8), so tinted it's 0.2 / 0.8 times the tint.
  check("a tinted default-material part: a spell mesh's draft carries the game's full material times the tint; a placeable's model its own times it", () => {
    const parts = path.join(folder, "parts");
    fs.mkdirSync(parts, { recursive: true });
    const v = [[-0.2, -0.2, 0], [0.2, -0.2, 0], [0.2, 0.2, 0], [-0.2, 0.2, 0], [-0.2, -0.2, 0.4], [0.2, -0.2, 0.4], [0.2, 0.2, 0.4], [-0.2, 0.2, 0.4]];
    const f = [[0, 2, 1], [0, 3, 2], [4, 5, 6], [4, 6, 7], [0, 1, 5], [0, 5, 4], [1, 2, 6], [1, 6, 5], [2, 3, 7], [2, 7, 6], [3, 0, 4], [3, 4, 7]];
    fs.writeFileSync(path.join(parts, "n5_chkplain.mdl"), ["newmodel n5_chkplain", "setsupermodel n5_chkplain null", "classification placeable",
      "beginmodelgeom n5_chkplain", "node dummy n5_chkplain", "  parent NULL", "endnode", "node trimesh box", "  parent n5_chkplain",
      "  position 0 0 0", "  orientation 0 0 0 0", "  bitmap fxpa_symbl_001", "  verts 8", ...v.map((p) => "    " + p.join(" ")),
      "  tverts 8", ...v.map((p) => `    ${p[0] + 0.5} ${p[1] + 0.5} 0`), "  faces 12", ...f.map((t) => `    ${t.join(" ")} 1 ${t.join(" ")} 1`),
      "endnode", "endmodelgeom n5_chkplain", "donemodel n5_chkplain", ""].join("\r\n"));
    const TINT = [1, 1, 0.999];
    const plain = (tint) => [Object.assign({ file: "parts/n5_chkplain.mdl", at: [0, 0, 0] }, tint ? { tint } : {})];
    const guide = { shape: "circle", diameter: 1, height: 0 };
    ok(build(project("chkpln", { kind: "spellmesh", guide, variants: [{ name: "1", parts: plain() }, { name: "2", parts: plain(TINT) }] }),
      ["--json", "--saved", SAVED]));
    const section = (k) => fs.readFileSync(path.join(SAVED, `n5m_chkpln_${k}.vfx`), "latin1").split("\r\n[plane ")[1].split("\r\nverts =")[0];
    assert.ok(!/\r\n(diffuse|ambient) = /.test(section(1)), "untinted: " + section(1));
    assert.ok(section(2).includes("\r\ndiffuse = 1 1 0.999\r\nambient = 1 1 0.999"), "tinted: " + section(2));
    const read = draftPlanes(path.join(SAVED, "n5m_chkpln_2.vfx"))[0];
    assert.deepStrictEqual([read.ambient, read.diffuse], [[1, 1, Math.fround(0.999)], [1, 1, Math.fround(0.999)]]);
    ok(build(project("chkplp", { kind: "placeable", guide, placeable: THROUGH, variants: [{ name: "1", row: 14157, parts: plain(TINT) }] }), ["--json"]));
    lines(path.join(FILES, "plc_n5chkplp.mdl"), ["  ambient 0.2 0.2 0.1998", "  diffuse 0.8 0.8 0.7992"]);
  });

  // M2 (#39; the owner, 2026-11-18: "for the animated textures: 1. scrolling, scaling (breathing), rotating"): a part's
  // motion moves its textured meshes' pictures in game through an EE material - each mesh's bitmap becomes n5u_ and 12
  // hex digits (floatdisk.js motionName), and n5u_<...>.mtr names our vertex shader, vsn5uvmove.shd, with the real texture
  // as texture0. Both go beside what names them: a spell mesh's draft in --saved; a placeable's model in data\files, where
  // the shader is committed (floatdisk\made.txt lists it). A build with no motion writes neither.
  const SHADER = "vsn5uvmove.shd", shaderBytes = Buffer.from(F.crlf(F.motionShaderText()), "latin1");
  const ADD = "n5s_617b220c1144";  // the default colour's soft texture, Additive
  const movingFiles = (dir) => fs.readdirSync(dir).filter((f) => /^n5u_/i.test(f) || f.toLowerCase() === SHADER).sort();
  const clearMoving = () => { for (const dir of [FILES, SAVED]) for (const f of movingFiles(dir)) fs.rmSync(path.join(dir, f)); };
  const uvDome = (motion) => project("chkuv", { kind: "spellmesh", guide: { shape: "circle", diameter: 1, height: 0 }, variants: [{ name: "1", parts: [
    { shape: { type: "dome", radius: 0.4, alpha: 0.3, blend: "additive" }, at: [0, 0, 0], motion }] }] });
  // Variant 1 moving (or not), variant 2 the same crate still: mesh by mesh, the one's bitmaps against the other's.
  const uvCrate = (motion) => project("chkuvp", { kind: "placeable", guide: { shape: "circle", diameter: 2, height: 0 }, placeable: THROUGH, variants: [
    { name: "1", row: 14158, parts: [{ model: "plc_a03", at: [0, 0, 0], motion }] }, { name: "2", row: 14159, parts: [{ model: "plc_a03", at: [0, 0, 0] }] }] });

  check("a build with no motion writes no material and no shader", () => {
    clearMoving();
    for (const f of shapeFiles()) fs.rmSync(f);
    const m = ok(build(uvDome(undefined), ["--json", "--saved", SAVED]));
    const p = ok(build(uvCrate(undefined), ["--json"]));
    for (const j of [m, p]) {
      assert.deepStrictEqual(j.materials, []);
      assert.ok(!j.files.some((x) => /\.(mtr|shd)$/i.test(x.file) || /n5u_/i.test(x.file)), JSON.stringify(j.files));
    }
    assert.deepStrictEqual([movingFiles(FILES), movingFiles(SAVED)], [[], []]);
    // (DC: the still dome within one repeat names its clamped soft texture; moving, below, the soft texture as before.)
    assert.deepStrictEqual(draftPlanes(path.join(SAVED, "n5m_chkuv.vfx")).map((x) => x.bitmap), [F.shapeTextureName({ colour: [0.6, 0.8, 1], blend: "additive", clamp: true })]);
    assert.ok(!/\r\n  bitmap n5u_/i.test(fs.readFileSync(path.join(FILES, "plc_n5chkuvp_1.mdl"), "latin1")), "a still crate names a material");
    assert.ok(!fs.readFileSync(path.join(folder, "chkuv.json"), "utf8").includes("motion"), "the project file has a motion");
  });

  check("a spell mesh with a moving Soft dome: its draft's bitmap is the material's name; the .mtr and the shader beside it in --saved; the soft texture too", () => {
    clearMoving();
    for (const f of shapeFiles()) fs.rmSync(f);
    const files = snapshot(), kept = madeTxt();
    // (MV: its material has a TXI of its own - the soft texture's blending line, "blending additive": the engine takes a
    // mesh's blend only from its bitmap's TXI - hashed into its name.)
    const TXI = "blending additive\n", motion = { scroll: [0, 0.25] }, pivot = [0.5, 0.5], MAT = F.motionName(ADD, motion, pivot, false, { txi: TXI });
    const file = uvDome(motion);
    assert.ok(build(file, ["--check", "--saved", SAVED]).out.split(/\r?\n/).includes(
      `  material ${MAT}: ${ADD} scrolls 0 0.25 a second, round 0.5 0.5, ${MAT}.txi beside it: blending additive - written into ${SAVED}, with ${SHADER}`), "no summary line for " + MAT);
    const j = ok(build(file, ["--json", "--saved", SAVED]));
    assert.deepStrictEqual(j.materials, [{ material: MAT, texture: ADD, motion, pivot, txi: TXI }]);
    assert.deepStrictEqual(j.shapes, [{ texture: ADD, colour: [0.6, 0.8, 1], blend: "additive" }]);
    const states = byName(j);
    delete states["n5m_chkuv.vfx"];  // (the check above's still dome: rebuilt)
    assert.deepStrictEqual(states, { [ADD + ".tga"]: "new", [ADD + ".txi"]: "new", [MAT + ".mtr"]: "new", [MAT + ".txi"]: "new", [SHADER]: "new" });
    assert.strictEqual(fs.readFileSync(path.join(SAVED, MAT + ".txi"), "latin1"), TXI);
    // The draft's plane names the material; its UVs are the dome's (the shader moves them in game).
    assert.deepStrictEqual(draftPlanes(path.join(SAVED, "n5m_chkuv.vfx")).map((x) => [x.bitmap, x.transparencyhint, x.tverts.length / 2]), [[MAT, 1, 592]]);
    // The material: our shader, the game's lit fragment shader, the soft texture as texture0, the motion; the shader beside it.
    const mtr = fs.readFileSync(path.join(SAVED, MAT + ".mtr"), "latin1");
    assert.strictEqual(mtr, F.motionMaterialText({ texture: ADD, motion, pivot }));
    assert.ok(mtr.split("\n").includes("texture0 " + ADD) && mtr.split("\n").includes("parameter float n5ScrollV 0.25"), mtr);
    assert.ok(fs.readFileSync(path.join(SAVED, SHADER)).equals(shaderBytes), SHADER + " isn't floatdisk.js's (CRLF)");
    // The texture it names beside it, an Additive soft texture's TGA and TXI.
    assert.ok(fs.readFileSync(path.join(SAVED, ADD + ".tga")).equals(softBytes([0.6, 0.8, 1])));
    assert.strictEqual(fs.readFileSync(path.join(SAVED, ADD + ".txi"), "latin1"), "blending additive\n");
    // Nothing in data\ for a spell mesh, nothing in made.txt; the project keeps its motion as written.
    const after = snapshot();
    for (const f of Object.keys(after)) if (!f.startsWith(SAVED)) assert.strictEqual(after[f], files[f], f);
    assert.strictEqual(madeTxt(), kept, "made.txt changed");
    assert.deepStrictEqual(JSON.parse(fs.readFileSync(path.join(folder, "chkuv.json"), "utf8")).variants[0].parts[0].motion, motion);
  });

  check("a placeable with a moving crate: n5u_ materials in data\\files, the shader there, made.txt lists the shader", () => {
    clearMoving();
    // The shader as the checkout commits it, in data\files: the build finds it its own and leaves it as it is.
    const committed = path.join(REPO, "data", "files", SHADER);
    assert.ok(fs.existsSync(committed), "the checkout has no data\\files\\" + SHADER);
    fs.copyFileSync(committed, path.join(FILES, SHADER));
    const kept = madeTxt(), motion = { turn: 30 };
    const j = ok(build(uvCrate(motion), ["--json"]));
    const meshesOf = (file) => fs.readFileSync(file, "latin1").split("\r\nnode trimesh ").slice(1).map((n) => {
      const l = n.split("\r\n"), at = l.findIndex((x) => /^  tverts \d+$/.test(x)), count = Number(l[at].slice(9));
      return { name: l[0], bitmap: l.find((x) => x.startsWith("  bitmap ")).slice(9),
        tverts: [].concat(...l.slice(at + 1, at + 1 + count).map((x) => x.trim().split(/\s+/).slice(0, 2).map(Number))) };
    });
    const moved = meshesOf(path.join(FILES, "plc_n5chkuvp_1.mdl")), still = meshesOf(path.join(FILES, "plc_n5chkuvp_2.mdl"));
    assert.strictEqual(moved.length, still.length);
    // Mesh by mesh: the moving one's bitmap is the material of the still one's texture and UV box; untextured, none.
    const want = new Map();
    still.forEach((m, i) => {
      if (m.bitmap === "NULL") return assert.strictEqual(moved[i].bitmap, "NULL", m.name);
      const pivot = F.uvPivot(m.tverts), name = F.motionName(m.bitmap, motion, pivot);
      assert.strictEqual(moved[i].bitmap, name, m.name);
      if (!want.has(name)) want.set(name, { material: name, texture: m.bitmap.toLowerCase(), motion, pivot });
    });
    assert.ok(want.size > 0, "plc_a03 has no textured mesh");
    assert.deepStrictEqual(j.materials, [...want.values()]);
    console.log(`     plc_a03 moving: ${moved.length} meshes, ${want.size} material(s): ` + [...want.values()].map((m) => `${m.material} (${m.texture}, round ${m.pivot.join(" ")})`).join(", "));
    // Each beside the model in data\files, floatdisk.js's text, texture0 the crate's own; the committed shader unchanged.
    const states = byName(j);
    for (const m of want.values()) {
      assert.strictEqual(states[m.material + ".mtr"], "new", m.material);
      assert.ok(j.files.some((x) => x.file === `data/files/${m.material}.mtr`), m.material + " isn't named from the repo's root");
      assert.strictEqual(fs.readFileSync(path.join(FILES, m.material + ".mtr"), "latin1"), F.motionMaterialText(m));
      assert.ok(!fs.existsSync(path.join(SAVED, m.material + ".mtr")), m.material + " is in saved\\");
    }
    assert.strictEqual(states[SHADER], "unchanged");
    assert.ok(fs.readFileSync(path.join(FILES, SHADER)).equals(shaderBytes), "the committed shader isn't floatdisk.js's, CRLF");
    // The shader is listed in the Floating Disk's made.txt (the generators' committed file); the Composer's made.txt lists
    // neither it nor a material. Git ignores the materials (build output), not the shader.
    assert.ok(fs.readFileSync(path.join(root, "tools", "data", "floatdisk", "made.txt"), "utf8").split(/\r?\n/).includes("data/files/" + SHADER), "made.txt doesn't list the shader");
    assert.strictEqual(madeTxt(), kept, "the Composer's made.txt changed");
    const ignored = (f) => spawnSync("git", ["check-ignore", "-q", "--no-index", "data/files/" + f], { cwd: REPO, windowsHide: true }).status === 0;
    assert.ok(ignored([...want.keys()][0] + ".mtr"), "a material isn't git-ignored");
    assert.ok(!ignored(SHADER), "the shader is git-ignored");
  });

  check("a moving build built again changes nothing; a material or our shader in the way is rewritten, someone's shader refused", () => {
    ok(build(uvDome({ scroll: [0, 0.25] }), ["--json", "--saved", SAVED]));  // (the crate's check above cleared the dome's files)
    ok(build(uvCrate({ turn: 30 }), ["--json"]));
    const before = snapshot();
    const a = ok(build(uvDome({ scroll: [0, 0.25] }), ["--json", "--saved", SAVED]));
    const b = ok(build(uvCrate({ turn: 30 }), ["--json"]));
    for (const j of [a, b]) {
      assert.ok(j.files.some((x) => /\.mtr$/.test(x.file)), "no material: " + JSON.stringify(j.files));
      assert.ok(j.files.every((x) => x.state === "unchanged"), JSON.stringify(j.files.filter((x) => x.state !== "unchanged")));
    }
    assert.deepStrictEqual(snapshot(), before);
    // A file of a material's name is the generator's (the name fixes its bytes), and so is a shader carrying the shader's
    // first line (an earlier version): both rewritten. Someone's vsn5uvmove.shd is refused, nothing written.
    const MAT = a.materials[0].material;
    fs.writeFileSync(path.join(SAVED, MAT + ".mtr"), "customshadervs vslit\r\n");
    fs.writeFileSync(path.join(SAVED, SHADER), F.MOTION_SHADER_MARK + "\r\n// an earlier version\r\n");
    const fixed = byName(ok(build(uvDome({ scroll: [0, 0.25] }), ["--json", "--saved", SAVED])));
    assert.deepStrictEqual([fixed[MAT + ".mtr"], fixed[SHADER]], ["rebuilt", "rebuilt"]);
    fs.writeFileSync(path.join(SAVED, SHADER), "// someone's own shader\r\n");
    const kept = snapshot();
    refused(build(uvDome({ scroll: [0, 0.25] }), ["--json", "--saved", SAVED]), /vsn5uvmove\.shd is there and wasn't made by this generator/);
    assert.deepStrictEqual(snapshot(), kept);
    fs.writeFileSync(path.join(SAVED, SHADER), shaderBytes);
  });

  check("a spell mesh's moving own file: its texture copied beside the draft stays its own (the draft's material names it)", () => {
    // The own-file check's crate (parts\n5_chkcrate.mdl, its texture a TGA beside it), turning (W1: a breathing one is
    // clamped - the next check).
    const parts = path.join(folder, "parts");
    const tga = (shade) => Buffer.concat([Buffer.from([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 2, 0, 32, 8]), Buffer.alloc(16, shade)]);
    fs.writeFileSync(path.join(parts, "n5_chkcrate.tga"), tga(0x11));
    fs.rmSync(path.join(SAVED, "n5_chkcrate.tga"), { force: true });
    const file = project("chkuvo", { kind: "spellmesh", guide: CIRCLE, variants: [{ name: "1", parts: [
      { file: "parts/n5_chkcrate.mdl", at: [0, 0, 0], motion: { turn: 30 } }] }] });
    const j = ok(build(file, ["--json", "--saved", SAVED]));
    assert.deepStrictEqual([j.materials.map((m) => m.texture), j.shipped.map((s) => s.texture)], [["n5_chkcrate"], ["n5_chkcrate"]]);
    const MAT = j.materials[0].material;
    assert.deepStrictEqual(draftPlanes(path.join(SAVED, "n5m_chkuvo.vfx")).map((p) => p.bitmap), [MAT]);
    assert.ok(fs.readFileSync(path.join(SAVED, "n5_chkcrate.tga")).equals(tga(0x11)));
    assert.ok(fs.readFileSync(path.join(SAVED, MAT + ".mtr"), "latin1").split("\n").includes("texture0 n5_chkcrate"));
    // Changed beside the part: rewritten beside the draft - its marked draft names the material, and the material the texture.
    fs.writeFileSync(path.join(parts, "n5_chkcrate.tga"), tga(0x22));
    assert.strictEqual(byName(ok(build(file, ["--json", "--saved", SAVED])))["n5_chkcrate.tga"], "rebuilt");
    assert.ok(fs.readFileSync(path.join(SAVED, "n5_chkcrate.tga")).equals(tga(0x22)));
  });

  // W1 (#39, the design's addendum (c); TMO-2, the owner, 2026-11-18: "when it shrank the texture being tiled and wrapping
  // would show a bit at the bottom edge of the dome" - "go with 1 for the wrap"): a moving texture that breathes and doesn't
  // scroll, on a mesh whose UVs stay within one repeat, is clamped - its material names its copy (no texture0), the
  // picture copied under the material's name with a TXI of the source's lines and the game's clamp line (clamp 3),
  // beside the material wherever it goes: a spell mesh's draft in --saved, a placeable's model in data\files.
  const SYM = "fxpa_symbl_003";
  const clampedFiles = (dir, mat) => fs.readdirSync(dir).filter((f) => f.toLowerCase().startsWith(mat + ".")).sort();
  check("W1: a spell mesh's breathing From-above dome (TMO-2's: fxpa_symbl_003, Turn 30, Breathe 0.2) is clamped - its .mtr names the copy, fxpa_symbl_003's TGA copied under its name with its TXI + clamp 3, beside the draft in --saved; again unchanged", () => {
    clearMoving();
    const files = snapshot(), kept = madeTxt();
    const motion = { turn: 30, breathe: 0.2 }, pivot = [0.5, 0.5], MAT = F.motionName(SYM, motion, pivot, true);
    assert.notStrictEqual(MAT, F.motionName(SYM, motion, pivot));
    const file = project("chkclamp", { kind: "spellmesh", guide: { shape: "circle", diameter: 2, height: 0 }, variants: [{ name: "1", parts: [
      { shape: { type: "dome", radius: 1, mapping: "above", colour: [1, 0.502, 0], texture: SYM, blend: "additive" }, at: [0, 0, 0], motion }] }] });
    const said = build(file, ["--check", "--saved", SAVED]).out.split(/\r?\n/);
    assert.ok(said.includes(`  material ${MAT}: ${SYM} turns 30 degrees a second, breathes 0.2 at 0.5 a second, round 0.5 0.5, clamped: ${SYM} copied as ${MAT}.tga ` +
      `with ${MAT}.txi (its TXI and clamp 3) - written into ${SAVED}, with ${SHADER}`), said.filter((l) => /material/.test(l)).join("\n"));
    const j = ok(build(file, ["--json", "--saved", SAVED]));
    assert.deepStrictEqual(j.materials, [{ material: MAT, texture: SYM, motion, pivot, clamp: true }]);
    assert.deepStrictEqual(draftPlanes(path.join(SAVED, "n5m_chkclamp.vfx")).map((x) => x.bitmap), [MAT]);
    // Beside the draft: the material (no texture0: the copy route), the copy and its TXI, the shader - all new.
    const states = byName(j);
    assert.deepStrictEqual(states, { "n5m_chkclamp.vfx": "new", [MAT + ".mtr"]: "new", [MAT + ".tga"]: "new", [MAT + ".txi"]: "new", [SHADER]: "new" });
    const mtr = fs.readFileSync(path.join(SAVED, MAT + ".mtr"), "latin1");
    assert.strictEqual(mtr, F.motionMaterialText({ texture: SYM, motion, pivot, clamp: true }));
    assert.ok(!/texture0/i.test(mtr), mtr);
    const sym = rd.image(SYM, []);
    assert.ok(fs.readFileSync(path.join(SAVED, MAT + ".tga")).equals(sym.tga), "the copy isn't the game's " + SYM + ".tga");
    const txi = fs.readFileSync(path.join(SAVED, MAT + ".txi"), "latin1");
    assert.strictEqual(txi, F.clampedTxi(sym.txi));
    // (DC: its lines but the decal mark the game's has - our material's colour applies, never the mesh's before it.)
    assert.ok(F.txiDecal(sym.txi) && !F.txiDecal(txi) && /\r\nclamp 3\r\n$/.test(txi) && F.txiAdditive(txi), JSON.stringify(txi));
    // Nothing in data\, nothing in made.txt; built again: every file unchanged.
    const after = snapshot();
    for (const f of Object.keys(after)) if (!f.startsWith(SAVED)) assert.strictEqual(after[f], files[f], f);
    assert.strictEqual(madeTxt(), kept, "made.txt changed");
    const again = ok(build(file, ["--json", "--saved", SAVED]));
    assert.ok(again.files.every((x) => x.state === "unchanged"), JSON.stringify(again.files));
    // A copy or TXI of the material's name in the way is the generator's (the name fixes its bytes): rewritten.
    fs.writeFileSync(path.join(SAVED, MAT + ".txi"), "clamp 0\r\n");
    assert.strictEqual(byName(ok(build(file, ["--json", "--saved", SAVED])))[MAT + ".txi"], "rebuilt");
  });

  check("W1: a placeable's breathing Soft dome (Additive, From above) is clamped - the soft texture's copy and its TXI (blending additive + clamp 3) in data\\files beside the model, git-ignored", () => {
    clearMoving();
    const kept = madeTxt(), motion = { breathe: 0.3 }, pivot = [0.5, 0.5], MAT = F.motionName(ADD, motion, pivot, true);
    const file = project("chkclp", { kind: "placeable", guide: { shape: "circle", diameter: 1, height: 0 }, placeable: THROUGH, variants: [{ name: "1", row: 14161, parts: [
      { shape: { type: "dome", radius: 0.4, alpha: 0.3, blend: "additive", mapping: "above" }, at: [0, 0, 0], motion }] }] });
    const j = ok(build(file, ["--json"]));
    assert.deepStrictEqual(j.materials, [{ material: MAT, texture: ADD, motion, pivot, clamp: true }]);
    assert.ok(fs.readFileSync(path.join(FILES, "plc_n5chkclp.mdl"), "latin1").includes(`\r\n  bitmap ${MAT}\r\n`), "the model doesn't name " + MAT);
    assert.deepStrictEqual(clampedFiles(FILES, MAT), [MAT + ".mtr", MAT + ".tga", MAT + ".txi"]);
    assert.ok(fs.readFileSync(path.join(FILES, MAT + ".tga")).equals(softBytes([0.6, 0.8, 1])), "the copy isn't the soft texture");
    assert.strictEqual(fs.readFileSync(path.join(FILES, MAT + ".txi"), "latin1"), "blending additive\nclamp 3\n");
    assert.ok(j.files.some((x) => x.file === `data/files/${MAT}.tga`) && j.files.some((x) => x.file === `data/files/${MAT}.txi`), JSON.stringify(j.files));
    assert.strictEqual(madeTxt(), kept, "made.txt changed");
    const ignored = (f) => spawnSync("git", ["check-ignore", "-q", "--no-index", "data/files/" + f], { cwd: REPO, windowsHide: true }).status === 0;
    for (const f of [MAT + ".tga", MAT + ".txi", MAT + ".dds"]) assert.ok(ignored(f), f + " isn't git-ignored");
  });

  check("W1: nothing copied for a motion that repeats - a scrolling breath, a dome tiled (Repeat around 2), a turn alone: their .mtr names texture0", () => {
    clearMoving();
    const dome = (mapping, extra) => Object.assign({ type: "dome", radius: 1, texture: SYM, mapping }, extra);
    const file = project("chkrep", { kind: "spellmesh", guide: { shape: "circle", diameter: 2, height: 0 }, variants: [{ name: "1", parts: [
      { shape: dome("above"), at: [0, 0, 0], motion: { scroll: [0, 0.25], breathe: 0.2 } },
      { shape: dome("wrap", { repeat_around: 2 }), at: [3, 0, 0], motion: { breathe: 0.2 } },
      { shape: dome("above"), at: [-3, 0, 0], motion: { turn: 30 } }] }] });
    const j = ok(build(file, ["--json", "--saved", SAVED]));
    assert.strictEqual(j.materials.length, 3);
    assert.ok(j.materials.every((m) => !("clamp" in m)), JSON.stringify(j.materials));
    // (MV: texture0 fxpa_symbl_003's copy - decal dropped, unclamped: none of these moves sideways only - and beside the
    // .mtr only its own TXI, the texture's blending line; no picture under the material's name.)
    const symImage = rd.image(SYM, []), G0 = F.copyName(SYM, 0, F.copyKey(symImage.txi, symImage.dds || symImage.tga));
    for (const m of j.materials) {
      assert.deepStrictEqual(clampedFiles(SAVED, m.material), [m.material + ".mtr", m.material + ".txi"], m.material);
      assert.ok(fs.readFileSync(path.join(SAVED, m.material + ".mtr"), "latin1").split("\n").includes("texture0 " + G0), m.material);
      assert.strictEqual(fs.readFileSync(path.join(SAVED, m.material + ".txi"), "latin1"), "blending additive\n", m.material);
    }
  });

  check("W1: a spell mesh's breathing own file is clamped - its picture copied from beside the part; the texture shipped beside the draft stays its own (the material's name gives it)", () => {
    const parts = path.join(folder, "parts");
    const tga = (shade) => Buffer.concat([Buffer.from([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 2, 0, 32, 8]), Buffer.alloc(16, shade)]);
    fs.writeFileSync(path.join(parts, "n5_chkcrate.tga"), tga(0x33));
    fs.rmSync(path.join(SAVED, "n5_chkcrate.tga"), { force: true });
    const file = project("chkclo", { kind: "spellmesh", guide: CIRCLE, variants: [{ name: "1", parts: [
      { file: "parts/n5_chkcrate.mdl", at: [0, 0, 0], motion: { breathe: 0.2, rate: 1 } }] }] });
    const j = ok(build(file, ["--json", "--saved", SAVED]));
    assert.deepStrictEqual(j.materials.map((m) => [m.texture, m.clamp]), [["n5_chkcrate", true]]);
    const MAT = j.materials[0].material;
    assert.ok(fs.readFileSync(path.join(SAVED, MAT + ".tga")).equals(tga(0x33)), "the copy isn't the TGA beside the part");
    assert.strictEqual(fs.readFileSync(path.join(SAVED, MAT + ".txi"), "latin1"), "clamp 3\n");
    // Changed beside the part: the shipped copy and the clamped copy both rewritten - the marked draft names the material,
    // the material's name its texture (no texture0 to read).
    fs.writeFileSync(path.join(parts, "n5_chkcrate.tga"), tga(0x44));
    const again = byName(ok(build(file, ["--json", "--saved", SAVED])));
    assert.deepStrictEqual([again["n5_chkcrate.tga"], again[MAT + ".tga"], again[MAT + ".txi"]], ["rebuilt", "rebuilt", "unchanged"]);
    assert.ok(fs.readFileSync(path.join(SAVED, MAT + ".tga")).equals(tga(0x44)));
  });

  // DC (#39; SHP-8, the owner, 2026-11-19: "Go"): a still shape's library texture whose TXI says decal - or a flipbook on
  // a mesh within one repeat - is copied under its own n5l_ name, its picture and a TXI of its lines minus decal (+ clamp 2,
  // v, within one repeat), beside what names it: the game then draws the shape lit, its Colour showing, and its frame
  // never wraps at the rim. A still Soft shape within one repeat names its clamped soft texture (its TXI: clamp 2). A
  // moving one, a plain library texture and a game part as before.
  // (A copy's name hashes its key: the game texture's TXI text and its picture's bytes, as the copy path finds them.)
  const copyOf = (t, clamp) => { const i = rd.image(t, []); return F.copyName(t, clamp, F.copyKey(i.txi, i.dds || i.tga)); };
  const FLAME = "fxpa_flame02", C2 = copyOf(FLAME, 2), C0 = copyOf(FLAME, 0);
  const copyFiles = (dir) => fs.readdirSync(dir).filter((f) => /^n5l_/i.test(f)).sort();
  const clearCopies = () => { for (const dir of [FILES, SAVED]) for (const f of copyFiles(dir)) fs.rmSync(path.join(dir, f)); };
  const ring = (colour, extra) => ({ shape: Object.assign({ type: "cylinder", radius: 1, height: 0.6, top: 1.17, texture: FLAME, colour, alpha: 0.97 }, extra), at: [0, 0, 0] });
  check("DC: a spell mesh's still flame ring (SHP-8's: Cylinder (open), Top 1.17, fxpa_flame02, green) names its copy - fxpa_flame02's TGA under n5l_<...> with its TXI minus decal + clamp 2, beside the draft in --saved; a red ring the same copy; again unchanged", () => {
    clearCopies();
    const files = snapshot(), kept = madeTxt();
    const file = project("chkring", { kind: "spellmesh", guide: { shape: "circle", diameter: 2.4, height: 0 }, variants: [{ name: "1", parts: [ring([0.137, 0.922, 0.314])] },
      { name: "2", parts: [ring([1, 0, 0])] }] });
    const said = build(file, ["--check", "--saved", SAVED]).out.split(/\r?\n/);
    assert.ok(said.includes(`  texture ${C2}: ${FLAME} copied without its decal mark, clamped in v (${C2}.tga, ${C2}.txi: its TXI without decal, and clamp 2) - written into ${SAVED}`),
      said.join("\n"));
    const j = ok(build(file, ["--json", "--saved", SAVED]));
    assert.deepStrictEqual(j.copies, [{ copy: C2, texture: FLAME, clamp: 2 }]);
    const planes = j.variants.map((v) => draftPlanes(path.join(SAVED, v.model + ".vfx")));
    assert.deepStrictEqual(planes.map((ps) => ps.map((p) => p.bitmap)), [[C2], [C2]]);
    // Its material as before: at Glow 1 its Colour as selfillum - what the game, drawing the copy lit, now shows.
    assert.deepStrictEqual(planes.map((ps) => ps[0].selfillum), [[0.137, 0.922, 0.314].map(Math.fround), [1, 0, 0]]);
    // Beside the drafts: the copy and its TXI, new - one copy for both colours.
    const flame = rd.image(FLAME, []);
    assert.ok(flame && flame.tga && !flame.dds && F.txiDecal(flame.txi) && !!F.txiCycle(flame.txi), "the game's fxpa_flame02: a TGA and a decal flipbook TXI");
    assert.deepStrictEqual(copyFiles(SAVED), [C2 + ".tga", C2 + ".txi"]);
    assert.deepStrictEqual([byName(j)[C2 + ".tga"], byName(j)[C2 + ".txi"]], ["new", "new"]);
    assert.ok(fs.readFileSync(path.join(SAVED, C2 + ".tga")).equals(flame.tga), "the copy isn't the game's fxpa_flame02.tga");
    const txi = fs.readFileSync(path.join(SAVED, C2 + ".txi"), "latin1");
    assert.strictEqual(txi, F.copiedTxi(flame.txi, 2));
    assert.deepStrictEqual([F.txiDecal(txi), F.txiClampBits(txi), F.txiCycle(txi), F.txiAdditive(txi)], [false, 2, F.txiCycle(flame.txi), true]);
    // Nothing in data\, nothing in made.txt; built again: unchanged; a copy's file of its name in the way is the
    // generator's (the name fixes its bytes): rewritten.
    const after = snapshot();
    for (const f of Object.keys(after)) if (!f.startsWith(SAVED)) assert.strictEqual(after[f], files[f], f);
    assert.strictEqual(madeTxt(), kept, "made.txt changed");
    assert.ok(ok(build(file, ["--json", "--saved", SAVED])).files.every((x) => x.state === "unchanged"));
    fs.writeFileSync(path.join(SAVED, C2 + ".txi"), "decal 1\r\n");
    assert.strictEqual(byName(ok(build(file, ["--json", "--saved", SAVED])))[C2 + ".txi"], "rebuilt");
    assert.strictEqual(fs.readFileSync(path.join(SAVED, C2 + ".txi"), "latin1"), txi);
  });

  check("DC: a placeable's still glyph dome (TIN-1's fxpa_symbl_003, From above, orange) and a tiled flame ring (Repeat up 2: copied, no clamp) - their copies in data\\files beside the model, git-ignored; a plain library texture, a moving flame ring and a game part as before", () => {
    clearCopies();
    clearMoving();
    const kept = madeTxt(), SYM = "fxpa_symbl_003", G2 = copyOf(SYM, 2);
    const file = project("chkcopy", { kind: "placeable", guide: { shape: "circle", diameter: 2, height: 0 }, placeable: THROUGH, variants: [{ name: "1", row: 14162, parts: [
      { shape: { type: "dome", radius: 1, mapping: "above", texture: SYM, colour: [1, 0.502, 0] }, at: [0, 0, 0] },
      Object.assign(ring([1, 1, 1], { repeat_up: 2 }), { at: [3, 0, 0] }),
      { shape: { type: "dome", radius: 1, texture: "fxpa_symbl_001" }, at: [-3, 0, 0] },
      Object.assign(ring([1, 1, 1]), { at: [0, 3, 0], motion: { scroll: [0, 0.25] } }),
      { model: "plc_a03", at: [0, -3, 0] }] }] });
    const j = ok(build(file, ["--json"]));
    assert.deepStrictEqual(j.copies, [{ copy: G2, texture: SYM, clamp: 2 }, { copy: C0, texture: FLAME, clamp: 0 }]);
    const mdl = fs.readFileSync(path.join(FILES, j.variants[0].model + ".mdl"), "latin1");
    const bitmaps = [...mdl.matchAll(/\r\n {2}bitmap (\S+)\r\n/g)].map((m) => m[1]);
    // The dome's copy, the tiled ring's, fxpa_symbl_001 as it is (not decal, not a flipbook), the moving ring's material
    // (MV: texture0 its copy - it scrolls up, so the tiled ring's unclamped one; before MV the game's fxpa_flame02), then the
    // crate's own textures - none copied.
    assert.deepStrictEqual(bitmaps.slice(0, 3), [G2, C0, "fxpa_symbl_001"]);
    assert.ok(F.MOTION_TEXTURE.test(bitmaps[3]) && bitmaps.length > 4 && !bitmaps.slice(4).some((b) => /^n5[lu]_/i.test(b)), bitmaps.join(" "));
    assert.deepStrictEqual(j.materials.map((m) => [m.material, m.texture]), [[bitmaps[3], C0]]);
    assert.ok(fs.readFileSync(path.join(FILES, bitmaps[3] + ".mtr"), "latin1").split("\n").includes("texture0 " + C0));
    assert.deepStrictEqual(copyFiles(FILES), [C0 + ".tga", C0 + ".txi", G2 + ".tga", G2 + ".txi"].sort());
    const sym = rd.image(SYM, []), flame = rd.image(FLAME, []);
    assert.ok(fs.readFileSync(path.join(FILES, G2 + ".tga")).equals(sym.tga) && fs.readFileSync(path.join(FILES, C0 + ".tga")).equals(flame.tga));
    assert.deepStrictEqual([G2, C0].map((n) => fs.readFileSync(path.join(FILES, n + ".txi"), "latin1")), [F.copiedTxi(sym.txi, 2), F.copiedTxi(flame.txi, 0)]);
    assert.deepStrictEqual([F.txiClampBits(F.copiedTxi(flame.txi, 0)), F.txiDecal(F.copiedTxi(flame.txi, 0)), F.txiDecal(F.copiedTxi(sym.txi, 2))], [0, false, false]);
    assert.ok(j.files.some((x) => x.file === `data/files/${G2}.tga`) && j.files.some((x) => x.file === `data/files/${G2}.txi`), JSON.stringify(j.files));
    assert.strictEqual(madeTxt(), kept, "made.txt changed");
    const ignored = (f) => spawnSync("git", ["check-ignore", "-q", "--no-index", "data/files/" + f], { cwd: REPO, windowsHide: true }).status === 0;
    for (const f of [G2 + ".tga", G2 + ".txi", G2 + ".dds"]) assert.ok(ignored(f), f + " isn't git-ignored");
  });

  check("DC: a spell mesh's still Soft shapes within one repeat name their clamped soft textures - their own names, a TXI saying clamp 2 (Additive: blending additive and clamp 2) beside the draft; tiled (Repeat up 2) as before", () => {
    for (const f of shapeFiles()) fs.rmSync(f);
    const colour = [0.6, 0.8, 1], N = F.shapeTextureName({ colour, clamp: true }), A = F.shapeTextureName({ colour, blend: "additive", clamp: true });
    const file = project("chksoft", { kind: "spellmesh", guide: { shape: "circle", diameter: 2, height: 0 }, variants: [{ name: "1", parts: [
      { shape: { type: "dome", radius: 1 }, at: [0, 0, 0] }, { shape: { type: "cylinder", radius: 1, blend: "additive" }, at: [3, 0, 0] },
      { shape: { type: "dome", radius: 1, repeat_up: 2 }, at: [-3, 0, 0] }] }] });
    const said = build(file, ["--check", "--saved", SAVED]).out.split(/\r?\n/);
    for (const l of [`  texture ${N}: a shape's soft texture, colour 0.6 0.8 1, clamped in v (${N}.txi beside it: clamp 2) - written into ${SAVED}`,
      `  texture ${A}: a shape's soft texture, colour 0.6 0.8 1, additive, clamped in v (${A}.txi beside it: blending additive, clamp 2) - written into ${SAVED}`,
      `  texture ${SOFT}: a shape's soft texture, colour 0.6 0.8 1 - written into ${SAVED}`]) assert.ok(said.includes(l), l + "\n" + said.join("\n"));
    const j = ok(build(file, ["--json", "--saved", SAVED]));
    assert.deepStrictEqual(j.shapes, [{ texture: N, colour, clamp: true }, { texture: A, colour, blend: "additive", clamp: true }, { texture: SOFT, colour }]);
    assert.deepStrictEqual(draftPlanes(path.join(SAVED, j.variants[0].model + ".vfx")).map((p) => p.bitmap), [N, A, SOFT]);
    assert.deepStrictEqual([N, A].map((n) => fs.readFileSync(path.join(SAVED, n + ".txi"), "latin1")), ["clamp 2\n", "blending additive\nclamp 2\n"]);
    assert.ok(!fs.existsSync(path.join(SAVED, SOFT + ".txi")), "a tiled Normal soft texture got a TXI");
    for (const n of [N, A, SOFT]) assert.ok(fs.readFileSync(path.join(SAVED, n + ".tga")).equals(softBytes(colour)), n + ".tga isn't the colour's soft texture");
  });

  // MV (#39; the owner, 2026-11-19: "go"): a moving texture's material gets a TXI of its own - its texture's blending and map lines:
  // the engine takes a mesh's blend only from its bitmap's TXI - and a moving shape's texture0 is the still one's (its
  // copy for a decal texture or a flipbook, clamped in v only while it moves sideways only).
  check("MV: a spell mesh's flame ring scrolling round (DC-1's, Scroll round 0.5) names a material whose .mtr names the still ring's copy (clamp 2) as texture0, its own TXI (blending additive) beside it in --saved; scrolling up, its copy unclamped; an Additive soft dome scrolling up, its TXI; again unchanged", () => {
    clearCopies();
    clearMoving();
    const ADD = "blending additive\n", RING = { scroll: [0.5, 0] }, UP = { scroll: [0, 0.25] }, P = [0.5, 0.5], A = F.shapeTextureName({ colour: [0.6, 0.8, 1], blend: "additive" });
    const file = project("chkmv", { kind: "spellmesh", guide: { shape: "circle", diameter: 2.4, height: 0 }, variants: [{ name: "1", parts: [
      Object.assign(ring([0.137, 0.922, 0.314]), { motion: RING }), Object.assign(ring([1, 0, 0]), { at: [3, 0, 0], motion: UP }),
      { shape: { type: "dome", radius: 1, blend: "additive" }, at: [-3, 0, 0], motion: UP }] }] });
    const M2 = F.motionName(C2, RING, P, false, { side: true, txi: ADD }), M0 = F.motionName(C0, UP, P, false, { txi: ADD }), MA = F.motionName(A, UP, P, false, { txi: ADD });
    const said = build(file, ["--check", "--saved", SAVED]).out.split(/\r?\n/);
    assert.ok(said.includes(`  material ${M2}: ${C2} scrolls 0.5 0 a second, round 0.5 0.5, clamped in v (scrolling sideways only), ${M2}.txi beside it: blending additive - ` +
      `written into ${SAVED}, with vsn5uvmove.shd`), said.join("\n"));
    const j = ok(build(file, ["--json", "--saved", SAVED]));
    assert.deepStrictEqual(j.copies, [{ copy: C2, texture: FLAME, clamp: 2 }, { copy: C0, texture: FLAME, clamp: 0 }]);
    assert.deepStrictEqual(j.materials, [{ material: M2, texture: C2, motion: RING, pivot: P, side: true, txi: ADD }, { material: M0, texture: C0, motion: UP, pivot: P, txi: ADD },
      { material: MA, texture: A, motion: UP, pivot: P, txi: ADD }]);
    assert.deepStrictEqual(draftPlanes(path.join(SAVED, j.variants[0].model + ".vfx")).map((p) => p.bitmap), [M2, M0, MA]);
    for (const [m, t] of [[M2, C2], [M0, C0], [MA, A]]) {
      assert.strictEqual(fs.readFileSync(path.join(SAVED, m + ".mtr"), "latin1"), F.motionMaterialText({ texture: t, motion: m === M2 ? RING : UP, pivot: P }), m);
      assert.strictEqual(fs.readFileSync(path.join(SAVED, m + ".txi"), "latin1"), ADD, m);
      assert.ok(!fs.existsSync(path.join(SAVED, m + ".tga")) && !fs.existsSync(path.join(SAVED, m + ".dds")), m + ": a picture under the material's name");
    }
    // The copies beside it: the still ring's own (clamp 2: the game's fxpa_flame02.tga, its TXI minus decal + clamp 2), and
    // the unclamped one; the soft texture and its TXI.
    const flame = rd.image(FLAME, []);
    assert.deepStrictEqual([C2, C0].map((n) => fs.readFileSync(path.join(SAVED, n + ".txi"), "latin1")), [F.copiedTxi(flame.txi, 2), F.copiedTxi(flame.txi, 0)]);
    assert.strictEqual(fs.readFileSync(path.join(SAVED, A + ".txi"), "latin1"), F.SOFT_TXI);
    // Built again: unchanged; a TXI of a material's name is the generator's (the name fixes its bytes): rewritten.
    assert.ok(ok(build(file, ["--json", "--saved", SAVED])).files.every((x) => x.state === "unchanged"));
    fs.writeFileSync(path.join(SAVED, M2 + ".txi"), "blending punchthrough\r\n");
    assert.strictEqual(byName(ok(build(file, ["--json", "--saved", SAVED])))[M2 + ".txi"], "rebuilt");
    assert.strictEqual(fs.readFileSync(path.join(SAVED, M2 + ".txi"), "latin1"), ADD);
  });

  // AB (#39; the owner, 2026-11-23: "for these effects can I pick an existing weapon mesh instead of using a custom one?",
  // then "set it up and make 1 handed swords the first weapon, you can pick one at random"): an Additive game weapon -
  // shortsword 012, one texture (w_metal_tex: a TGA, its TXI an environment map) on its three pieces - lit by itself at its
  // tint, each textured mesh naming a copy of its texture made for added light (its TXI blending additive), written beside
  // what names it as DC's copies are.
  const SWORD = ["wswss_b_012", "wswss_m_012", "wswss_t_012"], METAL = "w_metal_tex", TINT = [0.72, 0.86, 1];
  const addOf = (t) => { const i = rd.image(t, []); return F.copyName(t, 0, F.copyKey(i.txi, i.dds || i.tga), true); };
  check("AB: a spell mesh's Additive shortsword (wswss 012, tinted) - its draft's planes name w_metal_tex's copy made for added light, lit by themselves at the tint (ambient and diffuse 0); the copy (the game's picture) and its TXI (its lines minus decal and blending + blending additive) beside the draft in --saved; the Normal sword names the game's own; a breathing one's W1 copies of its copy (blending additive + clamp 3); again unchanged", () => {
    clearCopies();
    const files = snapshot(), kept = madeTxt(), A = addOf(METAL);
    const file = project("chkswd", { kind: "spellmesh", guide: { shape: "circle", diameter: 0.5, height: 0 }, variants: [
      { name: "1", parts: [{ model: SWORD, at: [0, 0, 0], scale: 1.2, tilt: [90, 0], tint: TINT, blend: "additive" }] },
      { name: "2", parts: [{ model: SWORD, at: [0, 0, 0], scale: 1.2, tilt: [90, 0], tint: TINT }] },
      { name: "3", parts: [{ model: SWORD, at: [0, 0, 0], scale: 1.2, tilt: [90, 0], tint: TINT, blend: "additive", motion: { breathe: 0.3 } }] }] });
    assert.ok(fs.readFileSync(file, "utf8").includes('"tint": [0.72, 0.86, 1], "blend": "additive" }'), "the project's file doesn't carry its blend after its tint");
    const said = build(file, ["--check", "--saved", SAVED]).out.split(/\r?\n/);
    assert.ok(said.includes(`  texture ${A}: ${METAL} copied for added light, an Additive part's (${A}.tga, ${A}.txi: its TXI without blending, and blending additive) - ` +
      `written into ${SAVED}`), said.join("\n"));
    const j = ok(build(file, ["--json", "--saved", SAVED]));
    assert.deepStrictEqual(j.copies, [{ copy: A, texture: METAL, clamp: 0, additive: true }]);
    const [add, normal] = j.variants.map((v) => draftPlanes(path.join(SAVED, v.model + ".vfx")));
    assert.deepStrictEqual([add.map((p) => p.bitmap), normal.map((p) => p.bitmap.toLowerCase())], [[A, A, A], [METAL, METAL, METAL]]);
    // Lit by itself: selfillum the tint, ambient and diffuse 0 (written: not the draft's defaults); the Normal sword its
    // model's 1 1 1 times the tint, no glow.
    assert.deepStrictEqual(add.map((p) => [p.selfillum, p.ambient, p.diffuse]), add.map(() => [TINT.map(Math.fround), [0, 0, 0], [0, 0, 0]]));
    assert.deepStrictEqual(normal.map((p) => [p.selfillum, p.ambient, p.diffuse]), normal.map(() => [[0, 0, 0], TINT.map(Math.fround), TINT.map(Math.fround)]));
    // Beside the drafts: the copy (the game's TGA) and its TXI, new; its name its own - never DC's for the texture.
    const metal = rd.image(METAL, []);
    assert.ok(metal && metal.tga && !metal.dds && /^envmaptexture /im.test(metal.txi) && !F.txiAdditive(metal.txi), "the game's w_metal_tex: a TGA, its TXI an environment map, not additive");
    assert.deepStrictEqual(copyFiles(SAVED), [A + ".tga", A + ".txi"]);
    assert.deepStrictEqual([byName(j)[A + ".tga"], byName(j)[A + ".txi"]], ["new", "new"]);
    assert.ok(fs.readFileSync(path.join(SAVED, A + ".tga")).equals(metal.tga), "the copy isn't the game's w_metal_tex.tga");
    const txi = fs.readFileSync(path.join(SAVED, A + ".txi"), "latin1");
    assert.strictEqual(txi, F.additiveTxi(metal.txi));
    assert.deepStrictEqual([F.txiAdditive(txi), F.txiDecal(txi), /^envmaptexture TTR01__ref01\r$/m.test(txi), txi.endsWith("\r\nblending additive\r\n")], [true, false, true, true]);
    assert.notStrictEqual(A, copyOf(METAL, 0));
    // Breathing within one repeat (W1; the sword's UVs stay within 0..1): each piece's clamped material's copy is of its own
    // Additive copy - its picture the game's, its TXI the copy's (blending additive) and the game's clamp line.
    const breath = draftPlanes(path.join(SAVED, j.variants[2].model + ".vfx"));
    assert.ok(breath.length === 3 && breath.every((p) => F.MOTION_TEXTURE.test(p.bitmap)), breath.map((p) => p.bitmap).join(" "));
    assert.ok(j.materials.length === 3 && j.materials.every((m) => m.texture === A && m.clamp === true), JSON.stringify(j.materials));
    for (const p of breath) {
      assert.strictEqual(fs.readFileSync(path.join(SAVED, p.bitmap + ".txi"), "latin1"), F.clampedTxi(F.additiveTxi(metal.txi)), p.bitmap);
      assert.ok(fs.readFileSync(path.join(SAVED, p.bitmap + ".tga")).equals(metal.tga), p.bitmap + ".tga isn't the game's w_metal_tex.tga");
    }
    // Nothing in data\, nothing in made.txt; built again: unchanged; its TXI in the way (DC's say) rewritten.
    const after = snapshot();
    for (const f of Object.keys(after)) if (!f.startsWith(SAVED)) assert.strictEqual(after[f], files[f], f);
    assert.strictEqual(madeTxt(), kept, "made.txt changed");
    assert.ok(ok(build(file, ["--json", "--saved", SAVED])).files.every((x) => x.state === "unchanged"));
    fs.writeFileSync(path.join(SAVED, A + ".txi"), F.copiedTxi(metal.txi, 0));
    assert.strictEqual(byName(ok(build(file, ["--json", "--saved", SAVED])))[A + ".txi"], "rebuilt");
    assert.strictEqual(fs.readFileSync(path.join(SAVED, A + ".txi"), "latin1"), txi);
  });
  check("AB: a placeable's Additive sword - its model names the copy, lit by itself (selfillumcolor 1 1 1 untinted, ambient and diffuse 0), the copy and its TXI in data\\files beside it, git-ignored, made.txt as it was; a dyed Additive part refused, nothing written", () => {
    clearCopies();
    const kept = madeTxt(), A = addOf(METAL);
    const file = project("chkswdp", { kind: "placeable", guide: { shape: "circle", diameter: 1, height: 0 }, placeable: THROUGH, variants: [{ name: "1", row: 14163, parts: [
      { model: SWORD, at: [0, 0, 0], blend: "additive" }] }] });
    const j = ok(build(file, ["--json"]));
    assert.deepStrictEqual(j.copies, [{ copy: A, texture: METAL, clamp: 0, additive: true }]);
    const mdl = fs.readFileSync(path.join(FILES, j.variants[0].model + ".mdl"), "latin1");
    assert.deepStrictEqual([...mdl.matchAll(/\r\n {2}bitmap (\S+)\r\n/g)].map((m) => m[1]), [A, A, A]);
    for (const line of ["ambient 0 0 0", "diffuse 0 0 0", "selfillumcolor 1 1 1"]) assert.strictEqual(mdl.split(`\r\n  ${line}\r\n`).length - 1, 3, line);
    assert.deepStrictEqual(copyFiles(FILES), [A + ".tga", A + ".txi"]);
    assert.strictEqual(fs.readFileSync(path.join(FILES, A + ".txi"), "latin1"), F.additiveTxi(rd.image(METAL, []).txi));
    assert.ok(j.files.some((x) => x.file === `data/files/${A}.tga`) && j.files.some((x) => x.file === `data/files/${A}.txi`), JSON.stringify(j.files));
    assert.strictEqual(madeTxt(), kept, "made.txt changed");
    const ignored = (f) => spawnSync("git", ["check-ignore", "-q", "--no-index", "data/files/" + f], { cwd: REPO, windowsHide: true }).status === 0;
    for (const f of [A + ".tga", A + ".txi", A + ".dds"]) assert.ok(ignored(f), f + " isn't git-ignored");
    // A dyed part (helm_001: the game has its texture only as a PLT) can't be Additive: refused, saying why, nothing written.
    const before = snapshot();
    const helm = project("chkhelma", { kind: "spellmesh", guide: { shape: "circle", diameter: 0.5, height: 0 }, variants: [{ name: "1", parts: [
      { model: "helm_001", at: [0, 0, 0], blend: "additive" }] }] });
    refused(build(helm, ["--json", "--saved", SAVED]),
      new RegExp(`^helm_001: ${DEF}: a dyed texture \\(the game's PLT baked in the part's colours\\) - a dyed part can't be Additive: set its Blend to Normal$`));
    assert.deepStrictEqual(snapshot(), before);
  });

  // TX (#39; the owner, 2026-11-23, of the brass sword times the blue tint reading blue-green: "cas we just use the mesh,
  // change the texture to something white and tint that?"): a part's Texture. Greyscale - each texture a grey copy, its
  // pixels decoded (the bench's core.js) and each its luminance (Rec. 601), its alpha kept; White - the plain white of our
  // own (w_metal_tex's alpha is its environment map's shine: no white copy of it).
  const lookOf = (t, look, additive) => { const i = rd.image(t, []); return F.copyName(t, 0, F.copyKey(i.txi, i.dds || i.tga), { additive, look }); };
  const whiteFiles = (dir) => fs.readdirSync(dir).filter((f) => [F.whiteName(), F.whiteName({ additive: true })].includes(f.replace(/\.(tga|txi)$/i, ""))).sort();
  const clearWhites = () => { for (const dir of [FILES, SAVED]) for (const f of whiteFiles(dir)) fs.rmSync(path.join(dir, f)); };
  check("TX: a spell mesh's sword Greyscale and Additive - its planes name w_metal_tex's grey copy (both marks), lit by itself at the tint; the copy its decoded pixels in grey (Rec. 601, its alpha kept: a 32-bit TGA) with its TXI additiveTxi's, beside the draft in --saved; White - the plain white, no TXI, the model's material times the tint; again unchanged", () => {
    clearCopies();
    clearWhites();
    const files = snapshot(), kept = madeTxt(), G = lookOf(METAL, "greyscale", true), WN = F.whiteName();
    const file = project("chkswt", { kind: "spellmesh", guide: { shape: "circle", diameter: 0.5, height: 0 }, variants: [
      { name: "1", parts: [{ model: SWORD, at: [0, 0, 0], scale: 1.2, tilt: [90, 0], tint: TINT, texture: "greyscale", blend: "additive" }] },
      { name: "2", parts: [{ model: SWORD, at: [0, 0, 0], scale: 1.2, tilt: [90, 0], tint: TINT, texture: "white" }] }] });
    assert.ok(fs.readFileSync(file, "utf8").includes('"tint": [0.72, 0.86, 1], "texture": "greyscale", "blend": "additive" }'), "the project's file: its texture after its tint");
    const said = build(file, ["--check", "--saved", SAVED]).out.split(/\r?\n/);
    for (const line of [`  texture ${G}: ${METAL} in grey (its luminance), a Greyscale part's, for added light (${G}.tga, ${G}.txi: its TXI without blending, ` +
      `and blending additive) - written into ${SAVED}`, `  texture ${WN}: the plain white (8 x 8, ours), a White part's - written into ${SAVED}`]) {
      assert.ok(said.includes(line), "no line: " + line + "\n" + said.join("\n"));
    }
    const j = ok(build(file, ["--json", "--saved", SAVED]));
    assert.deepStrictEqual(j.copies, [{ copy: G, texture: METAL, clamp: 0, additive: true, look: "greyscale" }, { copy: WN, white: true }]);
    const [grey, white] = j.variants.map((v) => draftPlanes(path.join(SAVED, v.model + ".vfx")));
    assert.deepStrictEqual([grey.map((p) => p.bitmap), white.map((p) => p.bitmap)], [[G, G, G], [WN, WN, WN]]);
    assert.deepStrictEqual(grey.map((p) => [p.selfillum, p.ambient, p.diffuse]), grey.map(() => [TINT.map(Math.fround), [0, 0, 0], [0, 0, 0]]));
    assert.deepStrictEqual(white.map((p) => [p.selfillum, p.diffuse]), white.map(() => [[0, 0, 0], TINT.map(Math.fround)]));
    // The grey copy: w_metal_tex's TGA decoded as the stage decodes it, each pixel its luminance, its alpha (its shine) kept.
    const metal = rd.image(METAL, []), pixels = core.decodeTga(metal.tga), tga = fs.readFileSync(path.join(SAVED, G + ".tga"));
    assert.ok(F.hasAlpha(pixels) && !F.whiteKeepsAlpha(metal.txi, pixels), "w_metal_tex: its alpha used, as its environment map's shine");
    assert.ok(tga.equals(F.lookTga("greyscale", pixels)), G + ".tga isn't w_metal_tex in grey");
    assert.deepStrictEqual([tga[16], tga[17], tga.length], [32, 8, 18 + pixels.width * pixels.height * 4]);
    const back = core.decodeTga(tga);
    let grey3 = true, luma = true, alpha = true;
    for (let i = 0; i < back.data.length; i += 4) {
      const s = pixels.data, y = Math.round(0.299 * s[i] + 0.587 * s[i + 1] + 0.114 * s[i + 2]);
      if (back.data[i] !== back.data[i + 1] || back.data[i] !== back.data[i + 2]) grey3 = false;
      if (back.data[i] !== y) luma = false;
      if (back.data[i + 3] !== s[i + 3]) alpha = false;
    }
    assert.deepStrictEqual([grey3, luma, alpha], [true, true, true], "the copy read back: grey, its luminance, its alpha");
    assert.strictEqual(fs.readFileSync(path.join(SAVED, G + ".txi"), "latin1"), F.additiveTxi(metal.txi));
    // The plain white: 8 x 8, 24-bit, white; no TXI (Normal).
    assert.ok(fs.readFileSync(path.join(SAVED, WN + ".tga")).equals(F.tgaBytes(F.whiteTexture())), WN + ".tga isn't the plain white");
    assert.deepStrictEqual([copyFiles(SAVED), whiteFiles(SAVED)], [[G + ".tga", G + ".txi"], [WN + ".tga"]]);
    // Nothing in data\, nothing in made.txt; built again: unchanged.
    const after = snapshot();
    for (const f of Object.keys(after)) if (!f.startsWith(SAVED)) assert.strictEqual(after[f], files[f], f);
    assert.strictEqual(madeTxt(), kept, "made.txt changed");
    assert.ok(ok(build(file, ["--json", "--saved", SAVED])).files.every((x) => x.state === "unchanged"));
  });
  check("TX: a placeable's White Additive sword - the Additive plain white and its TXI (blending additive) in data\\files, git-ignored, owned by its name; a dyed part White - the plain white; Greyscale refused, nothing written", () => {
    clearCopies();
    clearWhites();
    const kept = madeTxt(), WA = F.whiteName({ additive: true });
    const file = project("chkswtp", { kind: "placeable", guide: { shape: "circle", diameter: 1, height: 0 }, placeable: THROUGH, variants: [{ name: "1", row: 14164, parts: [
      { model: SWORD, at: [0, 0, 0], texture: "white", blend: "additive" }] }] });
    const j = ok(build(file, ["--json"]));
    assert.deepStrictEqual(j.copies, [{ copy: WA, white: true, additive: true }]);
    const mdl = fs.readFileSync(path.join(FILES, j.variants[0].model + ".mdl"), "latin1");
    assert.deepStrictEqual([...mdl.matchAll(/\r\n {2}bitmap (\S+)\r\n/g)].map((m) => m[1]), [WA, WA, WA]);
    assert.deepStrictEqual([copyFiles(FILES), whiteFiles(FILES)], [[], [WA + ".tga", WA + ".txi"]]);
    assert.strictEqual(fs.readFileSync(path.join(FILES, WA + ".txi"), "latin1"), "blending additive\n");
    assert.strictEqual(madeTxt(), kept, "made.txt changed");
    const ignored = (f) => spawnSync("git", ["check-ignore", "-q", "--no-index", "data/files/" + f], { cwd: REPO, windowsHide: true }).status === 0;
    for (const f of [WA + ".tga", WA + ".txi"]) assert.ok(ignored(f), f + " isn't git-ignored");
    // Its file in the way is the generator's (the name fixes its bytes): rewritten.
    fs.writeFileSync(path.join(FILES, WA + ".txi"), "decal 1\r\n");
    assert.strictEqual(byName(ok(build(file, ["--json"])))[WA + ".txi"], "rebuilt");
    // A dyed part: White the plain white (nothing of its bake needed); Greyscale refused, saying why, nothing written.
    const helmW = project("chkhelmw", { kind: "spellmesh", guide: { shape: "circle", diameter: 0.5, height: 0 }, variants: [{ name: "1", parts: [
      { model: "helm_001", at: [0, 0, 0], texture: "white" }] }] });
    const jw = ok(build(helmW, ["--json", "--saved", SAVED]));
    assert.ok(draftPlanes(path.join(SAVED, jw.variants[0].model + ".vfx")).every((p) => p.bitmap === F.whiteName()), "the dyed helmet's planes name the plain white");
    const before = snapshot();
    const helmG = project("chkhelmg", { kind: "spellmesh", guide: { shape: "circle", diameter: 0.5, height: 0 }, variants: [{ name: "1", parts: [
      { model: "helm_001", at: [0, 0, 0], texture: "greyscale" }] }] });
    refused(build(helmG, ["--json", "--saved", SAVED]),
      new RegExp(`^helm_001: ${DEF}: a dyed texture \\(the game's PLT baked in the part's colours\\) - a dyed part can't be Greyscale: set its Texture to White or Own$`));
    assert.deepStrictEqual(snapshot(), before);
  });

  // The probe (TMO-1's): tools\data\composer\uvprobe.js writes n5m_uvprobe - seven domes in a row, three moving by the
  // texture0 route (the material names the texture), three by the copy route (the texture copied under the material's
  // name, its TXI with it) and a seventh by the texture0 route with the texture's TXI beside the material under its n5u_
  // name (no TGA) - with their materials, the shader, the soft texture, the copies and that TXI, into a bench build's
  // vfxedit\saved only, and adds it to the bench's list of spell meshes (vfxedit\meshes.txt) for + mesh.
  check("the probe writes seven domes, seven materials - four with texture0 - the shader, three copies and an n5u_ TXI without its TGA, into a temporary saved\\ only", () => {
    const vfxedit = path.join(root, "build", "vfxedit"), saved = path.join(vfxedit, "saved");
    fs.mkdirSync(saved, { recursive: true });
    fs.writeFileSync(path.join(vfxedit, "meshes.txt"), "n5m_other\n");
    const probe = (args) => {
      const r = spawnSync(process.execPath, [path.join(folder, "uvprobe.js"), ...args, "--game", GAME, "--tools", TOOLS], { encoding: "utf8", maxBuffer: 64 << 20, windowsHide: true });
      return { code: r.status, out: r.stdout || "", err: r.stderr || "" };
    };
    const tree = () => {
      const s = {};
      const walk = (dir) => {
        for (const f of fs.readdirSync(dir)) {
          const at = path.join(dir, f), st = fs.statSync(at);
          if (st.isDirectory()) walk(at);
          else s[at] = st.mtimeMs + ":" + crypto.createHash("sha1").update(fs.readFileSync(at)).digest("hex");
        }
      };
      walk(root);
      return s;
    };
    // Refused: no --saved, a folder that isn't a build's vfxedit\saved (<copy>\saved, the vfxedit folder), one not there.
    const before = tree();
    for (const args of [[], ["--saved", SAVED], ["--saved", vfxedit], ["--saved", path.join(root, "nope", "vfxedit", "saved")]]) {
      const r = probe(args);
      assert.strictEqual(r.code, 1, JSON.stringify(args) + ": exit " + r.code);
      assert.match(r.err, /^uvprobe: --saved <folder>: a bench build's vfxedit\\saved/m, r.err);
    }
    assert.deepStrictEqual(tree(), before);
    const r = probe(["--saved", saved]);
    assert.strictEqual(r.code, 0, "uvprobe.js exited " + r.code + ": " + r.err.trim());
    const after = tree();
    const changed = Object.keys(after).filter((f) => after[f] !== before[f]).map((f) => path.relative(vfxedit, f).split(path.sep).join("/")).sort();
    // The draft: the Composer's mark, seven domes, each naming its own material.
    const planes = draftPlanes(path.join(saved, "n5m_uvprobe.vfx"));
    const mats = planes.map((p) => p.bitmap);
    assert.ok(mats.length === 7 && mats.every((m) => F.MOTION_TEXTURE.test(m)) && new Set(mats).size === 7, mats.join(" "));
    const copies = mats.slice(3, 6), seventh = mats[6];
    // Written: these, into that saved\ (and the bench's list beside it) - nothing else anywhere; the seventh's TXI and no TGA.
    assert.deepStrictEqual(changed, ["meshes.txt", "saved/n5m_uvprobe.vfx", `saved/${ADD}.tga`, `saved/${ADD}.txi`, `saved/${SHADER}`,
      ...mats.map((m) => `saved/${m}.mtr`), ...copies.flatMap((m) => [`saved/${m}.tga`, `saved/${m}.txi`]), `saved/${seventh}.txi`].sort());
    assert.ok(!fs.readdirSync(saved).some((f) => f.toLowerCase().startsWith(seventh + ".") && !/\.(mtr|txi)$/i.test(f)), "the seventh has a texture under its name");
    // meshes.txt was there (listing another spell mesh): rewritten with n5m_uvprobe added, the others kept.
    assert.ok(r.out.split(/\r?\n/).includes("rebuilt   meshes.txt"), r.out);
    assert.strictEqual(fs.readFileSync(path.join(vfxedit, "meshes.txt"), "utf8"), "n5m_other\nn5m_uvprobe\n");
    // Domes 1-3 and 7 the texture0 route (the material names the texture), 4-6 the copy route (none). The motions: 1 / 4
    // scroll up / down, 2 / 5 turn 30 / -30 (fxpa_symbl_003, a glyph, additive by its TXI), 3 / 6 breathe 0.3 at 0.5 / 1 a
    // second, 7 turns 90 (fxpa_symbl_003). Each floatdisk.js's material, named for its texture, motion and pivot (the
    // middle of the picture: Wrapped 0..1, From above 0..1).
    const SYM = "fxpa_symbl_003";
    const motions = [{ scroll: [0, 0.25] }, { turn: 30 }, { breathe: 0.3, rate: 0.5 }, { scroll: [0, -0.25] }, { turn: -30 }, { breathe: 0.3, rate: 1 }, { turn: 90 }];
    const textures = [ADD, SYM, ADD, ADD, SYM, ADD, SYM];
    mats.forEach((m, k) => {
      const mat = { texture: textures[k], motion: motions[k], pivot: [0.5, 0.5] };
      assert.strictEqual(m, F.motionName(mat.texture, mat.motion, mat.pivot), "dome " + (k + 1));
      assert.strictEqual(fs.readFileSync(path.join(saved, m + ".mtr"), "latin1"), F.motionMaterialText(mat, { copy: k >= 3 && k <= 5 }), "dome " + (k + 1));
    });
    // The copies: the soft texture made again with its TXI (Additive); fxpa_symbl_003's from the game with its own TXI
    // (decal, additive). The seventh: fxpa_symbl_003's TXI alone under its material's name. The texture0 route's soft
    // texture beside them; the shader.
    const sym = rd.image(SYM, []);
    assert.ok(sym && sym.tga && F.txiAdditive(sym.txi), "the game's fxpa_symbl_003: a TGA and an additive TXI");
    for (const k of [0, 2]) {
      assert.ok(fs.readFileSync(path.join(saved, copies[k] + ".tga")).equals(softBytes([0.6, 0.8, 1])), "dome " + (k + 4));
      assert.strictEqual(fs.readFileSync(path.join(saved, copies[k] + ".txi"), "latin1"), "blending additive\n", "dome " + (k + 4));
    }
    assert.ok(fs.readFileSync(path.join(saved, copies[1] + ".tga")).equals(sym.tga));
    assert.strictEqual(fs.readFileSync(path.join(saved, copies[1] + ".txi"), "latin1"), sym.txi);
    assert.strictEqual(fs.readFileSync(path.join(saved, seventh + ".txi"), "latin1"), sym.txi);
    assert.ok(fs.readFileSync(path.join(saved, ADD + ".tga")).equals(softBytes([0.6, 0.8, 1])));
    assert.strictEqual(fs.readFileSync(path.join(saved, ADD + ".txi"), "latin1"), "blending additive\n");
    assert.ok(fs.readFileSync(path.join(saved, SHADER)).equals(shaderBytes));
    // The domes: radius 0.4 (0.8 m wide), faint (alpha 0.3), see-through, 1 m apart along x and clear of the character -
    // the texture0 route's at -3, -2, -1 (1, 2, 3) and its seventh at -4, the copy route's at 3, 2, 1 (4, 5, 6), so each
    // side reads scroll, turn, breathe from its end in - the texture0 route's 0.4 m high, the copy route's 0.7.
    const box = (p) => { const xs = [], zs = []; for (let i = 0; i < p.verts.length; i += 3) { xs.push(p.verts[i]); zs.push(p.verts[i + 2]); } return [Math.min(...xs), Math.max(...xs), Math.min(...zs), Math.max(...zs)]; };
    planes.forEach((p, k) => {
      const [x0, x1, z0, z1] = box(p), centre = [-3, -2, -1, 3, 2, 1, -4][k];
      near((x0 + x1) / 2, centre, 1e-4);
      near(x1 - x0, 0.8, 1e-4);
      near(z0, 0, 1e-4);
      near(z1, k >= 3 && k <= 5 ? 0.7 : 0.4, 1e-4);
      assert.ok(Math.min(Math.abs(x0), Math.abs(x1)) >= 0.6 - 1e-4, `dome ${k + 1} reaches within ${Math.min(Math.abs(x0), Math.abs(x1))} m of the character`);
      assert.deepStrictEqual([p.alpha, p.transparencyhint], [Math.fround(0.3), 1], "dome " + (k + 1));
    });
    // Again: every file unchanged, none touched.
    const again = probe(["--saved", saved]);
    assert.strictEqual(again.code, 0, again.err);
    const states = again.out.split(/\r?\n/).map((l) => l.match(/^(new|rebuilt|unchanged)\s+(\S+)$/)).filter(Boolean).map((x) => x[1]);
    assert.ok(states.length === changed.length && states.every((s) => s === "unchanged"), again.out);
    assert.deepStrictEqual(tree(), after);
    // A file in its way it didn't make: refused, nothing written.
    fs.writeFileSync(path.join(saved, "n5m_uvprobe.vfx"), "# someone's draft\r\n");
    const kept = tree();
    const no = probe(["--saved", saved]);
    assert.strictEqual(no.code, 1, "exit " + no.code);
    assert.match(no.err, /n5m_uvprobe\.vfx is there and wasn't made by this generator/);
    assert.deepStrictEqual(tree(), kept);
  });
  // BK (#39; the owner, 2026-11-24, of zotbord's flame cylinder tinted blue: "there are still traces of the original red
  // flame color of the texture ... is it possible to desaturate the texture, to remove any color information, and then add
  // the tint?" - "your recommendations", B): zotbord's own cylinder (its committed project: fxpa_flame02, Colour 0.376
  // 0.388 0.808, Glow 0.45, a scroll round) with Texture as Greyscale and its Colour baked into the copy. Its plane names
  // its moving material, whose texture0 is fxpa_flame02's grey copy times the blue - a TGA, its TXI fxpa_flame02's minus
  // decal, with clamp 2 - and its material is white, Glow's split kept. The pixel check: in every pixel of the copy R <= B
  // and G <= B, and every pixel bright enough to have a hue (its largest channel 16 or more) within a few degrees of the
  // Colour's hue - where the source's own pixels times the Colour (the material tint as before) are far off it.
  const hueOf = (r, g, b) => {
    const mx = Math.max(r, g, b), mn = Math.min(r, g, b), d = mx - mn;
    if (d === 0) return null;
    const h = mx === r ? ((g - b) / d) % 6 : mx === g ? (b - r) / d + 2 : (r - g) / d + 4;
    return (h * 60 + 360) % 360;
  };
  const hueGap = (a, b) => { const d = Math.abs(a - b) % 360; return d > 180 ? 360 - d : d; };
  check("BK: zotbord's cylinder Greyscale, its Colour baked in - its moving material's texture0 the grey copy times the blue (a TGA, its TXI fxpa_flame02's minus decal, clamp 2): R <= B and G <= B in every pixel, one hue; its plane's material white, Glow's split kept; again unchanged", () => {
    clearCopies();
    const zot = JSON.parse(fs.readFileSync(path.join(__dirname, "zotbord.json"), "utf8"));
    const own = zot.variants[0].parts[0], shape = Object.assign({}, own.shape, { look: "greyscale", colour_in: "texture" });
    const file = project("chkzotbk", { kind: "spellmesh", guide: zot.guide, variants: [{ name: "1", parts: [Object.assign({}, own, { shape })] }] });
    assert.ok(fs.readFileSync(file, "utf8").includes('"blend": "additive", "look": "greyscale", "colour_in": "texture" }'), "the shape's file: look and colour_in after its blend");
    const j = ok(build(file, ["--json", "--saved", SAVED]));
    const flame = rd.image("fxpa_flame02", []), bytes = flame.dds || flame.tga, key = F.copyKey(flame.txi, bytes);
    const G = F.copyName("fxpa_flame02", F.CLAMP_V, key, { look: "greyscale", colour: shape.colour });
    assert.deepStrictEqual(j.copies, [{ copy: G, texture: "fxpa_flame02", clamp: F.CLAMP_V, look: "greyscale", colour: shape.colour }]);
    const planes = draftPlanes(path.join(SAVED, j.variants[0].model + ".vfx"));
    const material = planes[0].bitmap, mtr = fs.readFileSync(path.join(SAVED, material + ".mtr"), "latin1");
    assert.ok(F.MOTION_TEXTURE.test(material) && planes.every((p) => p.bitmap === material), JSON.stringify(planes.map((p) => p.bitmap)));
    assert.ok(new RegExp(`^texture0 ${G}\\s*$`, "m").test(mtr), mtr);
    const glow = shape.glow, f = Math.fround;
    assert.deepStrictEqual(planes.map((p) => [p.selfillum, p.ambient, p.diffuse]), planes.map(() => [[glow, glow, glow].map(f), [1 - glow, 1 - glow, 1 - glow].map(f), [1 - glow, 1 - glow, 1 - glow].map(f)]));
    assert.strictEqual(fs.readFileSync(path.join(SAVED, G + ".txi"), "latin1"), F.copiedTxi(flame.txi, F.CLAMP_V));
    // The pixels.
    const tga = fs.readFileSync(path.join(SAVED, G + ".tga")), back = core.decodeTga(tga), source = flame.dds ? core.decodeDds(flame.dds) : core.decodeTga(flame.tga);
    assert.ok(tga.equals(F.lookTga("greyscale", source, shape.colour)), G + ".tga isn't fxpa_flame02 in grey times its Colour");
    const want = hueOf(...shape.colour);
    let bluest = true, gap = 0, hued = 0, oldGap = 0, red = 0;
    for (let i = 0; i < back.data.length; i += 4) {
      const [r, g, b] = [back.data[i], back.data[i + 1], back.data[i + 2]];
      if (r > b || g > b) bluest = false;
      if (Math.max(r, g, b) >= 16) { const h = hueOf(r, g, b); if (h !== null) { hued++; gap = Math.max(gap, hueGap(h, want)); } }
      // (before: the material tint - its own pixel times the Colour)
      const s = [0, 1, 2].map((c) => Math.round(source.data[i + c] * shape.colour[c]));
      if (Math.max(...s) >= 16) { const h = hueOf(...s); if (h !== null) oldGap = Math.max(oldGap, hueGap(h, want)); }
      if (s[0] > s[2]) red++;
    }
    console.log(`     zotbord's copy ${G}: ${back.width} x ${back.height}; R <= B and G <= B everywhere ${bluest}; ${hued} pixels with a hue, the most off the Colour's ` +
      `(${want.toFixed(1)} deg) ${gap.toFixed(2)} deg - the Colour as a tint over fxpa_flame02 (before): ${oldGap.toFixed(1)} deg, ${red} pixels redder than blue`);
    assert.ok(bluest && hued > 0 && gap <= 6, `R <= B ${bluest}, ${hued} hued, the most ${gap} deg off`);
    assert.ok(oldGap > gap && red > 0, "the tint before had no red to take out: the check proves nothing");
    // Again: unchanged.
    assert.ok(ok(build(file, ["--json", "--saved", SAVED])).files.every((x) => x.state === "unchanged"));
  });
  check("BK: a model part Greyscale with its Tint baked in - its planes the grey copy times the tint, their material the model's own (untinted); Additive lit at white", () => {
    clearCopies();
    const file = project("chkswbk", { kind: "spellmesh", guide: { shape: "circle", diameter: 0.5, height: 0 }, variants: [
      { name: "1", parts: [{ model: SWORD, at: [0, 0, 0], scale: 1.2, tilt: [90, 0], tint: TINT, texture: "greyscale", colour_in: "texture", blend: "additive" }] }] });
    assert.ok(fs.readFileSync(file, "utf8").includes('"texture": "greyscale", "colour_in": "texture", "blend": "additive" }'), "the project's file: colour_in after its texture");
    const j = ok(build(file, ["--json", "--saved", SAVED]));
    const metal = rd.image(METAL, []), G = F.copyName(METAL, 0, F.copyKey(metal.txi, metal.dds || metal.tga), { additive: true, look: "greyscale", colour: TINT });
    assert.deepStrictEqual(j.copies, [{ copy: G, texture: METAL, clamp: 0, additive: true, look: "greyscale", colour: TINT }]);
    const planes = draftPlanes(path.join(SAVED, j.variants[0].model + ".vfx"));
    assert.deepStrictEqual(planes.map((p) => [p.bitmap, p.selfillum, p.ambient, p.diffuse]), planes.map(() => [G, [1, 1, 1], [0, 0, 0], [0, 0, 0]]));
    const pixels = core.decodeTga(metal.tga);
    assert.ok(fs.readFileSync(path.join(SAVED, G + ".tga")).equals(F.lookTga("greyscale", pixels, TINT)));
    assert.strictEqual(fs.readFileSync(path.join(SAVED, G + ".txi"), "latin1"), F.additiveTxi(metal.txi));
  });
  // PS (2026-12-01, #203): the five Platonic solids through the generators with no route of their own - a placeable's
  // model and a spell mesh's draft carry each one's mesh (both sides, each face's triangles its own vertices, the faces'
  // smoothing groups), Sits Ahead moved forward; built again, unchanged.
  check("PS: the five solids in a placeable's model (each face's group, both sides) and a spell mesh's draft (Sits Ahead forward); again unchanged", () => {
    const parts = F.SHAPE_SOLIDS.map((type, i) => ({ shape: { type, radius: 0.5, repeat_up: 2 }, at: [1.2 * i - 2.4, 0, 0] }));
    const tris = { tetrahedron: 12, cube: 24, octahedron: 24, dodecahedron: 60, icosahedron: 60 };
    const plc = project("chksolid",{ kind: "placeable", guide: { shape: "rect", width: 6, length: 1.2, height: 0 }, placeable: THROUGH, variants: [
      { name: "1", row: 14195, parts }] });
    const j = ok(build(plc, ["--json"]));
    const mdl = fs.readFileSync(path.join(FILES, j.variants[0].model + ".mdl"), "latin1").split("\r\n");
    for (const type of F.SHAPE_SOLIDS) {
      const model = F.shapeModel(F.readShape({ type, radius: 0.5, repeat_up: 2 }, "s")), m = model.meshes[0], n = tris[type];
      // Its node (the generator names it j<nn>_<its type>), its vertices, then its faces with their groups.
      const node = mdl.findIndex((l) => new RegExp(`^node trimesh j\\d\\d_${type}$`).test(l)), end = mdl.indexOf("endnode", node);
      assert.ok(node > 0, `${type}: no mesh (${mdl.filter((l) => /^node trimesh /.test(l)).join(", ")})`);
      const own = mdl.slice(node, end), verts = own.indexOf(`  verts ${6 * n}`), at = own.indexOf(`  faces ${2 * n}`);
      assert.ok(verts > 0 && at > verts, `${type}: no "verts ${6 * n}" then "faces ${2 * n}"`);
      const groups = own.slice(at + 1, at + 1 + 2 * n).map((l) => Number(l.trim().split(/\s+/)[3]));
      assert.deepStrictEqual(groups, m.groups, type);
    }
    assert.ok(ok(build(plc, ["--json"])).files.every((x) => x.state === "unchanged"));
    const spell = project("chksolm",{ kind: "spellmesh", guide: { shape: "circle", diameter: 2, height: 0 }, variants: [
      { name: "1", parts: [{ shape: { type: "icosahedron", radius: 1, sits: "ahead", repeat_up: 2 }, at: [0, 0, 0] }] }] });
    const s = ok(build(spell, ["--json", "--saved", SAVED]));
    assert.deepStrictEqual([s.variants[0].meshes, s.variants[0].triangles], [1, 120]);
    const planes = draftPlanes(path.join(SAVED, s.variants[0].model + ".vfx"));
    assert.deepStrictEqual([planes.length, planes[0].verts.length / 3, planes[0].faces.length / 3], [1, 360, 120]);
    const ys = planes[0].verts.filter((_, i) => i % 3 === 1);
    near(Math.min(...ys), 0, 1e-4);
    assert.ok(Math.max(...ys) > 1.5, `the icosahedron Ahead reaches ${Math.max(...ys)} forward`);
    assert.ok(ok(build(spell, ["--json", "--saved", SAVED])).files.every((x) => x.state === "unchanged"));
  });
} finally {
  fs.rmSync(root, { recursive: true, force: true });
}

console.log(failed ? `composer build check: ${failed} failed` : "composer build check: all pass");
process.exitCode = failed ? 1 : 0;
