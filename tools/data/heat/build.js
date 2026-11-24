#!/usr/bin/env node
// Heat Metal's sizzle and smoke (#39; tools\data\heat\README.md) - the effect the red-hot object carries while it's hot:
//   node tools\data\heat\build.js [--from <saved draft>] [--new] [--check] [--tools <nwn5e-tools>] [--reader <mdlmesh.exe>]
//
// The owner, 2026-11-24, on 0.99.147: "the sizzling sound isn't very "sizzly". How can I customize that? And cadd a little
// bit of smoke coming out of the equipment affected by the heat metal?". One effect, its draft the master:
// tools\data\vfx\n5_heat_sizzle.vfx - a thin, slow wisp of grey smoke and its looping sound (the draft's `sound`). From it:
// - the same effect for each place the object can be, each its own model (a model a row sends to a node needs a name of its
//   own: src\data\effect_nodes.h) - n5_heat_sizzle at the chest (armour) and where a dropped one lies, n5_heat_sizzle_r on
//   the right hand (a weapon in the main hand), n5_heat_sizzle_l on the left (a shield or the off hand's): their drafts
//   (tools\data\vfx\, by the VFX Bench's own draft writer: nwn5e-tools' vfx_bench\public\core.js writeDraft - byte for byte
//   the game's WriteVfxDraft) and models (data\files\, by the game's own model writer, src\data\vfx_model.cpp
//   WriteVfxModel, through tools\data\floatdisk's mdlmesh --model) - the Detect Magic way;
// - its four visualeffects rows (data\rows\visualeffects.sizzle.txt, 1593-1596: rules::kHeatSizzleVfx...), each with the
//   draft's sound as its SoundDuration (a lasting effect's loop).
// Only these files, and only those whose bytes changed (text compared without CRs: git checks them out CRLF).
//
//   --from <draft>   the owner's saved edit (the VFX Bench's Save: build\vfxedit\saved\<name>.vfx - n5_heat_sizzle opens as
//                    n5_heat_sizzle_c) becomes the master: its emitters, lights, timing and sound, under the master's name
//                    and attach point; then everything is made from it.
//   --new            the master written from the recipe below (the first one; the owner's edits come in with --from).
//   --check          nothing written: exit 1, saying which, when a file isn't what the master makes.
//   --tools <folder> nwn5e-tools (default: NWN5E_TOOLS, else beside this repo)
//   --reader <exe>   mdlmesh (default: NWN5E_MDLMESH, else build\floatdisk\mdlmesh.exe, built if needed)

"use strict";
const fs = require("fs");
const path = require("path");
const { execFileSync } = require("child_process");

const REPO = path.resolve(__dirname, "..", "..", "..");
const DRAFTS = path.join(REPO, "tools", "data", "vfx");
const FILES = path.join(REPO, "data", "files");
const ROWS = path.join(REPO, "data", "rows", "visualeffects.sizzle.txt");

// --- what the rules name (src/rules/spells2024.h) ---------------------------------------------------------------------
const MASTER = "n5_heat_sizzle";
// [row, label, model, where]: where - "impact" (the chest's model column), "root" (the four feet / object columns: an item
// lying on the ground carries it on an invisible object there), "rhand" / "lhand" (the chest's column sent to the hand's
// node, upright: NWN5E_Node, NWN5E_NodeUpright 1 - smoke rises as the hand turns).
const PLACES = [
  [1593, "NWN5E_HEAT_SIZZLE", MASTER, "impact"],
  [1594, "NWN5E_HEAT_SIZZLE_R", MASTER + "_r", "rhand"],
  [1595, "NWN5E_HEAT_SIZZLE_L", MASTER + "_l", "lhand"],
  [1596, "NWN5E_HEAT_SIZZLE_GROUND", MASTER, "root"],
];
const MODELS = [[MASTER, "impact"], [MASTER + "_r", "rhand"], [MASTER + "_l", "lhand"]];  // a model and its draft's attach

