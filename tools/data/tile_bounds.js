// The tile blockers' table (#166 step 3; owner, 2026-11-23: "it's a column connected to the wall by an arch" - "Sure,
// let's go ahead with step 3"). A tile's tall obstacle that its walkmesh draws in 3D (a face that blocks sight -
// surfacemat.2da LineOfSight 1 - and can't be walked on) needs nothing: the engine's sight already stops at it. One its
// walkmesh draws only as a flat no-walk hole in the floor - the hall's wall columns, a statue's plinth - the engine
// sees over: for each such footprint, how tall the tile model's own drawn geometry standing on it rises (mdlmesh
// --columns: src/data/tile_columns.h - the shaft, what it carries, never an arch or a ceiling floating over it) makes a
// box in the tile's own space. Every tileset the game has (its .set files), each tile model once. Built at build time
// from the player's game by build_derived.js into the build's data\tile_bounds.txt (git-ignored: the game's numbers);
// the DLL places each area's boxes by its tiles (core/object_cover.cpp).
// The finer fit (owner, 2026-11-24: "See through: B"): each footprint's box split into plan cells and height bands, a
// cell kept where the model's own geometry fills it, the kept ones merged into as few boxes as can be (mdlmesh
// --columns' "fit" lines: data/tile_columns.h FitFootprint) - bars and railings leave nothing or their frame, a thin
// figure on a wide base keeps its shape, a column stays one box. A footprint whose cells are all gaps has no box. The
// "column" lines' coverage and solidity (the see-through count, 2026-11-24) are kept per footprint in `boxes`.
// The fit fix (2026-11-24): the cells dropped a tree's trunk, a cactus, a post - narrow solid things; mdlmesh boxes each
// at its own width where the cells leave it out (data/tile_columns.h, the tight fallback). What's see-through is the
// material's: a mesh's transparencyhint, or its texture's alpha cutting it out - mdlmesh --bitmaps names the textures
// the models draw with, and those whose alpha channel's mean is under CUTOUT_ALPHA go to --columns as cut out
// (alphaMean: the game's tile textures are BioWare's DDS - its header gives the mean - or TGA).
//   derive({ res, names, reader, twoDa, fill }) -> { text, boxes, rows, before, dropped, tiles, tilesets, footprints,
//   low, misses, cutout } (fill: mdlmesh --columns' count parameters, the kept fill first, for the count only; default
//   the reader's own. cutout: the textures passed as cut out)
//   (names: the game's resource names of a type, game_data.js's resourceNames bound to the game)
"use strict";
const fs = require("fs");
const os = require("os");
const path = require("path");
const { execFileSync } = require("child_process");

const SET = 2013, MDL = 2002, WOK = 2016, TWODA = 2017, TGA = 3, DDS = 2033;
// A texture cut out by its alpha (2026-11-24's count of the 4-channel textures of the opaque meshes standing on the
// footprints, by their alpha's mean): tree foliage 0.22-0.52, grass cards 0.44, ferns 0.30, water's edge 0.39, a
// skeleton's 0.23 - and the solid things' atlases with a few cut-out bits 0.63 (crystals, its alpha their shine) to
// 0.92, a planter's 0.73, a well's parts 0.87, bark, wood and walls 1.00.
const CUTOUT_ALPHA = 0.6;
const INSIDE = 4.7 + 0.31;  // walkmesh.py's footprints(): metres from the tile's centre
const MAX_SIZE = 6.5;
const MIN_HEIGHT = 0.3;  // rules::kCoverMinHeight

// "[TILEn] Model=..." of a .set -> the tile models, in order.
function setModels(text) {
  const out = [];
  let inTile = false;
  for (const raw of String(text).split(/\r?\n/)) {
    const line = raw.trim();
    if (line.startsWith("[")) inTile = /^\[TILE\d+\]$/i.test(line);
    else if (inTile && /^model\s*=/i.test(line)) out.push(line.split("=")[1].trim().toLowerCase());
  }
  return out;
}

