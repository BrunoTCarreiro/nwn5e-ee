// Cover from objects (#166 part 2; owner, 2026-11-23: "the results from CV are that from all those, the only one that
// blocks LoS is the closed door, all others leave everything clear" - then "A, and apply cover to all three").
// - The table: data\placeable_bounds.txt beside the DLL - each placeables.2da row's model's visible bounds, made at build
//   time from the player's own game (tools/data/placeable_bounds.js, through mdlmesh --bounds) and never committed -
//   read at launch (InstallCoverObjects): its rows and misses logged.
// - The boxes: an area's placeables listed every 3 s at most when asked (a script on a creature there: id, scale,
//   resref - not plc_invisobj, nwn5e's own markers (tags nwn5e_*), Spiritual Weapon's force (n5s_spiritforce), an
//   illusion's image (n5c_image)), each one's appearance read from the object (CNWSPlaceable +0x32c, uint16, as
//   light_sources.cpp reads it) and looked up; no bounds, or under 0.3 m tall: no box (a miss logged once per
//   appearance). Its box: the bounds turned by its facing (+0xb0) and scaled, at its place (rules::BoxOf). Static
//   placeables count: the server loads them as objects (LoadPlaceable's "Static", light_sources.cpp +0x5a0), and the
//   area's list holds them. Plot or not doesn't matter.
// - A line: blocked when the engine's (CNWSArea::ClearLineOfSight: the tileset's walls, shut doors) is, or a box is in
//   the way (rules::SegmentHitsBox, each box culled by the segment's bounds; a box the line starts inside doesn't
//   count - the looker's own table edge). At most kBoxTestsPerSecond box tests a second for every line together
//   (past it, lines count as clear for the rest of that second); the cost logged once.
// - Cover: the seven body points !los uses (rules::kLosBody: feet, knees, waist, chest, head, shoulders), spread over
//   the target's height by its size and lowered to a crouch in stealth mode (rules::ScaledBodyPoint), from the
//   observer's eyes by its size (rules::EyeHeight: Medium 1.6 m) - the blocked ones counted (rules::CoverFromBlocked:
//   4 Half, 5-6 Three-Quarters, 7 Total; owner, 2026-11-23: "Your recommendations are good"); kept a second while
//   neither moves.
// - Uses: !los (los_command.cpp), the cones' slices (stealth_watch.cpp), a hider behind Three-Quarters or Total Cover
//   unseen (rules_perception.cpp), attacks' AC and Total Cover's refusal (rules_cover.cpp, action_order.cpp), and
//   Dexterity saves from the effect's origin (here: SaveCoverBonus, from rules_save_roll.cpp); #184: the boxes round a
//   spell's point of origin, and the origin itself, for its particle mask (spell_mask.cpp: ObjectBoxesAround,
//   SpellOriginOf; !maskproof's ObjectBoxesNear).
// - #184 part 4, breaking: a placeable broken (0 HP: light_sources.cpp's DoDamage hook) leaves every area's boxes and the
//   kept covers on the next server frame (CoverPlaceableBroken: after the spell resolving now - an instant area reads
//   its obstacles as it takes effect, so creatures behind a bookcase its own blast broke keep their cover from it), and
//   stays out while it lingers before the engine removes it; a placeable destroyed outright blocks nothing once it's
//   gone (ObjectsBlockLine skips a box whose placeable isn't there). The spells' lasting masks round it are re-measured.
// - #184's house rule areas_fill_around (on by default): a lasting area's lines - an area-of-effect object's, or
//   Entangle, Grease, Fog Cloud, Web, Cloudkill, Stinking Cloud, Incendiary Cloud's as they appear (rules::AreaIsLasting)
//   - count only the engine's (walls, shut doors): no placeable leaves a creature out of it or gives it cover against
//   its saves. Instant cones, lines and bursts keep the 2024 rule.

#include "object_cover.h"

#include <windows.h>

#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "action_guard.h"
#include "chat.h"
#include "config.h"
#include "creature.h"
#include "data_serving.h"
#include "ee_layout.h"
#include "effects.h"
#include "engine.h"
#include "hooks.h"
#include "log.h"
#include "player_text.h"
#include "rules/area_origin.h"
#include "rules/cover_objects.h"
#include "rules/los_probe.h"
#include "rules/tile_boxes.h"
#include "rules/reposition.h"
#include "rules/spells2024.h"
#include "server_tick.h"
#include "spell_gather.h"
#include "spell_mask.h"

void* GameObjectById(uint32_t id);       // light_sources.cpp (the NWS object)
bool HoldsRangedWeapon(void* creature);  // light_sources.cpp (baseitems.2da RangedWeapon)

namespace {

struct Vec3 {
  float x, y, z;
};
using ClearLineOfSightFn = int (*)(void* area, Vec3 from, Vec3 to, Vec3* hit, uint32_t* hit_object, uint32_t from_id,
                                   uint32_t to_id, int flag);
using PlaceableByIdFn = void* (*)(void* app, uint32_t id);
using ComputeHeightFn = float (*)(void* area, Vec3 at);
constexpr const char* kGetPlaceableById = "?GetPlaceableByGameObjectID@CServerExoApp@@QEAAPEAVCNWSPlaceable@@I@Z";
constexpr size_t kPlaceableAppearance = 0x32c;  // uint16 (placeables.2da; light_sources.cpp)
constexpr size_t kSpellTargetX = 0x208;  // CNWSObject: the last spell's target location, float x y z (GetSpellTargetLocation)
constexpr uint64_t kRefreshMs = 3000;
constexpr uint64_t kKeepMs = 1000;       // a cover kept while neither moves
constexpr uint64_t kTellEveryMs = 6000;  // a round
constexpr int kBoxTestsPerSecond = 50000;

struct Box {
  uint32_t id = 0;
  rules::ObjectBox box;
  bool tile = false;  // #166 step 3: a tile's own obstacle (its id kTileBoxIds | n, never a game object)
};

// #166 step 3 (owner, 2026-11-23: "Sure, let's go ahead with step 3"): the area's tiles, as the engine keeps them - read
// from nwmain 89.8193.37: CNWSArea::GetTile(int x, int y) is `tiles + (y * width + x) * 0x68`, width +0xc, height +0x10,
// tiles +0x1c8; a CNWSTile (CNWTile's fields - SetPosition, SetOrientation, GetLocation): its centre x / y +0x8 / +0xc,
// its height in metres +0x10 (the tile's height x the tileset's step), its orientation +0x24 (quarter turns), its
// CNWTileData* +0x30 (GetTileData) whose model's resref is at +0x10 (GetModelResRef: 16 characters).
constexpr size_t kAreaTileWidth = 0xc, kAreaTileHeight = 0x10, kAreaTiles = 0x1c8, kTileSize = 0x68;
constexpr size_t kTileCentreX = 0x8, kTileCentreY = 0xc, kTileZ = 0x10, kTileOrientation = 0x24, kTileData = 0x30;
constexpr size_t kTileDataModel = 0x10;
constexpr uint32_t kTileBoxIds = 0xF0000000u;
struct AreaBoxes {
  uint64_t at = 0;
  std::vector<Box> boxes;
};
struct Kept {
  uint64_t at = 0;
  float a[3] = {0, 0, 0}, b[3] = {0, 0, 0};
  rules::Cover cover = rules::Cover::kNone;
  std::string by;
  uint32_t by_id = 0;
  bool crouched = false;
};

std::map<int, rules::ModelBounds> g_bounds;  // placeables.2da row -> its model's bounds
std::unordered_map<std::string, std::vector<rules::ModelBounds>> g_tile_bounds;  // tile model -> its boxes (tile space)
std::unordered_map<void*, std::vector<Box>> g_tile_boxes;  // area -> its tiles' boxes, placed once
uint32_t g_next_tile_box = 0;
bool g_table = false;
std::unordered_map<void*, AreaBoxes> g_areas;
std::unordered_map<uint32_t, std::string> g_names;  // placeable id -> resref
std::set<int> g_missed;                             // appearances logged without bounds
std::unordered_map<uint64_t, Kept> g_kept;          // (observer, target) -> its cover
std::unordered_map<uint64_t, uint64_t> g_told;      // (kind, a, b) -> when told
std::set<uint32_t> g_gone;                          // #184 part 4: placeables broken (0 HP), dropped from the boxes
std::vector<uint32_t> g_breaking;                   // broken this frame: dropped on the next
ClearLineOfSightFn g_clear_line = nullptr;
PlaceableByIdFn g_placeable_by_id = nullptr;
ComputeHeightFn g_compute_height = nullptr;
std::unordered_map<uint64_t, uint64_t> g_repositioned;  // (attacker, target) -> when its move was queued
void** g_app_manager = nullptr;
int g_logged = 0;

struct Cost {
  uint64_t start = 0;
  int lines = 0, tests = 0, hits = 0;
  double ms = 0;
  bool logged = false, capped = false;
};
Cost g_cost;

uint32_t IdOf(const void* object) { return object ? Field<uint32_t>(object, ee::kObjectId) : ee::kObjectInvalid; }
uint64_t Pair(uint32_t a, uint32_t b) { return (static_cast<uint64_t>(a) << 32) | b; }

std::wstring DllDirectory() {
  HMODULE module = nullptr;
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                     reinterpret_cast<LPCWSTR>(&DllDirectory), &module);
  wchar_t path[MAX_PATH] = {};
  GetModuleFileNameW(module, path, MAX_PATH);
  std::wstring directory = path;
  const size_t slash = directory.find_last_of(L"\\/");
  return slash == std::wstring::npos ? L"." : directory.substr(0, slash);
}

