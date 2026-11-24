#include "burning_objects.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <cmath>
#include <string>
#include <unordered_map>
#include <vector>

#include "creature.h"
#include "creature_update.h"
#include "data_serving.h"
#include "dice.h"
#include "ee_layout.h"
#include "effects.h"
#include "engine.h"
#include "game_clock.h"
#include "light_sources.h"
#include "log.h"
#include "rules/breaking.h"
#include "rules/burning.h"
#include "rules/cantrips.h"
#include "server_tick.h"
#include "spell_impact.h"

namespace {

// A placeable's fields (light_sources.cpp's): its appearance (placeables.2da row) and its plot flag.
constexpr size_t kPlaceableAppearance = 0x32c;  // uint16 ("Appearance")
constexpr size_t kObjectPlot = 0xfc;            // int32 (GetPlotFlag)
constexpr const char* kTagFlame = "n5s_objfire";

struct Fire {
  uint32_t object = 0;
  uint32_t flame = 0;   // the fire look: a flame placeable with its light
  bool plot = false;    // no damage: out after a minute
  int rounds = 0;       // its rounds burned so far
  uint64_t next = 0;    // game ms: its next 1d4
  int dealt = 0;        // Fire damage it took
  std::string name;
  std::string what;     // the spell that set it alight
};
std::unordered_map<uint32_t, Fire> g_fires;  // by object
bool g_sweep = false;    // a game started: a save's flames go at the first creature update
bool g_installed = false;
int g_logged = 0;

bool LogSlot() { return g_logged < 300 && ++g_logged; }

std::string Hex(uint32_t id) {
  char text[16];
  snprintf(text, sizeof text, "%x", id);
  return text;
}

std::string Cell(const std::vector<std::string>& column, size_t row) { return row < column.size() ? column[row] : ""; }

// #172's material and size, by the placeable's appearance (light_sources.cpp PlayBreaking's reading).
void MaterialOf(void* placeable, int* material, int* size) {
  static const std::vector<std::string> labels = GameTableColumn("placeables", "Label");
  static const std::vector<std::string> sounds = GameTableColumn("placeables", "SoundAppType");
  static const std::vector<std::string> armor = GameTableColumn("placeableobjsnds", "ArmorType");
  static const std::vector<std::string> destroyed = GameTableColumn("placeableobjsnds", "Destroyed");
  const size_t appearance = Field<uint16_t>(placeable, kPlaceableAppearance);
  const std::string sound_cell = Cell(sounds, appearance);
  const size_t sound = sound_cell.empty() || sound_cell == "****" ? armor.size()
                                                                  : static_cast<size_t>(atoi(sound_cell.c_str()));
  *material = rules::DebrisMaterialFor(Cell(armor, sound).c_str(), rules::IsGlassLabel(Cell(labels, appearance).c_str()));
  *size = rules::DebrisSizeFor(Cell(destroyed, sound).c_str());
}

// The fire look where the object stands: a flame placeable, its orange light; run as the object. n5b_flame: its id.
const char* const kFlameMake = R"nss(
object f = CreateObject(OBJECT_TYPE_PLACEABLE, "$FLAME", GetLocation(OBJECT_SELF), FALSE, "$TAG");
string r = "";
if (GetIsObjectValid(f)) {
  ApplyEffectToObject(DURATION_TYPE_PERMANENT, SupernaturalEffect(EffectVisualEffect(VFX_DUR_LIGHT_ORANGE_10)), f);
  r = ObjectToString(f);
}
ApplyEffectToObject(DURATION_TYPE_INSTANT, EffectVisualEffect(VFX_IMP_FLAME_M), OBJECT_SELF);
SetLocalString(OBJECT_SELF, "n5b_flame", r);
SetLocalString(OBJECT_SELF, "n5b_name", GetName(OBJECT_SELF));
)nss";

// A round's 1d4 Fire on the object (run as it): its hardness off while it lands, so the hazard's damage is the SRD's.
const char* const kBurn = R"nss(
int h = GetHardness(OBJECT_SELF);
if (h > 0) SetHardness(0, OBJECT_SELF);
ApplyEffectToObject(DURATION_TYPE_INSTANT, EffectLinkEffects(EffectDamage($AMOUNT, DAMAGE_TYPE_FIRE),
                    EffectVisualEffect(VFX_IMP_FLAME_S)), OBJECT_SELF);
