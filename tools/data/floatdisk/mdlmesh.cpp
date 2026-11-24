// mdlmesh - the Floating Disk generator's mesh reader (#39; tools\data\floatdisk\build.js). A model's meshes as the VFX
// Bench's draft text, through this repo's own model reader (src\data\vfx_model.cpp): a compiled model through
// ReadVfxBinaryModel with any_mesh (plain, skin, animated and dangly meshes - never a walkmesh), an ASCII one through
// ReadVfxAsciiModel (its trimeshes; build.js hands it ASCII models with every mesh as a trimesh, its UVs one per vertex).
// After the draft: "# source binary|ascii", then a line per mesh: "# mesh <name> flags 0x<node flags> verts <n> faces <n>
// bitmap <name>". Built by build_mdlmesh.bat beside it into build\floatdisk\mdlmesh.exe (build.js runs that when the exe
// is missing or older than its sources).
//
//   mdlmesh <file.mdl>                    the model's meshes as a draft
//   mdlmesh --model <draft.vfx> <name>    a draft as the game's dev layer reads it, written as its ASCII model
//   mdlmesh --anims <file.mdl>...         (LD: tools\data\oneburst.js) each model's animations and emitters: "# model
//                                         <file> compiled|ascii", then a line per animation "anim <name> length <s>
//                                         header <offset> events <offset> <count>" (ReadModelAnimations: offsets in
//                                         the file, 0 for an ASCII model's), a line per event "event <its animation's
//                                         index> <time> <name>", a line per emitter "emitter <name> <update>"; one it
//                                         can't read "# model <file> unreadable <why>"
//   mdlmesh --drop-events <anim> <event> <in.mdl> <out.mdl>
//                                         (LD) the model with that animation's events of that name taken out
//                                         (DropAnimationEvents: every other byte as it was), written to out.mdl:
//                                         "dropped <n>"
//   mdlmesh --bounds <file.mdl>...        (#166 part 2: tools\data\placeable_bounds.js) each model's visible geometry's
//                                         bounds in model space - every mesh drawn (render on), its vertices moved
//                                         through its node and each parent's position and turn up to the root:
//                                         "bounds <file> <x0> <x1> <y0> <y1> <z0> <z1> <meshes>"; "# model <file>
//                                         nomesh" when nothing is drawn; "# model <file> unreadable <why>"
//   mdlmesh --bitmaps <list.txt>          (#166, the fit fix: tools\data\tile_bounds.js) the textures a --columns list's
//                                         models draw with: "bitmap <file> <texture>" per drawn mesh's texture, each
//                                         once a model, lower case; "# model <file> unreadable <why>"
//   mdlmesh --columns <list.txt>          (#166 step 3: tools\data\tile_bounds.js) how tall a tile model's drawn geometry
//                                         stands over each footprint (data/tile_columns.h: what stands on it or rises
//                                         from it, not what floats over it): the list's lines "<file.mdl> <floor z>
//                                         <x0> <x1> <y0> <y1> <faces> <x y x y x y> per face [<floor z> <x0> ...]" (a
//                                         footprint's rectangle and its own walkmesh faces), and any line "cutout
//                                         <texture>..." (the textures whose alpha cuts the mesh out: its triangles
//                                         see-through, as a transparencyhint above 0 makes them) - for each footprint "column
//                                         <file> <its index> <top> <cover along x> <cover along y>" (data/tile_columns.h's
//                                         SideCoverage: how much of its sides it fills), then its finer fit
//                                         (data/tile_columns.h FitFootprint, owner 2026-11-24 "See through: B"): a line
//                                         "fit <file> <its index> <x0> <x1> <y0> <y1> <z0> <z1>" per box, none for one
//                                         that's all gaps, "fills <file> <its index> <10 counts>" - its cells' fills in
//                                         tenths - and "pieces <file> <its index> <sunk> <solid> <their boxes>"
//                                         (FitCount; both the count's); "# model <file> unreadable <why>". Optional,
//                                         for the count: the fill a cell is kept at, the plan cell, the band, and the
//                                         tight fallback's fill, depth and widest (defaults kFitFill, kFitPlanCell,
//                                         kFitBand, kSolidFill, kSolidDepth, kSolidMost)
//   mdlmesh --emitters <file.mdl>...      (#184: tools\data\spell_mask.js) each compiled model's emitter headers, the
//                                         animations' copies too (ReadEmitterTextures): "# model <file> compiled", then
//                                         "texture <node> <update> <texture>" ("-" for none); "# model <file> ascii"
//                                         for an ASCII one (none read); "# model <file> unreadable <why>"
//   mdlmesh --mask <in.mdl> <out.mdl> <name> [<texture>=<material>]...
//                                         (#184) the masked copy (MaskedModelCopy: those emitters' textures named as
//                                         the materials, the model renamed, every other byte as it was), written to
//                                         out.mdl: "masked <emitter headers changed>"; refused: the reason, exit 1
// A mode with the wrong number of arguments, or an option it doesn't know: the usage line, exit 2.
#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "data/tile_columns.h"
#include "data/vfx_model.h"