void* PlaceableById(uint32_t id) {
  if (!g_placeable_by_id || !g_app_manager || !*g_app_manager) return nullptr;
  void* app = Field<void*>(*g_app_manager, ee::kAppManagerServerApp);
  return app ? g_placeable_by_id(app, id) : nullptr;
}

// Once a round for each (kind, a, b).
bool TellNow(int kind, uint32_t a, uint32_t b) {
  const uint64_t now = GetTickCount64();
  if (g_told.size() > 1024) g_told.clear();
  uint64_t& told = g_told[Pair(a, b) ^ (static_cast<uint64_t>(kind) << 56)];
  if (told && now < told + kTellEveryMs) return false;
  told = now;
  return true;
}

bool LogSlotHere() {
  if (!g_config.log_attacks || g_logged >= 300) return false;
  ++g_logged;
  return true;
}

bool CoverTilesOn() { return g_config.cover_tiles && !g_tile_bounds.empty(); }

// #166 step 3: an area's tiles' boxes - each tile's model looked up in data\tile_bounds.txt, its boxes turned and
// placed as the tile is (rules::TileBox). Tiles don't move: placed once an area.
const std::vector<Box>& TileBoxesOf(void* area) {
  const auto known = g_tile_boxes.find(area);
  if (known != g_tile_boxes.end()) return known->second;
  std::vector<Box>& boxes = g_tile_boxes[area];
  const int width = Field<int32_t>(area, kAreaTileWidth), height = Field<int32_t>(area, kAreaTileHeight);
  const uint8_t* tiles = Field<const uint8_t*>(area, kAreaTiles);
  if (!tiles || width <= 0 || height <= 0 || width > 64 || height > 64) return boxes;
  int with = 0;
  std::string example;
  for (int i = 0; i < width * height; ++i) {
    const uint8_t* tile = tiles + static_cast<size_t>(i) * kTileSize;
    const uint8_t* data = *reinterpret_cast<const uint8_t* const*>(tile + kTileData);
    if (!data) continue;
    char resref[17] = {};
    memcpy(resref, data + kTileDataModel, 16);
    std::string model = resref;
    for (char& c : model) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    const auto found = g_tile_bounds.find(model);
    if (found == g_tile_bounds.end()) continue;
    ++with;
    const float cx = *reinterpret_cast<const float*>(tile + kTileCentreX);
    const float cy = *reinterpret_cast<const float*>(tile + kTileCentreY);
    const float cz = *reinterpret_cast<const float*>(tile + kTileZ);
    const int turn = *reinterpret_cast<const int32_t*>(tile + kTileOrientation);
    for (const rules::ModelBounds& b : found->second) {
      Box box;
      box.id = kTileBoxIds | (g_next_tile_box++ & 0x0FFFFFFFu);
      box.tile = true;
      box.box = rules::TileBox(b, turn, cx, cy, cz);
      g_names[box.id] = model;
      boxes.push_back(box);
      if (example.empty()) {
        char e[200];
        sprintf_s(e, "%s at tile %d,%d (centre %.1f, %.1f, height %.2f, turned %d): x %.1f..%.1f y %.1f..%.1f, %.1f m tall",
                  model.c_str(), i % width, i / width, cx, cy, cz, turn, box.box.lo[0], box.box.hi[0], box.box.lo[1],
                  box.box.hi[1], box.box.hi[2] - box.box.lo[2]);
        example = e;
      }
    }
  }
  static int logged = 0;
  if (logged < 12) {
    ++logged;
    Log("cover objects: an area's tiles (%dx%d) - %d with a tile blocker, %zu boxes%s%s", width, height, with,
        boxes.size(), example.empty() ? "" : "; e.g. ", example.c_str());
  }
  return boxes;
}

bool BoxAlive(const Box& box) { return box.tile || PlaceableById(box.id); }