// surfacemat.2da -> material -> [lineOfSight, walk]
function surfacemat(text, twoDa) {
  const table = twoDa(text);
  const out = new Map();
  for (const [row, r] of table.rows) out.set(row, [Number(r.LineOfSight) || 0, Number(r.Walk) || 0]);
  return out;
}

// An ASCII walkmesh -> [{ m, tri: [[x, y, z] * 3] }] in tile space (the node's position and turn applied).
function parseWok(text) {
  const lines = String(text).split(/\r?\n/);
  let pos = [0, 0, 0], rot = [0, 0, 1, 0], verts = [];
  const faces = [];
  for (let i = 0; i < lines.length; i++) {
    const t = lines[i].trim().split(/\s+/);
    if (t[0] === "position" && t.length >= 4) pos = t.slice(1, 4).map(Number);
    else if (t[0] === "orientation" && t.length >= 5) rot = t.slice(1, 5).map(Number);
    else if (t[0] === "verts") {
      const n = Number(t[1]);
      verts = [];
      for (let k = 1; k <= n; k++) verts.push(lines[i + k].trim().split(/\s+/).slice(0, 3).map(Number));
      i += n;
    } else if (t[0] === "faces") {
      const n = Number(t[1]);
      for (let k = 1; k <= n; k++) {
        const f = lines[i + k].trim().split(/\s+/).map(Number);
        faces.push({ m: f[7], tri: [verts[f[0]], verts[f[1]], verts[f[2]]] });
      }
      i += n;
    }
  }
  let [ax, ay, az, angle] = rot;
  const len = Math.hypot(ax, ay, az) || 1;
  ax /= len; ay /= len; az /= len;
  const c = Math.cos(angle), s = Math.sin(angle);
  const turn = ([x, y, z]) => {
    const dot = ax * x + ay * y + az * z;
    const cx = ay * z - az * y, cy = az * x - ax * z, cz = ax * y - ay * x;
    return [x * c + cx * s + ax * dot * (1 - c) + pos[0], y * c + cy * s + ay * dot * (1 - c) + pos[1],
      z * c + cz * s + az * dot * (1 - c) + pos[2]];
  };
  return faces.filter((f) => f.tri.every(Boolean)).map((f) => ({ m: f.m, tri: f.tri.map(turn) }));
}

// The flat no-walk islands in the floor (as tools/testmodule/walkmesh.py's footprints()): [x0, x1, y0, y1, z0, shape]
// - shape: its faces' corners, [x, y] x 3 a face, flat (the fit picks what stands on its own shape, not its rectangle).
function footprints(faces, mats) {
  const solid = faces.filter((f) => (mats.get(f.m) || [1, 1])[1] === 0);
  const parent = solid.map((_, i) => i);
  const find = (i) => { while (parent[i] !== i) { parent[i] = parent[parent[i]]; i = parent[i]; } return i; };
  const seen = new Map();
  solid.forEach((f, i) => {
    for (const p of f.tri) {
      const key = p.map((v) => v.toFixed(2)).join(",");
      if (seen.has(key)) parent[find(i)] = find(seen.get(key));
      else seen.set(key, i);
    }
  });
  const groups = new Map();
  solid.forEach((f, i) => { const r = find(i); if (!groups.has(r)) groups.set(r, []); groups.get(r).push(f); });
  const out = [];
  for (const g of groups.values()) {
    const ps = g.flatMap((f) => f.tri);
    const xs = ps.map((p) => p[0]), ys = ps.map((p) => p[1]), zs = ps.map((p) => p[2]);
    const box = [Math.min(...xs), Math.max(...xs), Math.min(...ys), Math.max(...ys), Math.min(...zs), Math.max(...zs)];
    const size = Math.max(box[1] - box[0], box[3] - box[2]);
    if (box[5] - box[4] >= 0.3 || size < 0.3 || size > MAX_SIZE) continue;
    if (Math.max(...box.slice(0, 4).map(Math.abs)) > INSIDE) continue;
    out.push([box[0], box[1], box[2], box[3], box[4], g.flatMap((f) => f.tri.flatMap((q) => [q[0], q[1]]))]);
  }
  return out;
}

