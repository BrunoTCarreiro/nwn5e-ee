#pragma once

// The VFX editor's effect (core/vfx_editor.cpp, `!vfxedit`; owner, 2026-10-25:
// "a small vfx editor where I can make new or edit existing VFX ... Something
// that can be used in game would be ideal"): emitters with the parameters of
// NWN's ASCII model emitters. Written as an ASCII effect model (the format of
// tools/data/death_save_marker.py and bleed_vfx.py), saved as a draft (key =
// value text), read back from a draft or from an ASCII model of ours.

#include <map>
#include <string>
#include <vector>

namespace data {

// One node's keys in one of the effect's animations (0.42.3; owner, 2026-10-26: "Go for A" -
// the game's effects move and turn the dummies their emitters hang under): rows of
// t x y z (position) and t ax ay az angle (orientation, axis-angle as an ASCII model
// writes it), linear between keys.
struct VfxKeys {
  std::string anim;  // impact | duration | cessation
  std::vector<float> position;
  std::vector<float> orientation;
  // #145, a light's: its colour (t r g b) and radius (t m) - what the game's own effects key (a flicker, a fade).
  std::vector<float> color;
  std::vector<float> radius;
  // #39, a plane's (a mesh beat's fade): its alpha (t a), as 22 of the game's own effect models key a mesh's (controller
  // 128, alphakey).
  std::vector<float> alpha;
  // #39, a plane's (a mesh beat's breath, M4): its scale (t s), one value - the same in x, y and z - as the game's own
  // vdr_bigby_int keys its hand's (a plain mesh: controller 36, one column; the model's scalekey). Only a plane's is written
  // into the model.
  std::vector<float> scale;
  // KF (#39; the owner, 2026-11-18, TMO-4: "in the bench the blue flame in the middle doesn't stop" - "keep a game
  // effect's own keys" - "yeah"), an emitter's: its birthrate (t r), alphaStart (t a) and alphaEnd (t a) as the game's own
  // effect models key them (controllers 88, 84 and 80; the ASCII model's birthratekey, alphaStartkey, alphaEndkey) - of
  // the game's 1,090 keyed effect emitters 878 key nothing else but a move or a turn. Each list as read: a value the
  // animation sets (a single row at the geometry's value too - the game's controllers hold their value into the next
  // animation). Only an emitter's are written into the model.
  std::vector<float> birthrate;
  std::vector<float> alpha_start;
  std::vector<float> alpha_end;
  // #179 Phase 3 (the owner, 2026-11-22: "3 start it" - an emitter's colour and size keyable, as its place and turn), an
  // emitter's: its colour at birth and at the end (t r g b) and its size at birth and at the end (t s) - the game's
  // controllers 108, 96, 168 and 172, the ASCII model's colorStartkey, colorEndkey, sizeStartkey and sizeEndkey (nwmain.exe's
  // controller names, beside alphaStartkey's). The game draws every live particle with the emitter's current values each
  // frame, so a key changes them all at once (the VFX Bench's PARTICLES.md); its controllers hold their value into the next
  // animation, as alphaStart's. Read from a game effect's model as KF's lists are; only an emitter's are written into the model.
  std::vector<float> color_start;
  std::vector<float> color_end;
  std::vector<float> size_start;
  std::vector<float> size_end;
};

// #145: a light of the effect (a light node of its model): where it hangs, its colour, radius (metres) and
// brightness (the game's multiplier), whether it casts shadows, and its keys.
struct VfxLight {
  std::string name = "light";
  std::string parent;  // "" = the model's root
  float position[3] = {0.0f, 0.0f, 0.0f};
  float color[3] = {1.0f, 1.0f, 1.0f};
  float radius = 5.0f;
  float multiplier = 1.0f;
  bool shadow = false;
  // Its own flags, as a game effect's light has them (Task 0 saw each value); the defaults are a new light's.
  bool ambient_only = false;  // lights only the ambient (ambientonly)
  bool dynamic = true;        // a dynamic light (isdynamic / the binary's dynamic type)
  int priority = 3;           // lightpriority: which lights the engine keeps past its limit
  bool fading = true;         // fadingLight: fades in and out as it comes and goes
  std::vector<VfxKeys> keys;
};

// A node an emitter hangs under (a dummy in the model; in the game's models also a mesh
// or a light, kept as a dummy): where it sits under its parent, and its keys.
struct VfxNode {
  std::string name = "node";
  std::string parent;  // "" = the model's root
  float position[3] = {0.0f, 0.0f, 0.0f};
  float orientation[4] = {0.0f, 0.0f, 0.0f, 0.0f};
  std::vector<VfxKeys> keys;
  // 0.42.5: a node under an emitter is where its point-to-point particles go - written as a
  // reference node (the game's p2p target: the emitter's first reference child) of this
  // model ("" = fx_ref, what all the game's compiled effects use).
  std::string ref_model;
};

struct VfxEmitter {
  std::string name = "emitter";
  std::string parent;  // the node it hangs under ("" = the model's root); position / orientation are under it
  std::string update = "Fountain";  // Fountain | Single | Explosion
  std::string render = "Normal";    // Normal | Motion_Blur | Aligned_to_World_z | Billboard_to_World_Z | ...
  std::string blend = "Normal";     // Normal | Lighten | Punch-Through
  std::string texture = "fxpa_sphere";
  // 0.42.6: a chunk model - each particle is that model (ChunkyParticle: the game makes one per
  // particle and plays its "impact"), and the emitter draws no sprites ("" = sprites).
  std::string chunk;
  float position[3] = {0.0f, 0.0f, 0.0f};  // metres from the node (a model's emitter without one: on it)
  // Its turn, axis x y z and angle (radians) as a model writes it: particles leave along the
  // emitter's z, its area lies in its x / y (0 0 0 0: not turned - straight up). 0.42.2.
  float orientation[4] = {0.0f, 0.0f, 0.0f, 0.0f};
  float birthrate = 10.0f;                 // particles a second
  float emit_seconds = 0.0f;               // on this long, then off (0: all the time)
  float start_seconds = 0.0f;              // off until this far into the effect, then on (the owner's phases, 2026-11-14)
  float life = 1.0f;                       // seconds
  float velocity = 1.0f;
  float randvel = 0.5f;
  float spread = 0.8f;  // radians
  float mass = 0.0f;    // gravity
  float size_start = 0.1f;
  float size_end = 0.1f;
  float color_start[3] = {1.0f, 1.0f, 1.0f};
  float color_end[3] = {1.0f, 1.0f, 1.0f};
  float alpha_start = 1.0f;
  float alpha_end = 0.0f;
  float xsize = 0.0f;  // spawn area, centimetres
  float ysize = 0.0f;
  // #175 (the owner, 2026-11-21: "go with A plus C, mixed sizes"): the area's shape - 0 a rectangle (xsize x ysize), 1 a
  // circle (xsize across) - and a circle's edge (0 coarse, 1 fine). An area one emitter can't take (kVfxAreaTileMax) or
  // a circle is written as tiles (VfxAreaTiles); the draft has them only when set.
  int area_shape = 0;
  int area_edge = 0;
  int grid = 1;       // a texture sheet of grid frames across (and down, unless grid_down says otherwise)
  int frame_end = 0;  // frames frame_start..frame_end
  // The owner, 2026-11-17 (vfx 145: "selecting one of the quadrants from the texture file, but I can't seem to alter
  // these configurations"): the frame it starts at (the model's frameStart, controller 136 - vim_protevil's OmenEmitter01
  // shows frame 3 of its 2 x 2 sheet), and the sheet's frames down (the model's ygrid; 0: the same as grid - a square
  // sheet needs neither, and a draft without them writes the bytes it did before).
  int frame_start = 0;
  int grid_down = 0;
  float blur_length = 0.0f;
  // 0.42.2, as the game draws them (PartEmitter::RenderEmitter): the sheet's frames a second
  // (0: the frame stays - what nwn5e wrote before) and the particles' spin, radians a second.
  float fps = 0.0f;
  float particle_rot = 0.0f;
  float bounce_co = 0.0f;
  bool inherit = false;  // particles move (and turn) with the emitter
  bool splat = false;    // flatten where they land
  bool bounce = false;
  bool random = false;  // a random frame each
  // 0.42.3: particles follow the creature's move (inherit_local) or the emitter's (inherit_part).
  bool inherit_local = false;
  bool inherit_part = false;
  // 0.42.4: drawn from both sides (twosidedtex - the game turns back-face culling off for it),
  // and deadspace (radians): a particle whose sheet would leave within this of edge-on to the
  // camera is turned toward it at birth (Particle::randomDirection; only with a spread).
  bool twosidedtex = false;
  float deadspace = 0.0f;
  // The owner, 2026-11-17 (row 145's WIND_Dummy: "something that generates a shockwave on elements in the environment?" -
  // "go with all three"): its blast - an Explosion emitter that detonates with a radius adds a wind there
  // (ExplosionEmitter::Update -> WindManager::AddPointSourceWind) pushing what is within blast_radius metres away from it
  // (grass, trees, particles that take wind) for blast_length seconds. The model's blastRadius / blastLength (the emitter
  // header's +0x04 / +0x08; vim_protevil's WIND_Dummy: 8 m, 1.3 s); 0: none - a draft without them writes the bytes it did
  // before.
  float blast_radius = 0.0f;
  float blast_length = 0.0f;
  // #187 (the owner, 2026-11-24: "sure, give me wind. is it possible to have a kind of upwards draft for example?"): an
  // Explosion that goes off again every blast_every seconds while it's on - its particles and its blast each time, so a
  // gust keeps blowing while the effect plays (WriteVfxModel keys a detonate event at each: VfxBlastTimes). 0: once, as
  // before - a draft without it writes the bytes it did before; else kVfxBlastEveryMin to 1000 (BlastEvery's rule).
  float blast_every = 0.0f;
  // #187: its particles are blown by the wind - the model's affectedByWind (0 before: every model nwn5e wrote keeps its
  // bytes). The game moves such a particle by the area's wind (SetAreaWind's) and by every blast's gust near it, each frame
  // (PartEmitter's move: position += Scene::GetWindVector - nwn5e-tools PARTICLES.md, "Wind"). The model readers don't
  // take it (the game's own effects keep theirs only in the game).
  bool wind = false;
  // 0.42.5: point to point - its particles go to its target, the first node under it
  // ("" = off). "bezier": along a curve from the emitter to the target, p2p_bezier2 metres
  // out along the emitter's z and p2p_bezier3 back along the target's; how much of the way
  // the curve holds them is (age / life)^3 to the power combinetime (0: on it all the way).
  // "gravity": pulled toward it at grav m/s^2, drag of their speed kept a second, gone
  // within threshold metres. Without a target the game would crash: written as off.
  std::string p2p;
  float p2p_bezier2 = 0.0f;
  float p2p_bezier3 = 0.0f;
  float combinetime = 0.0f;
  float grav = 0.0f;
  float drag = 0.0f;
  float threshold = 0.0f;
  // 0.42.7: a Lightning emitter's bolt to its target (the first node under it, as for point to
  // point - without one it draws nothing): a new bolt every lightning_delay seconds, its points
  // (birthrate of them) jagged up to lightning_radius metres across and lightning_scale of a
  // step along (LightningEmitter::Update, PartEmitter::RecursiveFractal).
  float lightning_delay = 0.0f;
  float lightning_radius = 0.0f;
  float lightning_scale = 0.0f;
  std::vector<VfxKeys> keys;  // its own move / turn in the animations
};

// #161 (the owner's Q1 A): a flat textured mesh of the effect - Entangle's vines, a plain trimesh node (flags 0x21) - kept
// whole so an edited effect keeps it, and drawn by the VFX Bench; never edited. Its vertices (x y z each, under its node),
// UVs (u v each, the same index as its vertex) and faces (three vertex indices each).
struct VfxPlane {
  std::string name = "plane";
  std::string parent;  // "" = the model's root
  float position[3] = {0.0f, 0.0f, 0.0f};
  float orientation[4] = {0.0f, 0.0f, 0.0f, 0.0f};  // axis x y z, angle (radians), as a model writes it
  std::string bitmap;
  std::vector<float> verts;
  std::vector<float> tverts;
  std::vector<int> faces;
  // Its material (the owner, 2026-11-16: "fear skulls ... are untextured" - the game draws a mesh without a bitmap in
  // these): diffuse and ambient (the defaults what the game's model compiler gives a mesh without them - Torlack's
  // binary MDL notes), its own glow (selfillumcolor), alpha, and whether it's drawn at all (render 0: not).
  float diffuse[3] = {0.8f, 0.8f, 0.8f};
  float ambient[3] = {0.2f, 0.2f, 0.2f};
  float selfillum[3] = {0.0f, 0.0f, 0.0f};
  float alpha = 1.0f;
  bool render = true;
  // The owner, 2026-11-18 (n5_zot's see-through meshes cut away with jagged edges, a rune emitter hidden behind them -
  // "go"): its transparencyhint, the game's word for a see-through mesh. 0 (the default): the game draws it solid - its
  // mesh shader drops a pixel where texture x material alpha <= 0.2 and writes depth; above 0 it is see-through (inferred
  // from our placeables: with 1 they blend in game - the engine's blend path isn't traced; vdr_globe01's globe has 1,
  // vdr_magearmor2's shields 2), and a node's mesh children
  // are drawn in its order (MdlNode::ReorderChildren: the higher later). The compiled mesh header's +0x70 (Torlack's
  // TransparencyHint; the game's parser puts it beside shadow, beaming and render, as the compiled header has them). An
  // integer kept as read, 0 to kVfxTransparencyHintMax (the game's own models' range), by every reader and writer.
  int transparency_hint = 0;
  // Its node's flags as the compiled model has them (0x21 a plain mesh; 0x61 skin, 0xA1 animated, 0x121 dangly - read
  // with any_mesh); 0 from a draft or an ASCII model. Never written: the dev layer logs it.
  uint32_t flags = 0;
  // #39, a mesh beat (the VFX Bench's Composer: a spell mesh placed in an effect), the bench's own: the spell mesh it came
  // from ("" = none: the effect's own plane), the scale it was placed at (its verts are already scaled), its Starts
  // after and On for (seconds, as the bench's lights keep them), and its tint (M4: r g b - its material is already
  // multiplied by it; 1 1 1 none) - in the draft only, never in the model.
  std::string mesh;
  float scale = 1.0f;
  float start_seconds = 0.0f;
  float emit_seconds = 0.0f;
  float tint[3] = {1.0f, 1.0f, 1.0f};
  // Its keys in the animations: its alpha (a fade) and (M4) its move, turn and scale, written into the model on its node
  // there (alphakey, positionkey, orientationkey, scalekey).
  std::vector<VfxKeys> keys;
};

// The most deadspace a draft or a written model gets: above about 0.39 the game's turning loop
// (randomDirection) never ends for some particles - the game would hang (simulated, 0.42.4; the
// game's own effects use 0.0037, 0.1745 and 0.2094).
constexpr float kVfxDeadspaceMax = 0.39f;

// A plane's transparencyhint as every reader and writer keeps it: the game's own models use 0 to 5 (its 25,598 compiled
// ones: 0 197,165 meshes, 1 18,996, 2 612, 3 5, 4 3, 5 7; its ASCII ones 0 to 2). Below 0: 0; above the most: the most.
constexpr int kVfxTransparencyHintMax = 5;

// A burst's (Explosion's) rate is on this long round its own detonate event when an effect has a burst that starts late
// (the owner's phases, 2026-11-14): longer than a frame, so the event finds it on; short, so another burst's event
// doesn't set it off again.
constexpr float kVfxBurstWindow = 0.05f;

// #187: the shortest time between an Explosion's detonations (blast_every) - each one's rate window (kVfxBurstWindow and
// its 0.01 s steps) stays clear of the next.
constexpr float kVfxBlastEveryMin = 0.1f;

// nwn5e's mark on a model it wrote itself (KF fix round 1): the start of a comment line before its newmodel - the model
// writer's "# nwn5e VFX editor (!vfxedit): <name>" (WriteVfxModel), the generators' "# nwn5e (tools/data/<script>.py):
// ...", the Short Rest's "# nwn5e: ...". The ASCII reader reads such a model with none of a game effect's own keys (KF).
constexpr char kVfxModelMark[] = "# nwn5e";

// The longest transtime a reader keeps (KF): the game's own effects use 0, 0.15 and 0.25; one not a number, below 0 or
// past this is not known (-1), as an animation's length past 60 s isn't read.
constexpr float kVfxTranstimeMax = 60.0f;

struct VfxEffect {
  std::string name = "n5_new";
  bool duration = true;         // D: stays while applied; F: plays once
  // B (#186, the owner, 2026-11-24: "build the beam type as you suggested"): a beam - visualeffects Type_FD B, its model
  // a progfx Type 7 row's Param1. It lasts while applied as a D does (duration stays true), and its target nodes (a node
  // under an emitter) are written reattachable 1: the game moves only a reattachable reference onto the target
  // (Gob::ReattachReference; docs/TOOLS-PLAN.md, "Beam effects"). Every other effect keeps reattachable 0, its bytes.
  bool beam = false;
  // #186 (and the owner, 2026-11-24, on Heat Metal: "the addition of a sizzling sound ... Can these effects be changed in
  // the vfx bench?"): the effect's sound - its row's, not its model's: a lasting effect's or a beam's loops while it lasts
  // (SoundDuration), a one-shot's plays as it starts (SoundImpact); "" none. A resref, picked on the bench.
  std::string sound;
  float seconds = 8.0f;         // the preview's length (D), the emission of an always-on emitter (F)
  std::string attach = "root";  // root | head | impact
  // The animations' lengths: impact (0: as long as its emitters need), duration (loops while
  // applied), cessation (as it's removed). 0.42.3.
  float lengths[3] = {0.0f, 2.0f, 1.0f};
  // KF (#39, TT's review: a re-saved game effect wrote transtime 0 where the game's own is 0.25): each animation's
  // transtime (impact, duration, cessation) as the model read has it - how long the game blends into it from the pose
  // before (the compiled animation header's f32 at +0x74, an ASCII model's "transtime" line); -1: not known (a draft of
  // nwn5e's, written by the model writer's own rule). kVfxTranstimeMax at most, as every reader keeps it.
  float transtime[3] = {-1.0f, -1.0f, -1.0f};
  // 0.44.0: the camera shake (visualeffects.2da ShakeType / ShakeDelay / ShakeDuration - the
  // effect's row, not its model): 0 none; 1 a bump (up 25 cm and back in 0.1 s, after the
  // delay); 2 a shake (bobbing 10 cm, 7 times a second, after the delay for the duration).
  int shake_type = 0;
  float shake_delay = 0.0f;
  float shake_duration = 0.0f;
  std::vector<VfxNode> nodes;  // parents before children
  std::vector<VfxEmitter> emitters;
  std::vector<VfxLight> lights;  // #145
  std::vector<VfxPlane> planes;  // #161
};

// The keys of `anim` in a list (created when `create`; nullptr when absent).
VfxKeys* FindKeys(std::vector<VfxKeys>* list, const std::string& anim, bool create);

// The ASCII effect model, named `model` (its file's resref).
std::string WriteVfxModel(const VfxEffect& effect, const std::string& model);

// #187: when an Explosion that goes off again (blast_every > 0; not one with its own birthrate keys) detonates, in
// seconds into each animation, given the model's impact and duration lengths (WriteVfxModel's). In the impact: from its
// first (0, or 0.01 s after its start - a late burst's) every blast_every seconds while it's on there - to its start + On
// for, else a one-shot's max(start, seconds), a lasting effect's impact's end; the first always. In the loop (a lasting
// effect's duration, only for one on while the effect plays): round(duration / blast_every) evenly spaced (at least one,
// none closer than kVfxBlastEveryMin), the first min(0.26 s, half a step) in - past the game's 0.25 s blend into the loop,
// where a rate keyed from 0 isn't whole yet. Empty for any other emitter. The VFX Bench's stage plays the same times
// (core.js blastTimes).
struct VfxBlastTimes {
  std::vector<float> impact;
  std::vector<float> loop;
};
VfxBlastTimes BlastTimes(const VfxEffect& effect, const VfxEmitter& e, float impact, float duration);

// #175 (the owner, 2026-11-21: "go with A plus C, mixed sizes"): one emitter's area reaches kVfxAreaTileMax cm across
// at most - the game's birth point is rand() % (half the area x 100) with rand() 0..32767 (nwn5e-tools sim.js
// areaOffset, Particle::randomPosition). kVfxAreaMax: the bench's largest area (12 m).
constexpr float kVfxAreaTileMax = 650.0f;
constexpr float kVfxAreaMax = 1200.0f;

// A piece of an emitter's area: its middle and size (centimetres, in the emitter's own x / y).
struct VfxAreaTile {
  float x = 0.0f;
  float y = 0.0f;
  float width = 0.0f;
  float depth = 0.0f;
};

// The pieces an emitter's area is written as (WriteVfxModel). One - its own area, unchanged - for a rectangle one
// emitter takes, or an emitter that isn't a Fountain or an Explosion (a Single's one particle, a Lightning's bolt).
// Else, the area held to kVfxAreaMax: a rectangle as a grid of equal tiles; a circle (xsize across) as the square in
// it (one tile, or 2 x 2) and on each of its four sides strips out to the rim - one (coarse) or two (fine), each as
// wide as the circle at its middle, cut where one emitter can't take it. No two overlap.
std::vector<VfxAreaTile> VfxAreaTiles(const VfxEmitter& e);

// The draft text, and back (false and why when it doesn't parse).
std::string WriteVfxDraft(const VfxEffect& effect);
bool ReadVfxDraft(const std::string& text, VfxEffect* effect, std::string* error);

// An ASCII effect model's emitters: its geometry's emitter nodes, plus what
// its animations key (an impact birthrate that switches off gives
// emit_seconds; a size keyed from 0 gives the size it reaches). KF: and the
// game effect's own keys - its emitters' birthrate / alphaStart / alphaEnd
// lists, its planes' move, turn, alpha and scale - and its animations'
// transtimes, as the compiled reader keeps them; none of them from a model
// nwn5e wrote itself (kVfxModelMark: read as before KF - fix round 1).
bool ReadVfxAsciiModel(const std::string& text, VfxEffect* effect, std::string* error);

// A compiled (binary) model's emitters - the game's own effects, read where
// the player's game has them, nothing of them kept in nwn5e: each emitter node
// (node header 0x60 bytes, then the emitter header: deadspace +0x00, blast radius
// +0x04, blast length +0x08, x grid +0x0C, y grid +0x10, update +0x18, render
// +0x38, blend +0x58, texture +0x78, flags +0xD4) and its
// controllers (keys at node +0x44, values at +0x50, offsets from byte 12); an
// animation's copy of the node with a birthrate keyed to 0 gives emit_seconds.
// Its meshes are planes: plain ones (flags 0x21) - re-saving an effect would turn an
// animated, skin or dangly mesh into a static one - or, `any_mesh` (a chunk model,
// only drawn by the VFX Bench; the owner, 2026-11-16: "in VFX_DUR_PDK_FEAR don't even
// show the mesh"), those too, as their own vertices (the rest / bind pose); never a
// walkmesh (0x200). KF: each animation's transtime (its header's +0x74), an
// emitter's own birthrate / alphaStart / alphaEnd keys (88 / 84 / 80) and a
// plane's move, turn, alpha and scale keys (8 / 20 / 128 / 36); the animations
// the model header's own list of them (+0x78, count +0x7C - fix round 1).
bool ReadVfxBinaryModel(const std::string& bytes, VfxEffect* effect, std::string* error, bool any_mesh = false);

// A name usable as a resref and file name: letters, digits, '_', lower case,
// at most `max` characters ("" when nothing is left).
std::string VfxResRef(const std::string& text, size_t max = 16);

// --- Tile torches (light_sources.cpp; owner, 2026-10-25: "there are smaller
// torches that should also be interactive"). A tile's source lights - its wall
// torches - are dummy nodes <model>sl1 / <model>sl2 straight under the tile
// model's root, their flame spawned there by the client while the light is on.

// A node's position (its position controller's first key) in a compiled model,
// found by name (case-blind); false if there's no such node with one.
bool ReadModelNodePosition(const std::string& bytes, const std::string& node_name, float position[3]);

// From a tileset's .set text: the model of [TILE<id>] ("" if none), and the
// height of one level ([GENERAL] Transition, metres; 0 if none).
std::string TilesetTileModel(const std::string& set_text, int id);
float TilesetTransition(const std::string& set_text);

// A point of a tile's model in the area: turned by the tile's orientation (x
// 90 degrees counter-clockwise), moved to its tile's centre ((x + 0.5) and
// (y + 0.5) x 10 m) and up by its height (levels x transition).
void TilePointInArea(const float local[3], int tile_x, int tile_y, int orientation, int height, float transition,
                     float out[3]);

// A tile's fill lights (its two main lights: real lights in the tile model,
// often over a door or an arch) follow the lights round it (owner, 2026-10-25:
// "I've extinguished all the lights in this one corridor, but there's still a
// shadow being cast by my character" - "let's try B"): off when every light on
// the tile and the 8 round it is out and there is one at all - a tile with no
// light near keeps the module's. One byte per tile, row by row (y x width + x).
// With `strict` (indoors / underground; owner: "I see there are more of these
// invisible lights that cast shadows in the corridors" - "Let's try A"): off
// unless a lit light is on the tile or the 8 round it - no light near, no fill.
struct TileLight {
  int x = 0, y = 0;  // the tile it stands on
  bool lit = false;
};
std::vector<uint8_t> TileFillLightsOff(int width, int height, const std::vector<TileLight>& lights,
                                       bool strict = false);

// A compiled model's emitter changed in place (owner, 2026-10-25: "a torch held
// sideways will spew flames sideways as well, is that something that can be
// fixed?"): every node of that name (its animations' copies too) gets the
// controllers listed set to the value (each key; a controller it lacks is left
// out), and the emitter's flags lose `clear_flags`. The number of nodes changed.
// Controller types: 148 mass, 192 velocity; flag 0x40 = inherit (particles
// carried in the emitter's frame).
int PatchEmitter(std::string* bytes, const std::string& emitter_name, const std::vector<std::pair<uint32_t, float>>& values,
                 uint32_t clear_flags);

// --- One burst (LD; the owner, 2026-11-20: "For the lectern A"). A broken placeable's debris is its model's own "die"
// animation: its detonate events set off its Explosion emitters (chunks, a smoke puff). The client then loops "dead"
// until the server deletes the object, 2 s later - and 16 of the game's placeable models have a detonate in that "dead"
// too, so every loop throws the debris again: a fountain. tools/data/oneburst.js builds copies of them, the game's own
// model with that event taken out (tools/data/README.md, "One burst").

// An event of a model's animation: its time (seconds) and its name ("detonate": the Explosion emitters burst).
struct ModelEvent {
  float time = 0.0f;
  std::string name;
};

// A model's animation as the model has it - a compiled one's from its header (its name at +0x08, its length +0x70, its
// events' array +0xB8 with their count +0xBC: 36 bytes an event, its time then a 32-byte name), an ASCII one's from its
// newanim block (its length and event lines, not a node's).
struct ModelAnimation {
  std::string name;
  float length = 0.0f;
  std::vector<ModelEvent> events;
  size_t header = 0;    // compiled: its header's offset in the file (0: an ASCII model's)
  size_t event_at = 0;  // compiled: its events' offset in the file (0: none - the game's models keep offset 0 then)
};

// A model's animations in its own order: a compiled one's as the model header lists them (+0x78, count +0x7C - as
// ReadVfxBinaryModel takes them), an ASCII one's newanim blocks. False and why when it's neither, or a list or an array
// runs past the file.
bool ReadModelAnimations(const std::string& bytes, std::vector<ModelAnimation>* anims, std::string* error);

// Every `anim` animation's events named `event` (both case-blind) taken out of a model, in place, every other byte as it
// was. Compiled: the events kept move up in the array in their order, the entries freed are zeroed, and the count and
// the allocated count (+0xBC, +0xC0) become the kept ones' - none kept, the array's offset (+0xB8) 0 too, as the game's
// own models keep an animation with no events. ASCII: those event lines leave the animation's newanim block (a node's
// lines stay). The number taken out: 0 when there's none (or `bytes` isn't a model ReadModelAnimations reads), nothing
// changed.
int DropAnimationEvents(std::string* bytes, const std::string& anim, const std::string& event);

// --- A spell's masked copy (#184; the owner, 2026-11-23: "wire it, lets test it out"). tools/data/spell_mask.js builds,
// from the player's game at build time, copies of the area spells' effect models whose emitters draw through nwn5e's
// masked materials (n5x_*.mtr: the game's texture by name and the masked particle shader) under names of nwn5e's own
// (n5k_*), through mdlmesh --emitters and --mask.

// An emitter header of a compiled model - the geometry's and each animation's copy of the node carry one: the node's
// name (+0x10 of the reader's node), its update (the header, at the node + 0x60, +0x18), its texture (+0x78, 64 bytes:
// "" or "NULL" for none - a chunk emitter throws a model instead) and where that field is in the file.
struct EmitterTexture {
  std::string node;
  std::string update;   // Fountain, Single, Explosion or Lightning
  std::string texture;
  size_t at = 0;
};
// Every emitter header of a compiled model, in file order (the renders and names printable, the update one of the
// four, the byte before it 0). Empty for anything else.
std::vector<EmitterTexture> ReadEmitterTextures(const std::string& bytes);

// The masked copy of a compiled effect model, in place: every emitter header whose texture is a key of `materials`
// (the keys lower case; the textures compared case-blind) names its value instead, the field's rest zeroed; and the
// model's own name - the model header's (+0x08), the root node's, and each animation's root (its header's +0x78) and
// its root node's - becomes `name`, which must be exactly as long (the fields keep their places; the game names an
// effect's nodes and roots as its file, and caches a model by that name). -> the emitter headers changed; -1 with
// `why`, nothing changed, when it isn't a compiled model, `name` isn't as long as the model's own, a material's name is
// longer than 31, a name field isn't the model's name, or the name is anywhere else in the file too.
int MaskedModelCopy(std::string* bytes, const std::string& name, const std::map<std::string, std::string>& materials,
                    std::string* why);

}  // namespace data