// The area's placeables as boxes, listed again when older than kRefreshMs; and (#166 step 3) its tiles' boxes.
const std::vector<Box>& BoxesOf(void* area, uint32_t self) {
  AreaBoxes& cache = g_areas[area];
  const uint64_t now = GetTickCount64();
  if (cache.at && now < cache.at + kRefreshMs) return cache.boxes;
  void* me = CreatureById(self);
  if (!me || engine::AreaOf(me) != area) return cache.boxes;
  cache.at = now;
  cache.boxes.clear();
  const int ran = RunScriptChunk(
      "object a = GetArea(OBJECT_SELF); string s = \"\"; object o = GetFirstObjectInArea(a, OBJECT_TYPE_PLACEABLE);"
      "while (GetIsObjectValid(o)) {"
      " string r = GetResRef(o); string t = GetTag(o);"
      " if (r != \"plc_invisobj\" && t != \"n5s_spiritforce\" && t != \"n5c_image\" && GetStringLeft(t, 6) != \"nwn5e_\")"
      "  s += ObjectToString(o) + \" \" + FloatToString(GetObjectVisualTransform(o, OBJECT_VISUAL_TRANSFORM_SCALE), 0, 3)"
      "   + \" \" + r + \";\";"
      " o = GetNextObjectInArea(a, OBJECT_TYPE_PLACEABLE);"
      "}"
      "SetLocalString(OBJECT_SELF, \"nwn5e_cover_list\", s);",
      self);
  static bool failed_told = false;
  if (ran != 0 && !failed_told) {
    failed_told = true;
    Log("cover objects: the placeables' listing script failed (%d) - no boxes", ran);
  }
  const std::string list = engine::GetLocalString(me, "nwn5e_cover_list");
  int listed = 0, missing = 0, small = 0;
  std::string example;
  std::istringstream entries(list);
  std::string entry;
  while (std::getline(entries, entry, ';')) {
    std::istringstream words(entry);
    std::string hex, resref;
    float scale = 1.0f;
    if (!(words >> hex >> scale >> resref)) continue;
    ++listed;
    const uint32_t id = static_cast<uint32_t>(strtoul(hex.c_str(), nullptr, 16));
    void* placeable = PlaceableById(id);
    if (!placeable || g_gone.count(id)) continue;  // (#184 part 4: broken - it lingers 2 s, its box gone at once)
    const int appearance = Field<uint16_t>(placeable, kPlaceableAppearance);
    const auto found = g_bounds.find(appearance);
    if (found == g_bounds.end()) {
      ++missing;
      if (g_missed.insert(appearance).second && g_missed.size() <= 40) {
        Log("cover objects: %s (appearance %d) - no bounds in data\\placeable_bounds.txt: no cover from it (logged once)",
            resref.c_str(), appearance);
      }
      continue;
    }
    if (!rules::BoundsCount(found->second)) {
      ++small;
      continue;
    }
    Box box;
    box.id = id;
    box.box = rules::BoxOf(found->second, Field<float>(placeable, ee::kObjectPositionX),
                           Field<float>(placeable, ee::kObjectPositionY), Field<float>(placeable, ee::kObjectPositionZ),
                           Field<float>(placeable, ee::kObjectOrientationX),
                           Field<float>(placeable, ee::kObjectOrientationY), scale);
    cache.boxes.push_back(box);
    g_names[id] = resref;
    if (example.empty()) {
      char e[160];
      sprintf_s(e, "%s appearance %d: %.2f x %.2f x %.2f m", resref.c_str(), appearance, 2 * box.box.half[0],
                2 * box.box.half[1], 2 * box.box.half[2]);
      example = e;
    }
  }
  static int logged = 0;
  if (logged < 12) {
    ++logged;
    Log("cover objects: an area listed - %d placeables, %zu boxes (%d without bounds, %d under %.1f m)%s%s", listed,
        cache.boxes.size(), missing, small, rules::kCoverMinHeight, example.empty() ? "" : "; e.g. ", example.c_str());
  }
  if (CoverTilesOn()) {
    const std::vector<Box>& tiles = TileBoxesOf(area);
    cache.boxes.insert(cache.boxes.end(), tiles.begin(), tiles.end());
  }
  return cache.boxes;
}

void CountCost(uint64_t now, double ms, int tests, bool hit) {
  if (now >= g_cost.start + 1000) {
    if (!g_cost.logged && g_cost.lines > 0) {
      g_cost.logged = true;
      Log("cover objects: in a second, %d lines against the boxes - %d box tests, %d blocked, %.2f ms in all (at most "
          "%d box tests a second; logged once)",
          g_cost.lines, g_cost.tests, g_cost.hits, g_cost.ms, kBoxTestsPerSecond);
    }
    g_cost.start = now;
    g_cost.lines = g_cost.tests = g_cost.hits = 0;
    g_cost.ms = 0;
  }
  ++g_cost.lines;
  g_cost.tests += tests;
  g_cost.hits += hit ? 1 : 0;
  g_cost.ms += ms;
}

// A script's answer: an object's name (GetName), "" when gone.
std::string NameOf(uint32_t self, uint32_t id) {
  void* me = CreatureById(self);
  if (!me) return "";
  char code[200];
  sprintf_s(code, "SetLocalString(OBJECT_SELF, \"nwn5e_cover_name\", GetName(StringToObject(\"%x\")));", id);
  RunScriptChunk(code, self);
  return engine::GetLocalString(me, "nwn5e_cover_name");
}

// The words for what covers: a placeable's name, a tile's feature, else "a wall" (the engine's line).
std::string ByWords(uint32_t self, uint32_t by_id) {
  if (IsTileBox(by_id)) return TileFeatureWords(by_id);
  if (by_id == ee::kObjectInvalid) return PlayerText("cover.by_wall");
  const std::string name = NameOf(self, by_id);
  return name.empty() ? PlayerText("cover.by_wall") : name;
}

const char* CoverLogWords(rules::Cover cover) {
  switch (cover) {
    case rules::Cover::kHalf: return "Half Cover";
    case rules::Cover::kThreeQuarters: return "Three-Quarters Cover";
    case rules::Cover::kTotal: return "Total Cover";
    case rules::Cover::kNone: break;
  }
  return "no cover";
}

bool IsPlayerCharacter(void* creature) {
  void* stats = StatsOf(creature);
  return stats && ReadCreatureFacts(stats).is_player;
}

// #166 decision 3 (owner, 2026-11-23): an AI attacker refused by Total Cover moves - a ranged one sideways to a spot its
// own sight test finds a line from (rules::SidestepSpots: 1.5, 3, 4.5 m to either side; no Total Cover from there),
// else closer; a melee one round the obstacle to its target (the engine's path). Queued once a round per attacker and
// target - its actions cleared, the move, then the attack - outside the engine's action processing (DelayCommand).
void Reposition(void* creature, void* target, bool ranged) {
  const uint32_t a = IdOf(creature), t = IdOf(target);
  const uint64_t now = GetTickCount64();
  if (g_repositioned.size() > 512) g_repositioned.clear();
  uint64_t& queued = g_repositioned[Pair(a, t)];
  if (queued && now < queued + kTellEveryMs) return;  // its move is under way: the attack dropped, nothing new
  queued = now;
  void* area = engine::AreaOf(creature);
  const float ax = Field<float>(creature, ee::kObjectPositionX), ay = Field<float>(creature, ee::kObjectPositionY);
  const float tx = Field<float>(target, ee::kObjectPositionX), ty = Field<float>(target, ee::kObjectPositionY);
  const float eye = rules::EyeHeight(Field<int32_t>(creature, ee::kCreatureSize));
  std::vector<rules::Sidestep> spots;
  std::vector<bool> clear;
  std::vector<float> heights;
  if (ranged && area) {
    spots = rules::SidestepSpots(ax, ay, tx, ty);
    for (const rules::Sidestep& spot : spots) {
      float ground = Field<float>(creature, ee::kObjectPositionZ);
      if (g_compute_height) ground = g_compute_height(area, Vec3{spot.x, spot.y, ground});
      heights.push_back(ground);
      if (ground <= ee::kAreaOffGridHeight + 0.01f) {
        clear.push_back(false);
        continue;
      }
      const float from[3] = {spot.x, spot.y, ground + eye};
      CoverPoint points[rules::kLosBodyPoints];
      clear.push_back(CoverFrom(area, a, a, from, target, points, nullptr, nullptr) != rules::Cover::kTotal);
    }
  }
  int pick = -1;
  const rules::Reposition choice = rules::ChooseReposition(ranged, clear, &pick);
  char code[700];
  char what[160];
  if (choice == rules::Reposition::kSidestep) {
    const rules::Sidestep& spot = spots[static_cast<size_t>(pick)];
    sprintf_s(code,
              "object t = StringToObject(\"%x\");"
              "location at = Location(GetArea(OBJECT_SELF), Vector(%.2f, %.2f, %.2f), GetFacing(OBJECT_SELF));"
              "DelayCommand(0.10, ClearAllActions());"
              "DelayCommand(0.11, ActionMoveToLocation(at, TRUE));"
              "DelayCommand(0.12, ActionAttack(t));",
              t, spot.x, spot.y, heights[static_cast<size_t>(pick)]);
    sprintf_s(what, "steps %.1f m aside to (%.1f, %.1f) - a line from there", sqrtf((spot.x - ax) * (spot.x - ax) +
                                                                                   (spot.y - ay) * (spot.y - ay)),
              spot.x, spot.y);
  } else {
    sprintf_s(code,
              "object t = StringToObject(\"%x\");"
              "DelayCommand(0.10, ClearAllActions());"
              "DelayCommand(0.11, ActionMoveToObject(t, TRUE, %.1f));"
              "DelayCommand(0.12, ActionAttack(t));",
              t, choice == rules::Reposition::kCloseIn ? 2.0f : 1.0f);
    sprintf_s(what, "%s", choice == rules::Reposition::kCloseIn
                              ? "closes in (no spot within 5 m to either side has a line)"
                              : "walks round the obstacle to it");
  }
  RunScriptChunk(code, a);
  if (LogSlotHere()) {
    Log("cover: 0x%08X's %s attack on 0x%08X refused - Total Cover; it %s", a, ranged ? "ranged" : "melee", t, what);
  }
}

}  // namespace

