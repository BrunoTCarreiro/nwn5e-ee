// The look player: see anim_look_player.h. The timing and the script text are data::'s (src/data/anim_look, tested);
// this file loads the looks, remembers when each caster's cast began, and runs the chunks.

#include "anim_look_player.h"

#include <windows.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "anim_cast_clip.h"
#include "anim_sound_player.h"
#include "creature.h"
#include "creature_update.h"
#include "data/anim_look.h"
#include "data/anim_look_armed.h"
#include "data/anim_look_sound.h"
#include "ee_layout.h"
#include "effects.h"
#include "engine.h"
#include "game_clock.h"
#include "light_sources.h"
#include "log.h"
#include "spell_cast_listeners.h"
#include "spell_impact.h"

namespace {

constexpr int64_t kRepeatMs = 500;        // a caster that started a look this recently isn't started again (a replay's fake cast)
constexpr int64_t kCastMemoryMs = 15000;  // a cast start older than this isn't this impact's
constexpr float kAtLeast = 0.01f;         // a look that played answers more than 0 (0 = no look)

std::vector<data::SpellLook> g_looks;
std::unordered_map<int, size_t> g_by_row;              // spells.2da row -> g_looks
std::unordered_map<uint32_t, int64_t> g_cast_started;  // caster id -> game ms its look's cast began
std::unordered_map<uint32_t, int> g_cast_row;          // caster id -> the spells.2da row that cast's look is for
std::unordered_map<int, std::string> g_row_type;       // visualeffects row -> its Type_FD, "" not served (asked once)
std::unordered_map<int, int> g_twin;                   // a missile row FlightTwinRow doesn't know -> its twin (asked once)
bool g_installed = false;

int64_t Now() { return static_cast<int64_t>(GameMs()); }

// File helpers as anim_packs.cpp's (file-local there).
std::wstring DllDirectory() {
  HMODULE module = nullptr;
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                     reinterpret_cast<LPCWSTR>(&DllDirectory), &module);
  wchar_t path[MAX_PATH] = {};
  GetModuleFileNameW(module, path, MAX_PATH);
  std::wstring directory = path;
  return directory.substr(0, directory.find_last_of(L"\\/"));
}

std::string Narrow(const std::wstring& text) {
  std::string out;
  for (wchar_t c : text) out += c < 128 ? static_cast<char>(c) : '?';
  return out;
}

bool ReadFile(const std::wstring& path, std::string* text) {
  std::ifstream file(path.c_str(), std::ios::binary);
  if (!file) return false;
  std::stringstream buffer;
  buffer << file.rdbuf();
  *text = buffer.str();
  return true;
}

std::vector<std::wstring> LookFiles(const std::wstring& directory) {  // *.look, by the exact suffix (not spells.look.txt)
  std::vector<std::wstring> names;
  WIN32_FIND_DATAW found;
  HANDLE handle = FindFirstFileW((directory + L"\\*.look").c_str(), &found);
  if (handle == INVALID_HANDLE_VALUE) return names;
  do {
    const std::wstring name = found.cFileName;
    if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && name.size() > 5 &&
        _wcsicmp(name.c_str() + name.size() - 5, L".look") == 0) {
      names.push_back(name);
    }
  } while (FindNextFileW(handle, &found));
  FindClose(handle);
  std::sort(names.begin(), names.end());
  return names;
}

uint64_t WriteTime(const std::wstring& path) {
  WIN32_FILE_ATTRIBUTE_DATA data;
  if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) return 0;
  return (static_cast<uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;
}