namespace {

bool ReadFile(const char* name, std::string* bytes) {
  std::ifstream f(name, std::ios::binary);
  if (!f) return false;
  std::stringstream ss;
  ss << f.rdbuf();
  *bytes = ss.str();
  return true;
}

// A model's emitters as the model readers read them (compiled, else ASCII); false when neither reads it.
bool Emitters(const std::string& bytes, data::VfxEffect* effect, std::string* error) {
  if (data::ReadVfxBinaryModel(bytes, effect, error, false)) return true;
  std::string ascii_error;
  *effect = data::VfxEffect();
  if (data::ReadVfxAsciiModel(bytes, effect, &ascii_error)) return true;
  *error += " / " + ascii_error;
  return false;
}

// A node's place under its parent: its position and turn (axis x y z, angle in radians).
struct Placed {
  std::string parent;
  float position[3];
  float orientation[4];
};

// `p` turned by an axis-angle turn (Rodrigues), then moved by `position`.
void Through(const Placed& node, float p[3]) {
  float ax = node.orientation[0], ay = node.orientation[1], az = node.orientation[2];
  const float angle = node.orientation[3];
  const float length = std::sqrt(ax * ax + ay * ay + az * az);
  if (length > 1e-6f && std::fabs(angle) > 1e-6f) {
    ax /= length;
    ay /= length;
    az /= length;
    const float c = std::cos(angle), s = std::sin(angle);
    const float dot = ax * p[0] + ay * p[1] + az * p[2];
    const float cx = ay * p[2] - az * p[1], cy = az * p[0] - ax * p[2], cz = ax * p[1] - ay * p[0];
    const float x = p[0] * c + cx * s + ax * dot * (1 - c);
    const float y = p[1] * c + cy * s + ay * dot * (1 - c);
    const float z = p[2] * c + cz * s + az * dot * (1 - c);
    p[0] = x;
    p[1] = y;
    p[2] = z;
  }
  p[0] += node.position[0];
  p[1] += node.position[1];
  p[2] += node.position[2];
}

std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

// #166 part 2: the bounds of a model's drawn meshes in model space; false when none is drawn.
bool VisibleBounds(const data::VfxEffect& effect, float lo[3], float hi[3], int* meshes) {
  std::map<std::string, Placed> placed;
  for (const data::VfxNode& n : effect.nodes) {
    placed[Lower(n.name)] = Placed{Lower(n.parent), {n.position[0], n.position[1], n.position[2]},
                                   {n.orientation[0], n.orientation[1], n.orientation[2], n.orientation[3]}};
  }
  for (const data::VfxPlane& m : effect.planes) {
    placed[Lower(m.name)] = Placed{Lower(m.parent), {m.position[0], m.position[1], m.position[2]},
                                   {m.orientation[0], m.orientation[1], m.orientation[2], m.orientation[3]}};
  }
  *meshes = 0;
  bool any = false;
  for (const data::VfxPlane& m : effect.planes) {
    if (!m.render || m.verts.size() < 3) continue;
    ++*meshes;
    for (size_t i = 0; i + 2 < m.verts.size(); i += 3) {
      float p[3] = {m.verts[i], m.verts[i + 1], m.verts[i + 2]};
      std::string at = Lower(m.name);
      for (int depth = 0; depth < 64 && !at.empty(); ++depth) {  // up the parents to the root
        const auto it = placed.find(at);
        if (it == placed.end()) break;
        Through(it->second, p);
        at = it->second.parent;
      }
      for (int k = 0; k < 3; ++k) {
        if (!any || p[k] < lo[k]) lo[k] = p[k];
        if (!any || p[k] > hi[k]) hi[k] = p[k];
      }
      any = true;
    }
  }
  return any;
}

// #166 step 3: a model's drawn triangles in model space (as VisibleBounds walks them), each see-through when its mesh's
// transparencyhint is above 0 or its texture is one of `cutout` (lower case) - the fit fix, 2026-11-24.
std::vector<data::ColumnTri> DrawnTriangles(const data::VfxEffect& effect, const std::set<std::string>& cutout = {}) {
  std::map<std::string, Placed> placed;
  for (const data::VfxNode& n : effect.nodes) {
    placed[Lower(n.name)] = Placed{Lower(n.parent), {n.position[0], n.position[1], n.position[2]},
                                   {n.orientation[0], n.orientation[1], n.orientation[2], n.orientation[3]}};
  }
  for (const data::VfxPlane& m : effect.planes) {
    placed[Lower(m.name)] = Placed{Lower(m.parent), {m.position[0], m.position[1], m.position[2]},
                                   {m.orientation[0], m.orientation[1], m.orientation[2], m.orientation[3]}};
  }
  std::vector<data::ColumnTri> out;
  for (const data::VfxPlane& m : effect.planes) {
    if (!m.render || m.verts.size() < 9) continue;
    std::vector<float> world(m.verts);
    for (size_t i = 0; i + 2 < world.size(); i += 3) {
      std::string at = Lower(m.name);
      for (int depth = 0; depth < 64 && !at.empty(); ++depth) {
        const auto it = placed.find(at);
        if (it == placed.end()) break;
        Through(it->second, &world[i]);
        at = it->second.parent;
      }
    }
    const size_t count = world.size() / 3;
    for (size_t f = 0; f + 2 < m.faces.size(); f += 3) {
      const size_t a = static_cast<size_t>(m.faces[f]), b = static_cast<size_t>(m.faces[f + 1]),
                   c = static_cast<size_t>(m.faces[f + 2]);
      if (a >= count || b >= count || c >= count) continue;
      data::ColumnTri t;
      for (int k = 0; k < 3; ++k) {
        t.a[k] = world[3 * a + k];
        t.b[k] = world[3 * b + k];
        t.c[k] = world[3 * c + k];
      }
      t.see_through = m.transparency_hint > 0 || cutout.count(Lower(m.bitmap)) > 0;
      out.push_back(t);
    }
  }
  return out;
}

bool ReadModel(const char* file, data::VfxEffect* effect, std::string* why) {
  std::string bytes, error;
  if (!ReadFile(file, &bytes)) {
    *why = "can't open it";
    return false;
  }
  if (data::ReadVfxBinaryModel(bytes, effect, &error, true)) return true;
  std::string ascii_error;
  *effect = data::VfxEffect();
  if (data::ReadVfxAsciiModel(bytes, effect, &ascii_error)) return true;
  *why = error + " / " + ascii_error;
  return false;
}

}  // namespace