bool CoverObjectsOn() {
  return g_table && g_config.cover_objects && g_config.mode == rules::RuleVariant::kFaithful;
}

bool IsTileBox(uint32_t id) { return (id & 0xF0000000u) == kTileBoxIds && g_names.count(id) > 0; }

std::string TileFeatureWords(uint32_t id) { return PlayerText("cover.tile_feature", {{"model", ObjectName(id)}}); }

std::string ObjectName(uint32_t id) {
  const auto it = g_names.find(id);
  return it == g_names.end() ? "" : it->second;
}

std::vector<NearObjectBox> ObjectBoxesNear(void* creature, float metres) {
  std::vector<NearObjectBox> out;
  void* area = creature ? engine::AreaOf(creature) : nullptr;
  if (!CoverObjectsOn() || !area) return out;
  const float x = Field<float>(creature, ee::kObjectPositionX), y = Field<float>(creature, ee::kObjectPositionY);
  for (const Box& box : BoxesOf(area, IdOf(creature))) {
    const float d = hypotf(box.box.centre[0] - x, box.box.centre[1] - y);
    if (d > metres) continue;
    NearObjectBox found;  // not "near": windows.h's macro
    found.id = box.id;
    found.name = ObjectName(box.id);
    found.box = box.box;
    found.metres = d;
    out.push_back(found);
  }
  std::sort(out.begin(), out.end(), [](const NearObjectBox& a, const NearObjectBox& b) { return a.metres < b.metres; });
  return out;
}

std::vector<NearObjectBox> ObjectBoxesAround(void* area, uint32_t lister, const float at[3], float metres) {
  std::vector<NearObjectBox> out;
  if (!CoverObjectsOn() || !area) return out;
  for (const Box& box : BoxesOf(area, lister)) {
    if (!BoxAlive(box)) continue;
    const float d = rules::BoxGroundDistance(at, box.box);
    if (d > metres) continue;
    NearObjectBox found;
    found.id = box.id;
    found.name = ObjectName(box.id);
    found.box = box.box;
    found.metres = d;
    out.push_back(found);
  }
  std::sort(out.begin(), out.end(), [](const NearObjectBox& a, const NearObjectBox& b) { return a.metres < b.metres; });
  return out;
}

void CoverPlaceableBroken(uint32_t id) {
  if (g_table) g_breaking.push_back(id);
}

bool ObjectsBlockLine(void* area, uint32_t self, const float a[3], const float b[3], uint32_t* blocker, float* t) {
  if (!CoverObjectsOn() || !area) return false;
  const uint64_t now = GetTickCount64();
  if (now < g_cost.start + 1000 && g_cost.tests >= kBoxTestsPerSecond) {
    if (!g_cost.capped) {
      g_cost.capped = true;
      Log("cover objects: %d box tests in a second - the rest of that second's lines count as clear (logged once)",
          kBoxTestsPerSecond);
    }
    return false;
  }
  LARGE_INTEGER start, stop, frequency;
  QueryPerformanceCounter(&start);
  const std::vector<Box>& boxes = BoxesOf(area, self);
  int tests = 0;
  bool hit = false;
  float best = 2.0f;
  for (const Box& box : boxes) {
    if (!rules::SegmentNearBox(a, b, box.box)) continue;
    ++tests;
    if (rules::PointInBox(a, box.box)) continue;  // the looker stands in it: its own table's edge
    if (!BoxAlive(box)) continue;                   // #184 part 4: destroyed since the list was made
    float at = 0.0f;
    if (rules::SegmentHitsBox(a, b, box.box, &at) && at < best) {
      best = at;
      hit = true;
      if (blocker) *blocker = box.id;
    }
  }
  if (t && hit) *t = best;
  QueryPerformanceCounter(&stop);
  QueryPerformanceFrequency(&frequency);
  CountCost(now, 1000.0 * (stop.QuadPart - start.QuadPart) / frequency.QuadPart, tests, hit);
  return hit;
}

rules::Cover CoverFrom(void* area, uint32_t from_id, uint32_t self, const float eye[3], void* target,
                       CoverPoint points[rules::kLosBodyPoints], std::string* by, uint32_t* by_id, bool placeables) {
  if (by) by->clear();
  if (by_id) *by_id = ee::kObjectInvalid;
  if (!area || !target) return rules::Cover::kNone;
  const uint32_t target_id = IdOf(target);
  const float tx = Field<float>(target, ee::kObjectPositionX), ty = Field<float>(target, ee::kObjectPositionY),
              tz = Field<float>(target, ee::kObjectPositionZ);
  const int size = Field<int32_t>(target, ee::kCreatureSize);
  const bool crouched = Field<uint8_t>(target, ee::kCreatureStealthMode) == 1;
  std::map<uint32_t, int> blockers;
  int blocked = 0;
  for (int i = 0; i < rules::kLosBodyPoints; ++i) {
    CoverPoint& p = points[i];
    p = CoverPoint();
    float to[3];
    const rules::LosBodyPoint body = rules::ScaledBodyPoint(i, size, crouched);
    rules::LosPointAt(body, eye[0], eye[1], tx, ty, tz, &to[0], &to[1], &to[2]);
    if (g_clear_line) {
      Vec3 hit{to[0], to[1], to[2]};
      uint32_t object = ee::kObjectInvalid;
      const bool open = g_clear_line(area, Vec3{eye[0], eye[1], eye[2]}, Vec3{to[0], to[1], to[2]}, &hit, &object,
                                     from_id, target_id, 1) == 1;
      if (!open) {
        p.clear = false;
        p.blocker = ee::kObjectInvalid;
      }
    }
    uint32_t box = 0;
    if (placeables && p.clear && ObjectsBlockLine(area, self, eye, to, &box, nullptr)) {
      p.clear = false;
      p.object = true;
      p.blocker = box;
    }
    if (!p.clear) {
      ++blocked;
      ++blockers[p.object ? p.blocker : ee::kObjectInvalid];
    }
  }
  int most = 0;
  for (const auto& b : blockers) {
    if (b.second > most) {
      most = b.second;
      if (by) *by = b.first == ee::kObjectInvalid ? "the tileset" : ObjectName(b.first);
      if (by_id) *by_id = b.first;
    }
  }
  return rules::CoverFromBlocked(blocked);
}