// The looks, by name: the shipped ones, then the bench's over them; within a folder the newest file with a name wins.
void ReadLooks() {
  std::map<std::string, data::SpellLook> by_name;
  for (const std::wstring& directory : {DllDirectory() + L"\\data\\looks", DllDirectory() + L"\\spellbench\\looks"}) {
    std::map<std::string, uint64_t> newest;
    for (const std::wstring& file : LookFiles(directory)) {
      std::string text, error;
      data::SpellLook look;
      if (!ReadFile(directory + L"\\" + file, &text) || !data::ReadSpellLook(text, &look, &error)) {
        Log("look: SKIP %s: %s", Narrow(file).c_str(), error.c_str());
        continue;
      }
      const uint64_t written = WriteTime(directory + L"\\" + file);
      const auto seen = newest.find(look.name);
      if (seen != newest.end() && seen->second > written) continue;
      newest[look.name] = written;
      by_name[look.name] = look;
    }
  }
  g_looks.clear();
  g_by_row.clear();
  std::string names;
  for (const auto& named : by_name) {
    g_looks.push_back(named.second);
    names += (names.empty() ? "" : ", ") + named.first;
    for (int row : named.second.rows) {
      const auto taken = g_by_row.find(row);
      if (taken != g_by_row.end()) {
        Log("look: row %d is in both %s and %s - %s plays", row, g_looks[taken->second].name.c_str(),
            named.first.c_str(), named.first.c_str());
      }
      g_by_row[row] = g_looks.size() - 1;
    }
  }
  Log("look: %d spell looks loaded (%s)", static_cast<int>(g_looks.size()), names.empty() ? "none" : names.c_str());
}

const data::SpellLook* LookFor(int row) {
  const auto found = g_by_row.find(row);
  return found == g_by_row.end() ? nullptr : &g_looks[found->second];
}

void LookCastBroadcast(void* creature, uint32_t spell) {
  const data::SpellLook* look = LookFor(static_cast<int>(spell));
  if (!look || !creature) return;
  const uint32_t id = Field<uint32_t>(creature, ee::kObjectId);
  const auto started = g_cast_started.find(id);
  if (started != g_cast_started.end() && Now() - started->second < kRepeatMs) return;
  StartLookCast(id, *look, static_cast<int>(spell));
}

// The object a chunk ran as, to read back what it set: a creature, else any object - a leap leaves a placeable or a door
// Chromatic Orb hit as it does a creature (the review, 2026-11-28: read through CreatureById alone, its flight was lost).
void* RunnerById(uint32_t id) {
  void* creature = CreatureById(id);
  return creature ? creature : GameObjectById(id);
}

// The metres from caster to target, through the script (GetDistanceBetween); -1 when the chunk can't run.
float Metres(uint32_t caster, uint32_t target) {
  if (RunScriptChunk(data::LookDistanceScript(target).c_str(), caster) == -1) return -1.0f;
  void* object = RunnerById(caster);
  return object ? static_cast<float>(atof(engine::GetLocalString(object, "n5look_d").c_str())) : 0.0f;
}

// Where the caster and the target stand, through the script (any target, as Metres); false when it can't tell.
bool Places(uint32_t caster, uint32_t target, data::FlightPoint* at, data::FlightPoint* to) {
  if (RunScriptChunk(data::LookPlacesScript(target).c_str(), caster) == -1) return false;
  void* object = RunnerById(caster);
  return object && data::ReadPlaces(engine::GetLocalString(object, "n5look_p"), at, to);
}

// Whether the game serves visualeffects `row` (asked once, through the script, as `self`; logged when it doesn't) -
// and, for a look's beam, serves it as one (Type_FD B: EffectBeam of any other row shows nothing).
bool RowServed(uint32_t self, int row, bool beam = false) {
  if (row <= 0) return true;
  auto known = g_row_type.find(row);
  if (known == g_row_type.end()) {
    void* object = RunnerById(self);
    if (!object || RunScriptChunk(data::LookRowCheckScript(row).c_str(), self) == -1) return true;  // can't tell
    known = g_row_type.emplace(row, engine::GetLocalString(object, "n5look_row")).first;
    if (known->second.empty()) {
      Log("look: visualeffects row %d isn't served by this install - nothing shows for it (the orb rows need the game "
          "session's looks row server)", row);
    } else if (beam && known->second != "B") {
      Log("look: visualeffects row %d isn't a beam (Type_FD %s) - no beam shows for it", row, known->second.c_str());
    }
  }
  return !known->second.empty() && (!beam || known->second == "B");
}

}  // namespace