// --- the recipe (--new) ------------------------------------------------------------------------------------------------
// "a little bit of smoke": a thin, slow wisp - 4 puffs a second, each 1.6 s, rising 0.25 m/s (lifting a little more: mass
// -0.02) and drifting (a small spread, the area's wind), growing 6 -> 30 cm and fading from a third to nothing, light grey
// going paler, from a 6 x 6 cm patch 5 cm over the point; the game's smoke sheet (fxpa_smoke01, 4 x 4 frames at 10 a
// second - the brazier's and nwn5e's light-death smoke), turning slowly. Left in the world as it rises (not carried with the
// object), so a swung weapon leaves a short trail. The sound: the game's short steam hiss (as_na_steamshrt1) - of the
// game's sounds the hissiest that also loops without a gap (tools\data\heat\README.md, "The sound").
const SOUND = "as_na_steamshrt1";
function recipe(core) {
  const smoke = core.emitter({
    name: "smoke", update: "Fountain", render: "Normal", blend: "Normal", texture: "fxpa_smoke01", grid: 4, frame_end: 24,
    fps: 10, position: [0, 0, 0.05], birthrate: 4, emit_seconds: 0, life: 1.6, velocity: 0.25, randvel: 0.1, spread: 0.3,
    mass: -0.02, particle_rot: 0.6, size_start: 0.06, size_end: 0.3, color_start: [0.6, 0.6, 0.6], color_end: [0.8, 0.8, 0.8],
    alpha_start: 0.33, alpha_end: 0, xsize: 6, ysize: 6, wind: true,
  });
  return core.effect({ name: MASTER, duration: true, sound: SOUND, seconds: 4, attach: "impact", lengths: [0, 2, 1],
    emitters: [smoke] });
}

// --- the files ---------------------------------------------------------------------------------------------------------
// The effect as each model: the master's look under the model's name and attach point.
function variants(core, master) {
  return MODELS.map(([name, attach]) => Object.assign(core.clone ? core.clone(master) : JSON.parse(JSON.stringify(master)),
    { name, attach, upright: undefined }));
}

// The rows file for the master's sound.
function rowsText(sound) {
  const head = [
    "# visualeffects.2da - Heat Metal's sizzle and smoke (the owner, 2026-11-24: \"the only change it needs is the addition",
    "# of a sizzling sound ...\", then \"the sizzling sound isn't very \"sizzly\". How can I customize that? And cadd a little",
    "# bit of smoke coming out of the equipment affected by the heat metal?\"): made by tools/data/heat/build.js from",
    "# tools/data/vfx/n5_heat_sizzle.vfx - change it there (or on the VFX Bench and --from) and rebuild, not here.",
    "# A lasting effect: a wisp of smoke and the draft's sound looping (SoundDuration) - at the chest (armour), on the right",
    "# hand (a weapon in the main hand), on the left (a shield or the off hand's), and where a dropped one lies (an invisible",
    "# object there: the four root columns). rules_spells2024.cpp puts the one where the red-hot object is.",
    "Label Type_FD OrientWithGround Imp_Impact_Node Imp_Root_S_Node Imp_Root_M_Node Imp_Root_L_Node Imp_Root_H_Node " +
      "SoundDuration NWN5E_Node NWN5E_NodeUpright",
  ];
  const rows = PLACES.map(([row, label, model, where]) => {
    const impact = where === "root" ? "****" : model;
    const root = where === "root" ? [model, model, model, model] : ["****", "****", "****", "****"];
    const node = where === "rhand" || where === "lhand" ? [where, "1"] : ["****", "****"];
    return [row, label, "D", "0", impact, ...root, sound, ...node].join(" ");
  });
  return head.concat(rows).join("\n") + "\n";
}