rules::Cover CoverBetween(void* observer, void* target, std::string* by, uint32_t* by_id) {
  if (by) by->clear();
  if (by_id) *by_id = ee::kObjectInvalid;
  if (!observer || !target || !CoverObjectsOn()) return rules::Cover::kNone;
  void* area = engine::AreaOf(observer);
  if (!area || engine::AreaOf(target) != area) return rules::Cover::kNone;
  const float eye[3] = {Field<float>(observer, ee::kObjectPositionX), Field<float>(observer, ee::kObjectPositionY),
                        Field<float>(observer, ee::kObjectPositionZ) +
                            rules::EyeHeight(Field<int32_t>(observer, ee::kCreatureSize))};
  const float at[3] = {Field<float>(target, ee::kObjectPositionX), Field<float>(target, ee::kObjectPositionY),
                       Field<float>(target, ee::kObjectPositionZ)};
  const uint32_t id = IdOf(observer);
  const uint64_t now = GetTickCount64();
  if (g_kept.size() > 2048) g_kept.clear();
  Kept& kept = g_kept[Pair(id, IdOf(target))];
  bool same = kept.at && now < kept.at + kKeepMs;
  for (int k = 0; k < 3 && same; ++k) same = fabsf(kept.a[k] - eye[k]) < 0.05f && fabsf(kept.b[k] - at[k]) < 0.05f;
  same = same && kept.crouched == (Field<uint8_t>(target, ee::kCreatureStealthMode) == 1);
  if (!same) {
    CoverPoint points[rules::kLosBodyPoints];
    kept.cover = CoverFrom(area, id, id, eye, target, points, &kept.by, &kept.by_id);
    kept.at = now;
    kept.crouched = Field<uint8_t>(target, ee::kCreatureStealthMode) == 1;
    for (int k = 0; k < 3; ++k) {
      kept.a[k] = eye[k];
      kept.b[k] = at[k];
    }
  }
  if (by) *by = kept.by;
  if (by_id) *by_id = kept.by_id;
  return kept.cover;
}

std::string CoverWords(rules::Cover cover) {
  switch (cover) {
    case rules::Cover::kHalf: return PlayerText("cover.degree.half");
    case rules::Cover::kThreeQuarters: return PlayerText("cover.degree.three_quarters");
    case rules::Cover::kTotal: return PlayerText("cover.degree.total");
    case rules::Cover::kNone: break;
  }
  return "";
}

void TellAttackCover(void* attacker, void* target, rules::Cover cover, int bonus, uint32_t by_id, bool creature) {
  const uint32_t a = IdOf(attacker), t = IdOf(target);
  if (!TellNow(1, a, t)) return;
  if (LogSlotHere()) {
    Log("cover: 0x%08X has %s (+%d AC) against 0x%08X - %s 0x%08X %s", t, CoverLogWords(cover), bonus, a,
        creature ? "a creature" : by_id == ee::kObjectInvalid ? "the tileset" : "the placeable", by_id,
        creature ? "is in the way" : ObjectName(by_id).c_str());
  }
  const std::string what = creature ? PlayerText("cover.by_creature") : ByWords(t, by_id);
  const std::string degree = CoverWords(cover), plus = std::to_string(bonus);
  TellPlayer(a, PlayerText("cover.target_has_cover", {{"cover", degree}, {"bonus", plus}, {"by", what}}));
  TellPlayer(t, PlayerText("cover.you_have_cover", {{"cover", degree}, {"bonus", plus}, {"by", what}}));
}

bool TotalCoverHoldsAttack(void* creature, void* node) {
  if (!CoverObjectsOn() || !creature || !node) return false;
  void* target = CreatureById(Field<uint32_t>(node, ee::kActionFirstParam));
  if (!target || target == creature) return false;
  std::string by;
  uint32_t by_id = ee::kObjectInvalid;
  const rules::Cover cover = CoverBetween(creature, target, &by, &by_id);
  if (cover != rules::Cover::kTotal) return false;
  const float dx = Field<float>(target, ee::kObjectPositionX) - Field<float>(creature, ee::kObjectPositionX);
  const float dy = Field<float>(target, ee::kObjectPositionY) - Field<float>(creature, ee::kObjectPositionY);
  const float metres = sqrtf(dx * dx + dy * dy);
  const bool ranged = HoldsRangedWeapon(creature);
  if (!rules::CoverRefusesAttack(cover, ranged, metres)) return false;
  const uint32_t a = IdOf(creature), t = IdOf(target);
  if (TellNow(2, a, t)) {
    if (LogSlotHere()) {
      Log("cover: 0x%08X's %s attack on 0x%08X refused - Total Cover (%s), %.1f m", a, ranged ? "ranged" : "melee", t,
          by.c_str(), metres);
    }
    TellPlayer(a, PlayerText("cover.total_no_attack", {{"target", NameOf(a, t)}, {"by", ByWords(a, by_id)}}));
  }
  if (!IsPlayerCharacter(creature)) Reposition(creature, target, ranged);
  return true;
}

namespace {

uint32_t g_spell_attack_from = ee::kObjectInvalid;  // SpellAttackFromCreature's creature (the server thread's)

float MetresBetween(void* a, void* b) {
  const float dx = Field<float>(b, ee::kObjectPositionX) - Field<float>(a, ee::kObjectPositionX);
  const float dy = Field<float>(b, ee::kObjectPositionY) - Field<float>(a, ee::kObjectPositionY);
  return sqrtf(dx * dx + dy * dy);
}

// Where a spell attack's line starts: SpellAttackFromCreature's creature, else the caster.
void* SpellAttackOrigin(void* caster) {
  if (g_spell_attack_from == ee::kObjectInvalid) return caster;
  return CreatureById(g_spell_attack_from);
}

// #201: a player character's order to cast a spell attack (rules::IsSpellAttackOrder) at a creature with Total Cover
// from its eyes is refused before the slot is spent, as its attack order would be - a ranged one anywhere, a touch
// within reach (beyond it the caster walks up, and the roll looks again). An NPC's cast goes on: refused as it's rolled.
bool SpellAttackOrderGuard(void* creature, const SpellOrder& order) {
  if (!CoverObjectsOn() || order.fake || !creature || !IsPlayerCharacter(creature)) return false;
  bool melee = false;
  if (!rules::IsSpellAttackOrder(static_cast<int>(order.spell), &melee)) return false;
  void* target = CreatureById(order.target);
  if (!target || target == creature || engine::AreaOf(target) != engine::AreaOf(creature)) return false;
  std::string by;
  uint32_t by_id = ee::kObjectInvalid;
  const rules::Cover cover = CoverBetween(creature, target, &by, &by_id);
  const float metres = MetresBetween(creature, target);
  if (!rules::CoverRefusesAttack(cover, !melee, metres)) return false;
  const uint32_t a = IdOf(creature), t = IdOf(target);
  if (TellNow(6, a, t)) {  // logged and told once a round: clicks again within it use none of the log's lines
    if (LogSlotHere()) {
      Log("cover: 0x%08X's order to cast spell %u (a %s spell attack) at 0x%08X refused - Total Cover (%s), %.1f m: "
          "no slot spent", a, order.spell, melee ? "melee" : "ranged", t, by.c_str(), metres);
    }
    TellPlayer(a, PlayerText("cover.total_no_spell_attack", {{"target", NameOf(a, t)}, {"by", ByWords(a, by_id)}}));
  }
  return true;
}

// #201: the refused spell attacks' lines past the first of a round (Scorching Ray's further rays) - their own cap,
// so they don't use up the cover log's shared lines.
constexpr int kSpellRefusalRepeatLines = 60;
int g_spell_refusal_repeats = 0;

}  // namespace