std::string LookRowsMissing(uint32_t self, const data::SpellLook& look, int row) {
  const data::LookParts& parts = data::LookPartsFor(look, row);
  std::string missing;
  for (int r : {parts.cast_vfx, parts.missile, parts.hit}) {
    if (!RowServed(self, r)) missing += (missing.empty() ? "" : ", ") + std::to_string(r);
  }
  if (!RowServed(self, parts.beam, true)) missing += (missing.empty() ? "" : ", ") + std::to_string(parts.beam);
  return missing;
}

void StartLookCast(uint32_t caster, const data::SpellLook& look, int row) {
  const int64_t now = Now();
  if (g_cast_started.size() > 64) {  // forget casts long past
    for (auto it = g_cast_started.begin(); it != g_cast_started.end();) {
      if (now - it->second > kCastMemoryMs) g_cast_row.erase(it->first);
      it = now - it->second > kCastMemoryMs ? g_cast_started.erase(it) : std::next(it);
    }
  }
  g_cast_started[caster] = now;
  g_cast_row[caster] = row;
  void* creature = CreatureById(caster);
  // The conjure's own clip and the cast's, swapped as one for the whole cast (at least the conjure and a moment); a
  // still look (Animation None, AS-11): the conjure and the cast each swapped for the game's idle.
  std::vector<CastClipSwap> swaps;
  for (const auto& [base, clip] : data::LookClipSwaps(look)) swaps.push_back({base, clip});
  if (creature && !swaps.empty()) RequestCastClips(creature, swaps, std::max(look.clip_seconds, look.rule_at + 0.5f));
  const std::string code = data::LookCastScript(data::LookPartsFor(look, row));
  if (!code.empty()) RunScriptChunk(code.c_str(), caster);
  PlayLookSounds(data::LookCastCues(data::LookPartsFor(look, row), caster));  // its sounds with effects
  Log("look: 0x%08X %s row %d: the cast begins (clip %s)", caster, look.name.c_str(), row,
      look.clip.empty() ? "none" : look.clip.c_str());
}