// A draft's model through the game's writer (mdlmesh --model), LF.
function modelOf(reader, draftFile, name) {
  return execFileSync(reader, ["--model", draftFile, name], { encoding: "utf8", windowsHide: true }).replace(/\r/g, "");
}

const lf = (file) => (fs.existsSync(file) ? fs.readFileSync(file, "utf8").replace(/\r/g, "") : null);

// Write `text` to `file` unless it holds it already (compared without CRs). -> "new" | "rebuilt" | "unchanged".
function writeText(file, text, check) {
  const old = lf(file);
  if (old === text) return "unchanged";
  if (!check) fs.writeFileSync(file, text);
  return old === null ? "new" : "rebuilt";
}

// What nwn5e-tools gives (the bench's core.js), and the option reader.
function tools(argv) {
  const W = require("../floatdisk/files.js");
  const option = (name, fallback) => W.option(argv, name, fallback);
  const dir = path.resolve(option("tools", process.env.NWN5E_TOOLS || path.join(REPO, "..", "nwn5e-tools")));
  global.window = global.window || {};
  const corePath = path.join(dir, "vfx_bench", "public", "core.js");
  if (!fs.existsSync(corePath)) throw new Error("nwn5e-tools' VFX Bench core (--tools) isn't there: " + corePath);
  return { core: require(corePath), option };
}

// The master: --new's recipe, --from's saved edit (its look under the master's name and attach), else the committed one.
function master(core, argv, option) {
  if (argv.includes("--new")) return recipe(core);
  const from = option("from", "");
  const file = from ? path.resolve(from) : path.join(DRAFTS, MASTER + ".vfx");
  const text = lf(file);
  if (text === null) throw new Error("no draft at " + file + (from ? "" : " - run with --new for the first one"));
  const fx = core.readDraft(text);
  if (!fx.duration || fx.beam) throw new Error(file + ": not a lasting (Stays) effect - the sizzle loops while it's hot");
  if (!fx.sound) throw new Error(file + ": no sound - pick one in the Effect card (Sound) and Save");
  return Object.assign(fx, { name: MASTER, attach: "impact", upright: undefined });
}

function main() {
  const argv = process.argv.slice(2);
  const check = argv.includes("--check");
  const { core, option } = tools(argv);
  const R = require("../floatdisk/reader.js");
  const reader = R.ensureReader({ repo: REPO, reader: option("reader", process.env.NWN5E_MDLMESH || "") });
  const fx = master(core, argv, option);
  const stale = [];
  const note = (file, said) => {
    if (said !== "unchanged") stale.push(path.relative(REPO, file));
    return said;
  };
  // The drafts first (the models are written from them): to a scratch name when only checking.
  for (const v of variants(core, fx)) {
    const draftFile = path.join(DRAFTS, v.name + ".vfx");
    const text = core.writeDraft(v);
    const draft = note(draftFile, writeText(draftFile, text, check));
    let from = draftFile;
    if (check) {
      from = path.join(require("os").tmpdir(), "n5_heat_" + process.pid + "_" + v.name + ".vfx");
      fs.writeFileSync(from, text);
    }
    const modelFile = path.join(FILES, v.name + ".mdl");
    const model = note(modelFile, writeText(modelFile, modelOf(reader, from, v.name), check));
    if (check) fs.unlinkSync(from);
    console.log(`${v.name}: draft ${draft}, model ${model} (${v.emitters.length} emitter${v.emitters.length === 1 ? "" : "s"})`);
  }
  console.log(`rows: ${note(ROWS, writeText(ROWS, rowsText(fx.sound), check))} (sound ${fx.sound})`);
  if (check && stale.length) {
    console.error("not what the master makes: " + stale.join(", "));
    process.exitCode = 1;
  }
}

module.exports = { MASTER, PLACES, MODELS, SOUND, recipe, variants, rowsText, modelOf, tools };
if (require.main === module) {
  try {
    main();
  } catch (e) {
    console.error(e.message);
    process.exitCode = 2;
  }
}