bool TotalCoverRefusesSpellAttack(void* caster, void* target, int spell) {
  if (!CoverObjectsOn() || !caster || !target || caster == target || !rules::SpellAttackFromCaster(spell)) {
    return false;
  }
  void* from = SpellAttackOrigin(caster);
  if (!from || from == target || engine::AreaOf(from) != engine::AreaOf(target)) return false;
  return rules::CoverOnSpellAttack(CoverBetween(from, target, nullptr, nullptr)).refused;
}

void TellSpellAttackRefused(void* caster, void* target, int spell, bool ranged) {
  void* from = SpellAttackOrigin(caster);
  std::string by;
  uint32_t by_id = ee::kObjectInvalid;
  if (from) CoverBetween(from, target, &by, &by_id);
  const uint32_t a = IdOf(caster), t = IdOf(target);
  const bool first = TellNow(7, a, t);  // once a round: the shared log line and the chat
  const bool again = !first && g_config.log_attacks && g_spell_refusal_repeats < kSpellRefusalRepeatLines;
  if (again) ++g_spell_refusal_repeats;
  if ((first && LogSlotHere()) || again) {
    Log("cover: 0x%08X's %s spell attack on 0x%08X refused - Total Cover (%s), %.1f m%s: no roll, no effect (spell %d)%s",
        a, ranged ? "ranged" : "melee", t, by.c_str(), from ? MetresBetween(from, target) : 0.0f,
        from && from != caster ? " from the creature it leaps from" : "", spell, again ? " - again this round" : "");
  }
  if (first) {
    const std::string what = ByWords(a, by_id);
    TellPlayer(a, PlayerText("cover.total_no_spell_attack", {{"target", NameOf(a, t)}, {"by", what}}));
    TellPlayer(t, PlayerText("cover.total_spell_attack_you", {{"by", ByWords(t, by_id)}}));
  }
  // An NPC caster moves for a line, as for a refused weapon attack (Reposition: queued once a round per caster and
  // target, its move after this cast - so a caster still without a line loses at most a spell a round, never a loop).
  // Not for a leap (the line wasn't its own).
  if (from == caster && !IsPlayerCharacter(caster)) Reposition(caster, target, ranged);
}

SpellAttackFromCreature::SpellAttackFromCreature(uint32_t from) : outer_(g_spell_attack_from) {
  g_spell_attack_from = from;
}

SpellAttackFromCreature::~SpellAttackFromCreature() { g_spell_attack_from = outer_; }

namespace {

// #166 decision 2 (owner, 2026-11-23): the spell's area by its shape (rules/area_origin.h) - nwn5e's own by its
// Spell2024 shape, NWN's own by spells.2da TargetShape and, for one that comes down, its Label. `own`: nwn5e's own;
// `feet`: the area's size.
rules::AreaOrigin AreaKindOf(int spell, bool* own, int* feet) {
  *own = false;
  *feet = 0;
  if (const rules::Spell2024* mine = rules::Spell2024Of(spell)) {
    *own = true;
    *feet = mine->feet;
    return rules::OriginOf2024(mine->shape);
  }
  static const std::vector<std::string> shapes = GameTableColumn("spells", "TargetShape");
  static const std::vector<std::string> labels = GameTableColumn("spells", "Label");
  const size_t row = static_cast<size_t>(spell);
  const std::string shape = spell >= 0 && row < shapes.size() ? shapes[row] : "";
  const std::string label = spell >= 0 && row < labels.size() ? labels[row] : "";
  return rules::OriginOfNwn(shape, rules::ComesFromAbove(label));
}

struct Origin {
  float at[3] = {0, 0, 0};
  rules::AreaOrigin kind = rules::AreaOrigin::kCaster;
  bool own = false;
  bool lasting = false;  // #184: a lasting area's (rules::AreaIsLasting)
  const char* from = "its source";
  void* caster = nullptr;  // the creature behind it (told), when known
};

thread_local bool t_forced = false;  // ScopedAreaOrigin's
thread_local float t_forced_at[3] = {0, 0, 0};
thread_local rules::AreaOrigin t_forced_kind = rules::AreaOrigin::kCentre;
thread_local int t_forced_feet = 0;

// Where an effect's lines start: `origin_id` the object it comes from (the caster, an area of effect), `spell` its
// spells.2da row; ScopedAreaOrigin's spot when one is set. False when it can't be placed.
bool OriginOf(uint32_t origin_id, int spell, Origin* out) {
  void* object = GameObjectById(origin_id);
  if (!object) return false;
  const uint8_t type = Field<uint8_t>(object, ee::kGameObjectType);
  int feet = 0;
  out->kind = AreaKindOf(spell, &out->own, &feet);
  out->caster = type == ee::kObjectTypeCreature ? object : nullptr;
  float anchor[3] = {Field<float>(object, ee::kObjectPositionX), Field<float>(object, ee::kObjectPositionY),
                     Field<float>(object, ee::kObjectPositionZ)};
  void* eyes_of = out->caster;
  if (t_forced) {
    out->kind = t_forced_kind;
    feet = t_forced_feet;
    for (int k = 0; k < 3; ++k) anchor[k] = t_forced_at[k];
    out->from = "the burst's centre";
  } else if (type == ee::kObjectTypeAreaOfEffect) {
    // A lasting area (Entangle, Web, Grease, Cloudkill ...): by its spell's shape - from its creator for a cone or a
    // line, else from its own place (its centre, or the top over it).
    int area_spell = Field<int32_t>(object, ee::kAoeEffectSpellId);
    if (area_spell < 0) area_spell = spell;
    out->kind = AreaKindOf(area_spell, &out->own, &feet);
    void* creator = CreatureById(Field<uint32_t>(object, ee::kAoeCreator));
    out->caster = creator;
    if (rules::OriginAtCaster(out->kind) && creator && engine::AreaOf(creator) == engine::AreaOf(object)) {
      anchor[0] = Field<float>(creator, ee::kObjectPositionX);
      anchor[1] = Field<float>(creator, ee::kObjectPositionY);
      anchor[2] = Field<float>(creator, ee::kObjectPositionZ);
      eyes_of = creator;
      out->from = "its caster";
    } else {
      eyes_of = nullptr;
      out->from = out->kind == rules::AreaOrigin::kTop ? "the top of the area" : "the area's centre";
    }
  } else if (type == ee::kObjectTypeCreature) {
    out->from = "the caster";
    if (!rules::OriginAtCaster(out->kind)) {
      const float px = Field<float>(object, kSpellTargetX), py = Field<float>(object, kSpellTargetX + 4),
                  pz = Field<float>(object, kSpellTargetX + 8);
      if (!(px == 0.0f && py == 0.0f && pz == 0.0f)) {
        anchor[0] = px;
        anchor[1] = py;
        anchor[2] = pz;
        out->from = out->kind == rules::AreaOrigin::kTop ? "the top of the area" : "the spell's point";
      } else {
        out->kind = rules::AreaOrigin::kCaster;  // no point known: the caster, as before
      }
    }
  } else {
    out->kind = rules::AreaOrigin::kCentre;  // a trap, a door: its own place
  }
  const float eye = rules::EyeHeight(eyes_of ? Field<int32_t>(eyes_of, ee::kCreatureSize) : 3);
  const bool area_object = !t_forced && type == ee::kObjectTypeAreaOfEffect;
  out->lasting = rules::AreaIsLasting(area_object, area_object ? Field<int32_t>(object, ee::kAoeEffectSpellId) : spell);
  for (int k = 0; k < 3; ++k) out->at[k] = anchor[k];
  out->at[2] += rules::OriginHeight(out->kind, eye, feet);
  return true;
}

const char* OriginWords(rules::AreaOrigin kind) {
  switch (kind) {
    case rules::AreaOrigin::kCaster: return "cone/line from the caster";
    case rules::AreaOrigin::kCasterFace: return "cube from the caster";
    case rules::AreaOrigin::kCentre: return "sphere from its centre";
    case rules::AreaOrigin::kTop: return "from above";
    case rules::AreaOrigin::kCreature: return "emanation";
  }
  return "?";
}

}  // namespace