namespace {

constexpr uint32_t kObjectInvalid = 0x7F000000;

// Seconds since `caster`'s cast began, as the rule runs now (the look's rule_at when no cast was seen: *seen false).
float SinceCast(uint32_t caster, const data::SpellLook& look, bool* seen) {
  const auto started = g_cast_started.find(caster);
  *seen = started != g_cast_started.end() && Now() - started->second < kCastMemoryMs;
  return *seen ? static_cast<float>(Now() - started->second) / 1000.0f : look.rule_at;
}

// The flight twin missile `row` flies on (0: none - the game's MIRV): FlightTwinRow's table, else by its projectile row
// asked of the game once (a bench copy of a missile, its sound changed - the final review, 2026-11-11).
int TwinFor(uint32_t self, int row) {
  if (row <= 0) return 0;
  if (const int twin = data::FlightTwinRow(row)) return twin;
  const auto known = g_twin.find(row);
  if (known != g_twin.end()) return known->second;
  void* object = RunnerById(self);
  if (!object || RunScriptChunk(data::LookProgfxScript(row).c_str(), self) == -1) return 0;  // can't tell: the MIRV
  const int twin = data::FlightTwinForProgfx(atoi(engine::GetLocalString(object, "n5look_pfx").c_str()));
  g_twin[row] = twin;
  return twin;
}

// Flies `parts`' missile on `twin` from the launch point (the caster standing at `at`) to `to`, as dart `dart` of
// `darts` - it leaves FlightStart(dart) after the release, with the missile row's own flight sound. *timing becomes
// the flight's; *note says what flew.
void Fly(uint32_t caster, const data::SpellLook& look, const data::LookParts& parts, int twin, float since,
         data::FlightPoint at, data::FlightPoint to, int dart, int darts, data::LookTiming* timing, std::string* note) {
  const data::FlightPoint from = data::LaunchPoint(at, to, parts.launch);
  const std::vector<data::FlightSegment> segments = data::FlightSegments(parts.flight, from, to, dart, darts);
  *timing = data::LookFlightTiming(look, since, data::FlightSeconds(segments));
  const float shift = data::FlightStart(parts.flight, dart);
  timing->release_in += shift;
  timing->hit_in += shift;
  const int result =
      RunWholeScript(data::FlightScript(segments, from, twin, timing->release_in, parts.missile).c_str(), caster);
  char text[96];
  snprintf(text, sizeof text, ", flies %s (%.2f s)%s", data::FlightKindName(parts.flight.kind),
           data::FlightSeconds(segments), result == 0 ? "" : " - the flight script failed");
  *note = text;
}

// Dart `dart` of `darts` to `target`: a missile with a flight twin flies the look's flight (piece 2a) from the launch
// point to the target's chest, any other the game's MIRV (the hit script fires it), and a beam (#186) appears from the
// caster to the target (the hit script's); then its hit or, a miss, its fizzle (owner, 2026-11-10: "A") or the beam
// past the target, with their sounds. A later one leaves data::LookShotStart(dart) after the first, and only the first
// carries the release's sounds. Returns its timing; *note says how it flew.
data::LookTiming PlayDart(uint32_t caster, uint32_t target, const data::SpellLook& look, const data::LookParts& parts,
                          float since, float metres, int dart, int darts, bool hits, std::string* note) {
  data::LookParts own = parts;
  if (dart > 0) {
    own.sounds.erase(std::remove_if(own.sounds.begin(), own.sounds.end(),
                                    [](const data::LookSound& s) { return s.anchor == data::LookAnchor::kRelease; }),
                     own.sounds.end());
  }
  data::LookTiming timing = data::LookHitTiming(look, own, since, metres);
  note->clear();
  const int twin = TwinFor(caster, own.missile);
  data::FlightPoint at, to;
  bool flown = false;
  if (twin && Places(caster, target, &at, &to)) {
    to.z += 1.0f;  // the chest
    Fly(caster, look, own, twin, since, at, to, dart, darts, &timing, note);
    flown = true;
  } else {
    if (twin) *note = " - where they stand isn't known: the game's own missile instead";
    if (own.beam) {
      char text[64];
      snprintf(text, sizeof text, ", a beam from the %s held %.2f s", own.beam_from.c_str(), own.beam_for);
      *note = text;
    }
    const float shift = data::LookShotStart(own, dart);  // beams apart; MIRV darts staggered as the flight's would be
    timing.release_in += shift;
    timing.hit_in += shift;
  }
  // The flight carries the missile when it ran (no MIRV on top); else the hit script fires the game's.
  const data::LookParts shown = flown ? data::LookFlown(own) : own;
  if (hits) {
    RunScriptChunk(data::LookHitScript(shown, target, timing).c_str(), caster);
    PlayLookSounds(data::LookHitCues(own, caster, target, timing));
  } else {
    RunScriptChunk(data::LookMissScript(shown, target, timing).c_str(), caster);
    PlayLookSounds(data::LookMissCues(own, caster, timing));
  }
  return timing;
}

// The missile's flight to `target` and, a hit, its hit; a miss fizzles there.
float PlayLookArrival(uint32_t caster, uint32_t target, const data::SpellLook& look, int row, bool hits) {
  bool seen = false;
  const float since = SinceCast(caster, look, &seen);
  const data::LookParts& parts = data::LookPartsFor(look, row);
  const float metres = Metres(caster, target);
  if (metres < 0.0f) {
    Log("look: 0x%08X %s row %d: the script bridge isn't there - nothing played", caster, look.name.c_str(), row);
    return 0.0f;
  }
  LookRowsMissing(caster, look, row);  // logs, once per row, what this install doesn't serve
  std::string flight;
  const data::LookTiming timing = PlayDart(caster, target, look, parts, since, metres, 0, 1, hits, &flight);
  Log("look: 0x%08X %s row %d: the rule ran %.2f s after the cast began%s (the look expects %.2f); the %s leaves "
      "in %.2f s%s and %s in %.2f s (%.1f m)%s",
      caster, look.name.c_str(), row, since, seen ? "" : " (no cast seen: assumed)", look.rule_at,
      parts.beam ? "beam" : "missile", timing.release_in, flight.c_str(),
      hits ? "lands" : parts.beam ? "misses - past the target -" : "misses - fizzles at the target -", timing.hit_in, metres,
      timing.late ? " - late" : "");
  return std::max(kAtLeast, timing.hit_in);
}

// Chromatic Orb's leap is another orb (owner, 2026-11-28: "the leat should be another orb, not a beam"): the row's own
// missile and flight (or its beam) from the creature hit to `to` - a dart run as that creature, with the leap's parts
// (data::LookLeapParts: no release sounds) - leaving leap_after after the hit it follows (`after` seconds from now);
// then its hit there or, a miss, its fizzle.
float PlayLeapArrival(uint32_t from, uint32_t to, const data::SpellLook& look, int row, float after, bool hits) {
  const float metres = Metres(from, to);
  if (metres < 0.0f) {
    Log("look: 0x%08X %s row %d: the script bridge isn't there - no leap played", from, look.name.c_str(), row);
    return 0.0f;
  }
  const data::LookParts leap = data::LookLeapParts(data::LookPartsFor(look, row));
  std::string flight;
  const data::LookTiming timing =
      PlayDart(from, to, look, leap, data::LookLeapSince(look, after), metres, 0, 1, hits, &flight);
  Log("look: 0x%08X %s row %d leaps to 0x%08X: the %s leaves in %.2f s%s and %s in %.2f s (%.1f m)", from,
      look.name.c_str(), row, to, leap.beam ? "beam" : leap.missile ? "orb" : "hit", timing.release_in, flight.c_str(),
      hits ? "lands" : "misses", timing.hit_in, metres);
  return std::max(kAtLeast, timing.hit_in);
}

}  // namespace