// A texture's alpha channel's mean (0 clear .. 1 opaque); null when it has none (or isn't one of the game's).
function alphaMean(res, name) {
  const dds = res(name, DDS);
  if (dds) {
    if (dds.length < 20 || dds.toString("latin1", 0, 4) === "DDS ") return null;  // (a plain DDS: no tile uses one)
    return dds.readUInt32LE(8) === 4 ? dds.readFloatLE(16) : null;  // BioWare's: width, height, channels, size, mean
  }
  const tga = res(name, TGA);
  if (!tga || tga.length < 18 || tga[16] !== 32 || !(tga[17] & 15) || (tga[2] !== 2 && tga[2] !== 10)) return null;
  const pixels = tga.readUInt16LE(12) * tga.readUInt16LE(14);
  let at = 18 + tga[0] + (tga[1] ? tga.readUInt16LE(5) * Math.ceil(tga[7] / 8) : 0), sum = 0, seen = 0;
  while (seen < pixels && at + 4 <= tga.length) {
    if (tga[2] === 2) { sum += tga[at + 3]; at += 4; seen++; continue; }
    const head = tga[at++], run = (head & 127) + 1;  // RLE: a packet's head, then one pixel repeated or `run` of them
    if (head & 128) { sum += tga[at + 3] * run; at += 4; } else { for (let k = 0; k < run; k++) sum += tga[at + 4 * k + 3]; at += 4 * run; }
    seen += run;
  }
  return seen ? sum / 255 / seen : null;
}