ScopedAreaOrigin::ScopedAreaOrigin(const float ground[3], rules::AreaOrigin kind, int feet) : outer_(t_forced) {
  for (int k = 0; k < 3; ++k) {
    outer_at_[k] = t_forced_at[k];
    t_forced_at[k] = ground[k];
  }
  outer_kind_ = static_cast<int>(t_forced_kind);
  outer_feet_ = t_forced_feet;
  t_forced = true;
  t_forced_kind = kind;
  t_forced_feet = feet;
}

ScopedAreaOrigin::~ScopedAreaOrigin() {
  t_forced = outer_;
  for (int k = 0; k < 3; ++k) t_forced_at[k] = outer_at_[k];
  t_forced_kind = static_cast<rules::AreaOrigin>(outer_kind_);
  t_forced_feet = outer_feet_;
}

bool SpellOriginOf(uint32_t origin_id, int spell, float at[3], rules::AreaOrigin* kind) {
  Origin origin;
  if (!OriginOf(origin_id, spell, &origin)) return false;
  for (int k = 0; k < 3; ++k) at[k] = origin.at[k];
  if (kind) *kind = origin.kind;
  return true;
}

namespace {

// #184 part 4: the placeables broken last frame leave every area's boxes and the kept covers (attacks, hiding and the
// cones count them no more), and the spells' lasting masks round them are re-measured.
void DropBroken() {
  if (g_breaking.empty()) return;
  std::vector<uint32_t> now;
  now.swap(g_breaking);
  if (g_gone.size() > 4096) g_gone.clear();
  for (uint32_t id : now) {
    g_gone.insert(id);
    for (auto& area : g_areas) {
      std::vector<Box>& boxes = area.second.boxes;
      const size_t before = boxes.size();
      boxes.erase(std::remove_if(boxes.begin(), boxes.end(), [id](const Box& b) { return b.id == id; }), boxes.end());
      if (boxes.size() == before) continue;
      static int logged = 0;
      if (logged < 30) {
        ++logged;
        Log("cover objects: %s (0x%08X) broke - its box dropped from the cover at once", ObjectName(id).c_str(), id);
      }
      SpellMaskObstacleGone(area.first, id);
    }
  }
  g_kept.clear();
}

}  // namespace

bool LeftOutOfArea(void* caster, int spell, uint32_t target_id) {
  if (!CoverObjectsOn() || !caster) return false;
  void* target = CreatureById(target_id);
  void* area = engine::AreaOf(caster);
  if (!target || target == caster || !area || engine::AreaOf(target) != area) return false;
  Origin origin;
  if (!OriginOf(IdOf(caster), spell, &origin)) return false;
  CoverPoint points[rules::kLosBodyPoints];
  std::string by;
  uint32_t by_id = ee::kObjectInvalid;
  const bool placeables = rules::AreaCountsPlaceables(origin.lasting, g_config.areas_fill_around);
  const rules::Cover cover =
      CoverFrom(area, IdOf(caster), target_id, origin.at, target, points, &by, &by_id, placeables);
  if (rules::AreaCoverEffectFor(cover, true, false) != rules::AreaCoverEffect::kLeftOut) return false;
  const uint32_t c = IdOf(caster);
  if (TellNow(4, c, target_id)) {
    if (LogSlotHere()) {
      Log("cover: 0x%08X behind Total Cover from spell %d's point of origin (%s, %s, at %.1f, %.1f, %.1f) - left out "
          "of the area: no save, no effect - %s", target_id, spell, OriginWords(origin.kind), origin.from,
          origin.at[0], origin.at[1], origin.at[2], by.c_str());
    }
    const std::string what = ByWords(target_id, by_id);
    TellPlayer(target_id, PlayerText("cover.area_you", {{"by", what}}));
    TellPlayer(c, PlayerText("cover.area_target", {{"target", NameOf(c, target_id)}, {"by", what}}));
  }
  return true;
}

bool LeftOutOfSpellGather(uint32_t caster_id, int spell, uint32_t target_id, const std::string& words) {
  if (!CoverObjectsOn()) return false;
  void* caster = GameObjectById(caster_id);
  void* target = CreatureById(target_id);
  void* area = caster ? engine::AreaOf(caster) : nullptr;
  if (!target || !area || engine::AreaOf(target) != area) return false;
  Origin origin;
  if (!OriginOf(caster_id, spell, &origin)) return false;
  CoverPoint points[rules::kLosBodyPoints];
  std::string by;
  uint32_t by_id = ee::kObjectInvalid;
  const bool placeables = rules::AreaCountsPlaceables(origin.lasting, g_config.areas_fill_around);
  const rules::Cover cover = CoverFrom(area, caster_id, target_id, origin.at, target, points, &by, &by_id, placeables);
  if (!rules::GatherSkips(true, target_id == caster_id, cover)) return false;
  if (TellNow(5, caster_id, target_id)) {
    if (LogSlotHere()) {
      Log("cover: 0x%08X left out of %s's area - Total Cover from its point of origin (%s; %s, %s, at %.1f, %.1f, "
          "%.1f): no save, no effect", target_id, words.c_str(), by.c_str(), OriginWords(origin.kind), origin.from,
          origin.at[0], origin.at[1], origin.at[2]);
    }
    const std::string what = ByWords(target_id, by_id);
    TellPlayer(target_id, PlayerText("cover.area_you", {{"by", what}}));
    if (CreatureById(caster_id)) {
      TellPlayer(caster_id, PlayerText("cover.area_target", {{"target", NameOf(caster_id, target_id)}, {"by", what}}));
    }
  }
  return true;
}