float PlayLookHit(uint32_t caster, uint32_t target, const data::SpellLook& look, int row) {
  return PlayLookArrival(caster, target, look, row, true);
}

float PlayLookMiss(uint32_t caster, uint32_t target, const data::SpellLook& look, int row) {
  return PlayLookArrival(caster, target, look, row, false);
}

float PlayLookLeap(uint32_t from, uint32_t to, const data::SpellLook& look, int row, float after) {
  return PlayLeapArrival(from, to, look, row, after, true);
}

float PlayLookLeapMiss(uint32_t from, uint32_t to, const data::SpellLook& look, int row, float after) {
  return PlayLeapArrival(from, to, look, row, after, false);
}

std::vector<float> PlayLookBeams(uint32_t caster, const std::vector<LookShot>& shots, const data::SpellLook& look,
                                 int row) {
  std::vector<float> arrivals;
  bool seen = false;
  const float since = SinceCast(caster, look, &seen);
  const data::LookParts& parts = data::LookPartsFor(look, row);
  const int count = static_cast<int>(shots.size());
  std::string lands, flight;
  for (int i = 0; i < count; ++i) {
    const float metres = Metres(caster, shots[i].target);
    if (metres < 0.0f) {
      Log("look: 0x%08X %s row %d: the script bridge isn't there - no %s played", caster, look.name.c_str(), row,
          parts.beam ? "beams" : "darts");
      return {};
    }
    if (i == 0) LookRowsMissing(caster, look, row);
    const data::LookTiming t = PlayDart(caster, shots[i].target, look, parts, since, metres, i, count, shots[i].hits, &flight);
    arrivals.push_back(std::max(kAtLeast, t.hit_in));
    char text[64];
    snprintf(text, sizeof text, "%s0x%08X%s in %.2f s", i ? ", " : "", shots[i].target, shots[i].hits ? "" : " (a miss)",
             t.hit_in);
    lands += text;
  }
  if (count) {
    Log("look: 0x%08X %s row %d: %d %s%s land on %s", caster, look.name.c_str(), row, count, parts.beam ? "beams" : "darts",
        flight.c_str(), lands.c_str());
  }
  return arrivals;
}

std::vector<float> PlayLookDarts(uint32_t caster, const std::vector<uint32_t>& targets, const data::SpellLook& look,
                                 int row) {
  std::vector<LookShot> shots;
  for (uint32_t target : targets) shots.push_back({target, true});
  return PlayLookBeams(caster, shots, look, row);
}