int main(int argc, char** argv) {
  // A mode with the wrong number of arguments (or one it doesn't know) is a usage error, exit 2 - never a file to read
  // (LD fix round 1: "--drop-events" short of an argument read "--drop-events" as the model).
  const std::string mode = argc >= 2 ? argv[1] : "";
  const bool usage = argc < 2 || (mode == "--model" && argc != 4) || (mode == "--anims" && argc < 3) ||
                     (mode == "--drop-events" && argc != 6) || (mode == "--bounds" && argc < 3) || (mode == "--columns" && (argc < 3 || argc > 9)) || (mode == "--bitmaps" && argc != 3) ||
                     (mode == "--emitters" && argc < 3) || (mode == "--mask" && argc < 5) ||
                     (mode.rfind("--", 0) == 0 && mode != "--model" && mode != "--anims" && mode != "--drop-events" &&
                      mode != "--bounds" && mode != "--emitters" && mode != "--mask" && mode != "--columns" &&
                      mode != "--bitmaps");
  if (usage) {
    std::fprintf(stderr,
                 "usage: mdlmesh <file.mdl> | mdlmesh --model <draft.vfx> <name> | mdlmesh --anims <file.mdl>... | "
                 "mdlmesh --drop-events <anim> <event> <in.mdl> <out.mdl> | mdlmesh --bounds <file.mdl>... | "
                 "mdlmesh --emitters <file.mdl>... | mdlmesh --mask <in.mdl> <out.mdl> <name> [<texture>=<material>]...\n");
    return 2;
  }
  if (mode == "--model") {
    std::ifstream d(argv[2], std::ios::binary);
    std::stringstream ds;
    ds << d.rdbuf();
    data::VfxEffect effect;
    std::string error;
    if (!data::ReadVfxDraft(ds.str(), &effect, &error)) {
      std::fprintf(stderr, "draft failed: %s\n", error.c_str());
      return 1;
    }
    std::cout << data::WriteVfxModel(effect, argv[3]);
    return 0;
  }
  if (mode == "--anims") {
    for (int i = 2; i < argc; ++i) {
      std::string bytes, error;
      std::vector<data::ModelAnimation> anims;
      if (!ReadFile(argv[i], &bytes)) {
        std::printf("# model %s unreadable can't open it\n", argv[i]);
        continue;
      }
      if (!data::ReadModelAnimations(bytes, &anims, &error)) {
        std::printf("# model %s unreadable %s\n", argv[i], error.c_str());
        continue;
      }
      const bool compiled = bytes.size() >= 4 && bytes.compare(0, 4, std::string(4, '\0')) == 0;  // as the reader tells them
      std::printf("# model %s %s\n", argv[i], compiled ? "compiled" : "ascii");
      for (size_t a = 0; a < anims.size(); ++a) {
        std::printf("anim %s length %g header %zu events %zu %zu\n", anims[a].name.c_str(), anims[a].length, anims[a].header,
                    anims[a].event_at, anims[a].events.size());
        for (const data::ModelEvent& e : anims[a].events) std::printf("event %zu %g %s\n", a, e.time, e.name.c_str());
      }
      data::VfxEffect effect;
      std::string emitter_error;
      if (Emitters(bytes, &effect, &emitter_error)) {
        for (const data::VfxEmitter& e : effect.emitters) std::printf("emitter %s %s\n", e.name.c_str(), e.update.c_str());
      } else {
        std::printf("# emitters unreadable %s\n", emitter_error.c_str());
      }
    }
    return 0;
  }
  if (mode == "--bitmaps") {
    std::ifstream list(argv[2]);
    std::string line;
    while (std::getline(list, line)) {
      std::istringstream words(line);
      std::string file;
      if (!(words >> file) || file == "cutout") continue;
      data::VfxEffect effect;
      std::string why;
      if (!ReadModel(file.c_str(), &effect, &why)) {
        std::printf("# model %s unreadable %s\n", file.c_str(), why.c_str());
        continue;
      }
      std::set<std::string> seen;
      for (const data::VfxPlane& m : effect.planes) {
        if (!m.render || m.verts.size() < 9 || m.bitmap.empty()) continue;
        if (seen.insert(Lower(m.bitmap)).second) std::printf("bitmap %s %s\n", file.c_str(), Lower(m.bitmap).c_str());
      }
    }
    return 0;
  }
  if (mode == "--columns") {
    data::FitParams fit;  // (the count's, when given: the kept fill, the plan cell, the band, the fallback's three)
    float* const given[] = {&fit.fill, &fit.plan_cell, &fit.band, &fit.solid_fill, &fit.solid_depth, &fit.solid_most};
    for (int a = 3; a < argc; ++a) *given[a - 3] = static_cast<float>(std::atof(argv[a]));
    std::ifstream list(argv[2]);
    std::string line;
    std::set<std::string> cutout;
    while (std::getline(list, line)) {
      std::istringstream words(line);
      std::string file;
      if (!(words >> file)) continue;
      if (file == "cutout") {
        for (std::string name; words >> name;) cutout.insert(Lower(name));
        continue;
      }
      data::VfxEffect effect;
      std::string why;
      if (!ReadModel(file.c_str(), &effect, &why)) {
        std::printf("# model %s unreadable %s\n", file.c_str(), why.c_str());
        continue;
      }
      const std::vector<data::ColumnTri> tris = DrawnTriangles(effect, cutout);
      data::Footprint at;
      int faces = 0;
      for (int i = 0; words >> at.floor_z >> at.x0 >> at.x1 >> at.y0 >> at.y1 >> faces; ++i) {
        at.shape.assign(static_cast<size_t>(std::max(0, faces)) * 6, 0.0f);
        for (float& v : at.shape) words >> v;
        const float top = data::StandingTop(tris, at);
        float cover[4] = {0, 0, 0, 0};
        data::SideCoverage(tris, at, top, cover);
        std::printf("column %s %d %.3f %.3f %.3f %.3f %.3f\n", file.c_str(), i, top, cover[0], cover[1], cover[2],
                    cover[3]);
        std::vector<float> fills;
        data::FitCount count;
        for (const data::FitBox& b : data::FitFootprint(tris, at, fit, nullptr, &fills, &count)) {
          std::printf("fit %s %d %.3f %.3f %.3f %.3f %.3f %.3f\n", file.c_str(), i, b.lo[0], b.hi[0], b.lo[1], b.hi[1],
                      b.lo[2], b.hi[2]);
        }
        int tenths[10] = {0};
        for (float f : fills) ++tenths[std::min(9, static_cast<int>(f * 10.0f))];
        std::printf("fills %s %d %d %d %d %d %d %d %d %d %d %d\n", file.c_str(), i, tenths[0], tenths[1], tenths[2],
                    tenths[3], tenths[4], tenths[5], tenths[6], tenths[7], tenths[8], tenths[9]);
        std::printf("pieces %s %d %d %d %d\n", file.c_str(), i, count.sunk, count.solid, count.solid_boxes);
      }
    }
    return 0;
  }
  if (mode == "--bounds") {
    for (int i = 2; i < argc; ++i) {
      std::string bytes, error;
      if (!ReadFile(argv[i], &bytes)) {
        std::printf("# model %s unreadable can't open it\n", argv[i]);
        continue;
      }
      data::VfxEffect effect;
      if (!data::ReadVfxBinaryModel(bytes, &effect, &error, true)) {
        std::string ascii_error;
        effect = data::VfxEffect();
        if (!data::ReadVfxAsciiModel(bytes, &effect, &ascii_error)) {
          std::printf("# model %s unreadable %s / %s\n", argv[i], error.c_str(), ascii_error.c_str());
          continue;
        }
      }
      float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
      int meshes = 0;
      if (!VisibleBounds(effect, lo, hi, &meshes)) {
        std::printf("# model %s nomesh\n", argv[i]);
        continue;
      }
      std::printf("bounds %s %.3f %.3f %.3f %.3f %.3f %.3f %d\n", argv[i], lo[0], hi[0], lo[1], hi[1], lo[2], hi[2],
                  meshes);
    }
    return 0;
  }
  if (mode == "--emitters") {
    for (int i = 2; i < argc; ++i) {
      std::string bytes;
      if (!ReadFile(argv[i], &bytes)) {
        std::printf("# model %s unreadable can't open it\n", argv[i]);
        continue;
      }
      if (bytes.size() < 4 || bytes.compare(0, 4, std::string(4, '\0')) != 0) {
        std::printf("# model %s ascii\n", argv[i]);
        continue;
      }
      std::printf("# model %s compiled\n", argv[i]);
      for (const data::EmitterTexture& e : data::ReadEmitterTextures(bytes)) {
        std::printf("texture %s %s %s\n", e.node.c_str(), e.update.c_str(), e.texture.empty() ? "-" : e.texture.c_str());
      }
    }
    return 0;
  }
  if (mode == "--mask") {
    std::string bytes;
    if (!ReadFile(argv[2], &bytes)) {
      std::fprintf(stderr, "can't open %s\n", argv[2]);
      return 1;
    }
    std::map<std::string, std::string> materials;
    for (int i = 5; i < argc; ++i) {
      const std::string pair = argv[i];
      const size_t eq = pair.find('=');
      if (eq == std::string::npos || eq == 0 || eq + 1 == pair.size()) {
        std::fprintf(stderr, "not <texture>=<material>: %s\n", argv[i]);
        return 2;
      }
      std::string texture = pair.substr(0, eq);
      for (char& c : texture) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
      materials[texture] = pair.substr(eq + 1);
    }
    std::string why;
    const int changed = data::MaskedModelCopy(&bytes, argv[4], materials, &why);
    if (changed < 0) {
      std::fprintf(stderr, "%s: not copied - %s\n", argv[2], why.c_str());
      return 1;
    }
    std::ofstream out(argv[3], std::ios::binary);
    if (!out || !out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()))) {
      std::fprintf(stderr, "can't write %s\n", argv[3]);
      return 1;
    }
    std::printf("masked %d\n", changed);
    return 0;
  }
  if (mode == "--drop-events") {
    std::string bytes;
    if (!ReadFile(argv[4], &bytes)) {
      std::fprintf(stderr, "can't open %s\n", argv[4]);
      return 1;
    }
    std::vector<data::ModelAnimation> anims;
    std::string error;
    if (!data::ReadModelAnimations(bytes, &anims, &error)) {
      std::fprintf(stderr, "%s: not a model it reads - %s\n", argv[4], error.c_str());
      return 1;
    }
    const int dropped = data::DropAnimationEvents(&bytes, argv[2], argv[3]);
    std::ofstream out(argv[5], std::ios::binary);
    if (!out || !out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()))) {
      std::fprintf(stderr, "can't write %s\n", argv[5]);
      return 1;
    }
    std::printf("dropped %d\n", dropped);
    return 0;
  }
  std::ifstream f(argv[1], std::ios::binary);
  if (!f) {
    std::fprintf(stderr, "can't open %s\n", argv[1]);
    return 1;
  }
  std::stringstream ss;
  ss << f.rdbuf();
  data::VfxEffect effect;
  std::string error;
  const bool binary = data::ReadVfxBinaryModel(ss.str(), &effect, &error, true);
  if (!binary) {
    std::string ascii_error;
    effect = data::VfxEffect();
    if (!data::ReadVfxAsciiModel(ss.str(), &effect, &ascii_error)) {
      std::fprintf(stderr, "read failed: %s / %s\n", error.c_str(), ascii_error.c_str());
      return 1;
    }
  }
  std::cout << data::WriteVfxDraft(effect);
  std::cout << "# source " << (binary ? "binary" : "ascii") << "\n";
  for (const auto& p : effect.planes) {
    std::printf("# mesh %s flags 0x%X verts %zu faces %zu bitmap %s\n", p.name.c_str(), static_cast<unsigned>(p.flags),
                p.verts.size() / 3, p.faces.size() / 3, p.bitmap.c_str());
  }
  return 0;
}