int SaveCoverBonus(void* creature, uint32_t versus, uint32_t script_self, int spell) {
  if (!CoverObjectsOn() || !creature || rules::SpellIgnoresCover(spell)) return 0;  // Sacred Flame
  void* area = engine::AreaOf(creature);
  const uint32_t origin_id = script_self != ee::kObjectInvalid ? script_self : versus;
  void* origin_object = GameObjectById(origin_id);
  if (!area || !origin_object || origin_object == creature || engine::AreaOf(origin_object) != area) return 0;
  Origin origin;
  if (!OriginOf(origin_id, spell, &origin)) return 0;
  CoverPoint points[rules::kLosBodyPoints];
  std::string by;
  uint32_t by_id = ee::kObjectInvalid;
  const bool placeables = rules::AreaCountsPlaceables(origin.lasting, g_config.areas_fill_around);
  const rules::Cover cover =
      CoverFrom(area, origin_id, IdOf(creature), origin.at, creature, points, &by, &by_id, placeables);
  if (rules::AreaCoverEffectFor(cover, origin.own, true) == rules::AreaCoverEffect::kNone) return 0;
  // #184 decision A: in an NWN area spell's gather a creature with Total Cover was left out - its +5 gone.
  const int bonus = rules::AreaSaveCoverBonus(cover, SpellGatherRunning(origin_id, spell));
  if (!bonus) return 0;
  const uint32_t t = IdOf(creature);
  if (TellNow(3, origin_id, t)) {
    if (LogSlotHere()) {
      Log("cover: 0x%08X has %s from %s (0x%08X, spell %d, %s, at %.1f, %.1f, %.1f): +%d to its Dexterity save - %s",
          t, CoverLogWords(cover), origin.from, origin_id, spell, OriginWords(origin.kind), origin.at[0],
          origin.at[1], origin.at[2], bonus, by.c_str());
    }
    const std::string degree = CoverWords(cover), plus = std::to_string(bonus), what = ByWords(t, by_id);
    TellPlayer(t, PlayerText("cover.save_you", {{"cover", degree}, {"bonus", plus}, {"by", what}}));
    void* caster = origin.caster ? origin.caster : CreatureById(versus);
    if (caster && caster != creature) {
      TellPlayer(IdOf(caster), PlayerText("cover.save_target", {{"target", NameOf(t, t)}, {"cover", degree},
                                                                {"bonus", plus}, {"by", what}}));
    }
  }
  return bonus;
}

void InstallCoverObjects() {
  g_clear_line = reinterpret_cast<ClearLineOfSightFn>(EngineExport(ee::kClearLineOfSight));
  g_placeable_by_id = reinterpret_cast<PlaceableByIdFn>(EngineExport(kGetPlaceableById));
  g_compute_height = reinterpret_cast<ComputeHeightFn>(EngineExport(ee::kComputeHeight));
  g_app_manager = reinterpret_cast<void**>(EngineExport(ee::kAppManager));
  if (!g_config.cover_objects) {
    Log("cover objects: off (cover_objects=0) - sight and cover are the engine's: walls and shut doors only");
    return;
  }
  std::ifstream file(DllDirectory() + L"\\data\\placeable_bounds.txt", std::ios::binary);
  int misses = 0;
  std::string line;
  while (file && std::getline(file, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    int row = -1;
    rules::ModelBounds bounds;
    if (rules::ParseBoundsLine(line, &row, &bounds)) {
      g_bounds[row] = bounds;
    } else if (line.rfind("# miss ", 0) == 0) {
      ++misses;
    }
  }
  g_table = !g_bounds.empty();
  // #166 step 3: the tile blockers' table (tools/data/tile_bounds.js), cover_tiles.
  if (g_config.cover_tiles) {
    std::ifstream tiles(DllDirectory() + L"\\data\\tile_bounds.txt", std::ios::binary);
    int rows = 0, bad = 0;
    std::string summary;
    while (tiles && std::getline(tiles, line)) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      std::string model;
      rules::ModelBounds bounds;
      if (rules::ParseTileBoundsLine(line, &model, &bounds)) {
        g_tile_bounds[model].push_back(bounds);
        ++rows;
      } else if (line.rfind("# rows ", 0) == 0) {
        summary = line.substr(2);
      } else if (!line.empty() && line[0] != '#') {
        ++bad;
      }
    }
    if (g_tile_bounds.empty()) {
      Log("cover objects: cover_tiles=1 but no data\\tile_bounds.txt (build.bat makes it from your game with "
          "tools\\data\\build_derived.js) - no tile blockers: the engine's walls only");
    } else {
      Log("cover objects: cover_tiles=1 - %d tile blockers for %zu tile models from data\\tile_bounds.txt (%s)%s: a "
          "column a tile's walkmesh draws only as a no-walk hole in the floor gets a box as tall as what stands on it",
          rows, g_tile_bounds.size(), summary.c_str(), bad ? " - some lines unread" : "");
    }
  } else {
    Log("cover objects: cover_tiles=0 - no tile blockers: a tile's columns block only where its walkmesh does");
  }
  // #184's house rule, once at launch: which areas fill in round the placeables.
  Log("cover objects: areas_fill_around=%d (a house rule) - %s", g_config.areas_fill_around ? 1 : 0,
      g_config.areas_fill_around
          ? "lasting areas (an area-of-effect object's; Entangle, Grease, Fog Cloud, Web, Cloudkill, Stinking Cloud, "
            "Incendiary Cloud as they appear) fill in round placeables: only walls and shut doors block their lines, "
            "their masks carry walls only; instant cones, lines and bursts keep the 2024 rule"
          : "every area's lines blocked by placeables too (the 2024 rule)");
  if (g_table && !AddServerTickListener(&DropBroken)) Log("cover objects: no server tick - a broken placeable's box stays up to 3 s");
  if (!g_table) {
    Log("cover objects: cover_objects=1 but no data\\placeable_bounds.txt (build.bat makes it from your game with "
        "tools\\data\\build_derived.js) - no cover from objects");
    return;
  }
  Log("cover objects: cover_objects=1 (%s) - %zu placeables.2da rows' bounds from data\\placeable_bounds.txt, %d rows "
      "with a model unread or nothing drawn (no cover from them); a line is blocked by the engine's sight (walls, shut doors) or a placeable's box %.1f m "
      "tall or more; cover from six body points (3-4 Half, 5 Three-Quarters, 6 Total)%s",
      g_config.mode == rules::RuleVariant::kFaithful ? "faithful" : "off: not the faithful rules", g_bounds.size(), misses,
      rules::kCoverMinHeight, g_placeable_by_id ? "" : " - NO GetPlaceableByGameObjectID: no boxes");
  // #201: a player's spell attack order at a creature with Total Cover refused before its slot is spent.
  if (g_config.mode == rules::RuleVariant::kFaithful && !AddSpellOrderGuard(&SpellAttackOrderGuard)) {
    Log("cover objects: no spell order guard - a spell attack at Total Cover is refused only as it's rolled");
  }
}