if (h > 0 && GetIsObjectValid(OBJECT_SELF)) SetHardness(h, OBJECT_SELF);
)nss";

// The fire look gone (run as anything: the flame by its id).
const char* const kFlameGone = R"nss(
object f = StringToObject("$FLAME");
if (GetIsObjectValid(f) && GetTag(f) == "$TAG") {
  SetPlotFlag(f, FALSE);
  DestroyObject(f, $DELAY);
}
)nss";

// A save made while something burned keeps its flames, unbound: every one of the module goes.
const char* const kFlameSweep = R"nss(
int n = 0;
object f = GetObjectByTag("$TAG", n);
while (GetIsObjectValid(f)) {
  SetPlotFlag(f, FALSE);
  DestroyObject(f);
  n++;
  f = GetObjectByTag("$TAG", n);
}
)nss";

// The spell target location of `self`'s spell, as "x y z".
const char* const kSpellSpot = R"nss(
vector v = GetPositionFromLocation(GetSpellTargetLocation());
SetLocalString(OBJECT_SELF, "n5b_xyz", FloatToString(v.x, 0, 3) + " " + FloatToString(v.y, 0, 3) + " " +
               FloatToString(v.z, 0, 3));
)nss";

void Replace(std::string* text, const std::string& key, const std::string& value) {
  for (size_t at = text->find(key); at != std::string::npos; at = text->find(key, at + value.size())) {
    text->replace(at, key.size(), value);
  }
}

void FlameGone(uint32_t flame, float delay) {
  if (!flame || flame == ee::kObjectInvalid) return;
  std::string code = kFlameGone;
  Replace(&code, "$FLAME", Hex(flame));
  Replace(&code, "$TAG", kTagFlame);
  char seconds[16];
  snprintf(seconds, sizeof seconds, "%.1f", delay);
  Replace(&code, "$DELAY", seconds);
  RunScriptChunk(code.c_str(), flame);
}

void Out(const Fire& fire, const char* how, float delay) {
  FlameGone(fire.flame, delay);
  if (LogSlot()) {
    Log("burning: 0x%08X %s (%s's fire) - %s after %d round(s), %d Fire taken", fire.object, fire.name.c_str(),
        fire.what.c_str(), how, fire.rounds, fire.dealt);
  }
}

void Tick() {
  if (g_fires.empty()) return;
  const uint64_t now = GameMs();
  for (auto it = g_fires.begin(); it != g_fires.end();) {
    Fire& fire = it->second;
    void* object = GameObjectById(fire.object);
    if (!object || Field<int16_t>(object, ee::kObjectCurrentHitPoints) <= 0) {
      Out(fire, object ? "it burnt down" : "it's gone", 1.0f);  // its debris plays as the flame dies down
      it = g_fires.erase(it);
      continue;
    }
    if (now < fire.next) {
      ++it;
      continue;
    }
    fire.next += rules::kBurningRoundMs;
    if (fire.next < now) fire.next = now + rules::kBurningRoundMs;  // a long pause: no catching up
    ++fire.rounds;
    if (!fire.plot) {
      const int amount = RollEngineDice(1, rules::kBurningDie);
      std::string code = kBurn;
      Replace(&code, "$AMOUNT", std::to_string(amount));
      RunScriptChunk(code.c_str(), fire.object);
      fire.dealt += amount;
      if (LogSlot()) {
        Log("burning: 0x%08X %s burns - 1d4 = %d Fire (round %d; %d HP left)", fire.object, fire.name.c_str(), amount,
            fire.rounds, GameObjectById(fire.object) ? Field<int16_t>(GameObjectById(fire.object),
                                                                      ee::kObjectCurrentHitPoints)
                                                     : 0);
      }
    }
    if (rules::FireGoesOut(fire.plot, fire.rounds, false)) {
      Out(fire, "its minute is up (plot: it can't burn down)", 0.0f);
      it = g_fires.erase(it);
      continue;
    }
    ++it;
  }
}

void GameStarted() {
  g_fires.clear();
  g_sweep = true;
}