float PlayLookAt(uint32_t caster, data::FlightPoint point, const data::SpellLook& look, int row) {
  bool seen = false;
  const float since = SinceCast(caster, look, &seen);
  const data::LookParts& parts = data::LookPartsFor(look, row);
  data::FlightPoint at, same;
  if (!Places(caster, caster, &at, &same)) {
    Log("look: 0x%08X %s row %d: the script bridge isn't there - nothing played", caster, look.name.c_str(), row);
    return 0.0f;
  }
  LookRowsMissing(caster, look, row);
  const float metres = std::sqrt((point.x - at.x) * (point.x - at.x) + (point.y - at.y) * (point.y - at.y) +
                                 (point.z - at.z) * (point.z - at.z));
  data::LookTiming timing = data::LookHitTiming(look, parts, since, metres);
  std::string flight;
  if (const int twin = TwinFor(caster, parts.missile)) {
    Fly(caster, look, parts, twin, since, at, point, 0, 1, &timing, &flight);
  } else if (parts.missile) {
    flight = " - the game's own missile flies only to a creature: none shows";
  } else if (parts.beam) {
    flight = " - a beam goes only to a creature or an object: none shows";
  }
  data::LookParts released = parts;  // the release's plain sounds at the caster; there's no creature to fire at
  released.missile = released.beam = 0;
  RunScriptChunk(data::LookMissScript(released, kObjectInvalid, timing).c_str(), caster);
  std::vector<data::FlightLandingSound> landing;
  for (const data::LookSound& s : parts.sounds) {
    if (s.anchor == data::LookAnchor::kHit && !data::SoundHasEffects(s)) landing.push_back({s.at, s.resref});
  }
  const int result = RunWholeScript(data::FlightLandingScript(point, parts.hit, landing, timing.hit_in).c_str(), caster);
  PlayLookSounds(data::LookPointCues(parts, caster, point, timing));
  Log("look: 0x%08X %s row %d: to the point (%.1f, %.1f, %.1f), %.1f m: the missile leaves in %.2f s%s and lands in "
      "%.2f s%s%s",
      caster, look.name.c_str(), row, point.x, point.y, point.z, metres, timing.release_in, flight.c_str(),
      timing.hit_in, timing.late ? " - late" : "", result == 0 ? "" : " - the landing script failed");
  return std::max(kAtLeast, timing.hit_in);
}

float PlaySpellLook(uint32_t caster, uint32_t target, int row) {
  const data::SpellLook* look = LookFor(row);
  return look ? PlayLookHit(caster, target, *look, row) : 0.0f;
}

float PlaySpellLookLeap(uint32_t from, uint32_t to, int row, float after) {
  const data::SpellLook* look = LookFor(row);
  return look ? PlayLookLeap(from, to, *look, row, after) : 0.0f;
}

float PlaySpellLookMiss(uint32_t caster, uint32_t target, int row) {
  const data::SpellLook* look = LookFor(row);
  return look ? PlayLookMiss(caster, target, *look, row) : 0.0f;
}

float PlaySpellLookLeapMiss(uint32_t from, uint32_t to, int row, float after) {
  const data::SpellLook* look = LookFor(row);
  return look ? PlayLookLeapMiss(from, to, *look, row, after) : 0.0f;
}

std::vector<float> PlaySpellLookDarts(uint32_t caster, const std::vector<uint32_t>& targets, int row) {
  const data::SpellLook* look = LookFor(row);
  return look ? PlayLookDarts(caster, targets, *look, row) : std::vector<float>();
}

std::vector<float> PlaySpellLookBeams(uint32_t caster, const std::vector<LookShot>& shots, int row) {
  const data::SpellLook* look = LookFor(row);
  return look ? PlayLookBeams(caster, shots, *look, row) : std::vector<float>();
}

bool SpellLookFlies(int row) {
  const data::SpellLook* look = LookFor(row);
  return look && data::LookFlies(*look, row);
}

float PlaySpellLookAt(uint32_t caster, float x, float y, float z, int row) {
  const data::SpellLook* look = LookFor(row);
  return look ? PlayLookAt(caster, {x, y, z}, *look, row) : 0.0f;
}