function derive({ res, names, reader, twoDa, fill }) {
  const mat = res("surfacemat", TWODA);
  if (!mat) throw new Error("tile bounds: the game has no surfacemat.2da");
  const mats = surfacemat(mat.toString("latin1"), twoDa);
  const tilesets = names(SET);
  const models = new Set();
  for (const ts of tilesets) {
    const set = res(ts, SET);
    if (set) for (const m of setModels(set.toString("latin1"))) models.add(m);
  }
  const wanted = [];  // { model, prints }
  let misses = 0, binary = 0;
  for (const model of [...models].sort()) {
    const wok = res(model, WOK);
    if (!wok) continue;  // a tile with no walkmesh of its own
    if (wok.readUInt32LE(0) === 0) { binary++; continue; }
    const prints = footprints(parseWok(wok.toString("latin1")), mats);
    if (prints.length) wanted.push({ model, prints });
  }
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "n5_tiles-"));
  const tops = new Map();  // model -> [top per footprint]
  let cutout = [];
  try {
    const list = [];
    for (const w of wanted) {
      const mdl = res(w.model, MDL);
      if (!mdl) { misses++; continue; }
      const file = path.join(dir, w.model + ".mdl");
      fs.writeFileSync(file, mdl);
      list.push([file, ...w.prints.flatMap((p) => [...[p[4], p[0], p[1], p[2], p[3]].map((v) => v.toFixed(3)),
        String(p[5].length / 6), ...p[5].map((v) => v.toFixed(3))])].join(" "));
    }
    const listFile = path.join(dir, "list.txt");
    fs.writeFileSync(listFile, list.join("\n") + "\n");
    const textures = new Set();
    for (const line of execFileSync(reader, ["--bitmaps", listFile], { encoding: "latin1", windowsHide: true, maxBuffer: 64 << 20 }).split(/\r?\n/)) {
      const m = line.match(/^bitmap .+ (\S+)$/);
      if (m) textures.add(m[1]);
    }
    cutout = [...textures].filter((t) => { const a = alphaMean(res, t); return a !== null && a < CUTOUT_ALPHA; }).sort();
    fs.writeFileSync(listFile, ["cutout " + cutout.join(" "), ...list].join("\n") + "\n");
    const said = execFileSync(reader, ["--columns", listFile, ...(fill === undefined ? [] : String(fill).split(" "))],
      { encoding: "latin1", windowsHide: true, maxBuffer: 256 << 20 });
    for (const line of said.split(/\r?\n/)) {
      let m = line.match(/^column (.+) (\d+) (-?[\d.]+)(?: ([\d.]+) ([\d.]+)(?: ([\d.]+) ([\d.]+))?)?$/);
      if (m) {
        const model = path.basename(m[1], ".mdl").toLowerCase();
        if (!tops.has(model)) tops.set(model, []);
        tops.get(model)[Number(m[2])] = { top: Number(m[3]), cover: m[4] === undefined ? null : [Number(m[4]), Number(m[5])],
          solid: m[6] === undefined ? null : [Number(m[6]), Number(m[7])], fit: [], fills: null, pieces: null };
        continue;
      }
      m = line.match(/^fit (.+) (\d+)((?: -?[\d.]+){6})$/);
      if (m) {
        const entry = tops.get(path.basename(m[1], ".mdl").toLowerCase())[Number(m[2])];
        entry.fit.push(m[3].trim().split(" ").map(Number));
        continue;
      }
      m = line.match(/^fills (.+) (\d+)((?: \d+){10})$/);
      if (m) {
        tops.get(path.basename(m[1], ".mdl").toLowerCase())[Number(m[2])].fills = m[3].trim().split(" ").map(Number);
        continue;
      }
      m = line.match(/^pieces (.+) (\d+) (\d+) (\d+) (\d+)$/);
      if (m) {
        tops.get(path.basename(m[1], ".mdl").toLowerCase())[Number(m[2])].pieces =
          { sunk: Number(m[3]), solid: Number(m[4]), boxes: Number(m[5]) };
        continue;
      }
      m = line.match(/^# model (.+?) unreadable/);
      if (m) misses++;
    }
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
  const out = [
    "# nwn5e tile blockers (#166 step 3): generated at build time by tools/data/tile_bounds.js from this machine's",
    "# game - every tileset's tiles' flat no-walk footprints, and how tall the model's geometry standing on each rises",
    "# (mdlmesh --columns), fitted to it in cells (the finer fit: bars leave nothing) - never committed (the game's numbers).",
    "# <tile model> <x0> <x1> <y0> <y1> <z0> <z1>: a box in the tile's own space, metres.",
  ];
  const f = (x) => (Math.round(x * 1000) / 1000).toString();
  let rows = 0, low = 0, footprintsSeen = 0, before = 0, dropped = 0;
  const boxes = [];  // every footprint measured: { model, print, top, cover }
  const tilesWith = new Set();
  for (const w of wanted) {
    const t = tops.get(w.model);
    if (!t) continue;
    w.prints.forEach((p, i) => {
      footprintsSeen++;
      const top = t[i] && t[i].top;
      const fit = ((t[i] && t[i].fit) || []).filter((b) => b[5] - b[4] >= MIN_HEIGHT);
      boxes.push({ model: w.model, print: p, top, cover: t[i] && t[i].cover, solid: t[i] && t[i].solid, fit,
        fills: t[i] && t[i].fills, pieces: t[i] && t[i].pieces });
      if (top === undefined || top - p[4] < MIN_HEIGHT) { low++; return; }
      before++;
      if (!fit.length) { dropped++; return; }  // all gaps: bars, a railing, a grate
      for (const b of fit) out.push(`${w.model} ${b.map(f).join(" ")}`);
      rows += fit.length;
      tilesWith.add(w.model);
    });
  }
  out.push(`# rows ${rows} tiles ${tilesWith.size} of ${models.size} in ${tilesets.length} tilesets; footprints ${footprintsSeen}, ` +
    `${low} under ${MIN_HEIGHT} m, ${before} standing fitted to ${rows} boxes, ${dropped} all gaps dropped; models unread ` +
    `${misses}, binary walkmeshes skipped ${binary}`);
  return { text: out.join("\n") + "\n", boxes, rows, before, dropped, tiles: tilesWith.size, models: models.size, tilesets: tilesets.length,
    footprints: footprintsSeen, low, misses, binary, cutout };
}

module.exports = { derive, setModels, parseWok, footprints, alphaMean, CUTOUT_ALPHA };