void SweepUpdate(void* creature) {
  if (!g_sweep || !creature) return;
  g_sweep = false;
  std::string code = kFlameSweep;
  Replace(&code, "$TAG", kTagFlame);
  RunScriptChunk(code.c_str(), Field<uint32_t>(creature, ee::kObjectId));
}

}  // namespace

void InstallBurningObjects() {
  if (g_installed) return;
  g_installed = true;
  const bool tick = AddServerTickListener(&Tick);
  const bool start = AddGameStartListener(&GameStarted) && AddCreatureUpdateListener(&SweepUpdate);
  Log("burning: %s - a spell's fire sets flammable objects burning (1d4 Fire a round, SRD 5.2.1's Burning hazard; a "
      "plot one out after %d rounds)%s",
      tick ? "on" : "SKIP (no server tick)", rules::kPlotFireRounds, start ? "" : " - a save's flames not swept");
}

int SpellFireAt(uint32_t caster, uint32_t object, const char* what) {
  void* placeable = GameObjectById(object);
  if (!placeable || Field<uint8_t>(placeable, ee::kGameObjectType) != ee::kObjectTypePlaceable) return 0;
  if (g_fires.count(object)) return 0;  // burning already
  const int lit = FirePlayAt(caster, object, rules::FirePlay::kLight, 0);
  int material = -1, size = 0;
  MaterialOf(placeable, &material, &size);
  const rules::SpellFire fire = rules::SpellFireOn(lit, rules::MaterialBurns(material));
  if (fire == rules::SpellFire::kLit) {
    if (LogSlot()) Log("burning: 0x%08X lit by %s (a light: its own flame, no burning)", object, what);
    return 1;
  }
  if (fire != rules::SpellFire::kBurning) {
    if (LogSlot() && lit < 0) {
      Log("burning: 0x%08X untouched by %s's fire - its material (%d) doesn't burn", object, what, material);
    }
    return 0;
  }
  std::string code = kFlameMake;
  Replace(&code, "$FLAME", size == 1 ? "plc_flamemedium" : "plc_flamesmall");
  Replace(&code, "$TAG", kTagFlame);
  CreatingFireLight(true);  // light_sources.cpp: the flame loads as a normal placeable - the client gets it, not useable
  RunScriptChunk(code.c_str(), object);
  CreatingFireLight(false);
  Fire burning;
  burning.object = object;
  burning.flame = static_cast<uint32_t>(strtoul(engine::GetLocalString(placeable, "n5b_flame").c_str(), nullptr, 16));
  burning.plot = Field<int32_t>(placeable, kObjectPlot) != 0;
  burning.next = GameMs() + rules::kBurningRoundMs;
  burning.name = engine::GetLocalString(placeable, "n5b_name");
  burning.what = what;
  if (g_fires.size() > 512) g_fires.clear();
  g_fires[object] = burning;
  if (LogSlot()) {
    Log("burning: 0x%08X %s catches fire from %s (material %d, %s) - 1d4 Fire a round%s; its flame 0x%08X", object,
        burning.name.c_str(), what, material, size == 1 ? "large" : "small",
        burning.plot ? ", none taken: plot, out after a minute" : " until it burns down", burning.flame);
  }
  return 2;
}

int DouseBurningObjects(uint32_t self, float half) {
  void* caster = CreatureById(self);
  if (g_fires.empty() || !caster) return 0;
  RunScriptChunk(kSpellSpot, self);
  float x = 0, y = 0, z = 0;
  if (sscanf_s(engine::GetLocalString(caster, "n5b_xyz").c_str(), "%f %f %f", &x, &y, &z) != 3) return 0;
  void* area = engine::AreaOf(caster);
  int out = 0;
  for (auto it = g_fires.begin(); it != g_fires.end();) {
    void* object = GameObjectById(it->first);
    const bool in = object && engine::AreaOf(object) == area &&
                    std::fabs(Field<float>(object, ee::kObjectPositionX) - x) <= half &&
                    std::fabs(Field<float>(object, ee::kObjectPositionY) - y) <= half;
    if (!in) {
      ++it;
      continue;
    }
    if (rules::FireGoesOut(it->second.plot, it->second.rounds, true)) {
      Out(it->second, "doused (Create Water's rain)", 0.0f);
      it = g_fires.erase(it);
      ++out;
      continue;
    }
    ++it;
  }
  return out;
}