// --- #162: an armed smite's look --------------------------------------------------------------------------------------
namespace {
struct ArmedNow {
  int row = 0;
  data::ArmedLook look;
  uint64_t next = 0;  // when its glow is put on again
};
std::unordered_map<uint32_t, ArmedNow> g_armed;  // by creature, the engine's thread only

// The creature update: an armed creature's glow put on again (it lasts data::kArmedGlowSeconds) - a weapon swapped in
// the meantime gets it.
void ArmedUpdate(void* creature) {
  if (g_armed.empty() || !creature) return;
  const uint32_t id = Field<uint32_t>(creature, ee::kObjectId);
  const auto it = g_armed.find(id);
  if (it == g_armed.end()) return;
  const uint64_t now = GetTickCount64();
  if (now < it->second.next) return;
  it->second.next = now + data::kArmedRefreshMs;
  const std::string code = data::ArmedRefreshScript(it->second.look);
  if (!code.empty() && RunScriptChunk(code.c_str(), id) == -1) Log("look: 0x%08X the armed glow's refresh didn't run", id);
}

// A game started (a new one, or a save loaded): no creature is armed any more, so none is renewed - an id kept from the
// last game would put a glow on whichever creature has it now (the player is 0x7FFFFFFF in every game). The rules' first
// update after a load still sends armed = false, and that takes off a glow the save kept.
void ArmedGameStarted() { g_armed.clear(); }
}  // namespace

void PlaySpellLookArmed(void* creature, int spell_row, bool armed) {
  if (!creature) return;
  const uint32_t id = Field<uint32_t>(creature, ee::kObjectId);
  const data::ArmedLook look = data::ArmedLookOf(spell_row);
  if (look.flash < 0 && look.glow < 0) return;
  if (armed) {
    // #162 1A: the row's look from the Spell & Attack Bench, when it has one - on the caster (nothing flies to oneself);
    // only its hit when this caster's cast of that look already began (a cast that ran was broadcast: LookCastBroadcast).
    const data::SpellLook* own = LookFor(spell_row);
    const auto started = g_cast_started.find(id);
    const auto cast_row = g_cast_row.find(id);
    const bool begun = own && started != g_cast_started.end() && Now() - started->second < kCastMemoryMs &&
                       cast_row != g_cast_row.end() && cast_row->second == spell_row;
    // A still look (the Animation card's None; owner, AS-11): no gesture - its effects, sounds and hit only.
    const data::ArmedPlay play = data::ArmedPlayOf(own != nullptr, begun, own && data::LookStill(*own));
    const data::SpellLook on = own ? data::LookOnCaster(*own) : data::SpellLook();
    if (play.cast) StartLookCast(id, on, spell_row);  // before the gesture: its fake cast's broadcast then finds it begun
    const bool ran = RunScriptChunk(data::ArmedArmScript(look, play, spell_row).c_str(), id) != -1;
    if (play.hit) PlayLookHit(id, id, on, spell_row);
    g_armed[id] = {spell_row, look, GetTickCount64() + data::kArmedRefreshMs};
    if (own) {
      Log("look: 0x%08X spell %d armed - its look %s on the caster (%s), glow %d%s", id, spell_row, own->name.c_str(),
          play.gesture ? "its cast, the gesture when idle, its hit"
          : play.cast  ? "its cast's effects and its hit, no gesture: no animation"
                       : "its hit: the cast already began it",
          look.glow,
          ran ? "" : " (its script didn't run)");
    } else {
      Log("look: 0x%08X spell %d armed - flash %d, glow %d%s", id, spell_row, look.flash, look.glow, ran ? "" : " (its script didn't run)");
    }
  } else {
    g_armed.erase(id);
    const bool ran = RunScriptChunk(data::ArmedOffScript().c_str(), id) != -1;
    Log("look: 0x%08X spell %d no longer armed - its glow off%s", id, spell_row, ran ? "" : " (its script didn't run)");
  }
}

void InstallLookPlayer() {
  if (g_installed) return;
  g_installed = true;
  ReadLooks();
  if (!g_looks.empty()) AddSpellCastListener(&LookCastBroadcast);  // logs itself when it can't
  if (!AddCreatureUpdateListener(&ArmedUpdate)) Log("look: SKIP the armed smites' glow refresh (no creature update listener)");  // #162
  if (!AddGameStartListener(&ArmedGameStarted)) Log("look: SKIP clearing the armed smites at a game start (no game start listener)");
}
