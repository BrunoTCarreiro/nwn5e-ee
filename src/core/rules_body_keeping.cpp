// #39 level 3 (owner, 2026-11-24: "Spirit guardians: A by default, B should be toggleable in the options. Revivify:
// B"; on the corpse investigation, "C2: always, 40 max for now / go with your recs for the rest"): the body-keeping,
// built ahead of level 3's build 6 so an ordinary NPC's body stays where Revivify can reach it within its minute
// (rules/body_keeping.h; Animate Dead and Speak with Dead come with build 6). Faithful spellcasting only: NWN mode keeps
// NWN's decay.
//
// The engine (EE 89.8193.37-17; D = read in nwmain.exe - the investigation's reads, checked again for this build):
// - CNWSEffectListHandler::OnApplyDeath runs the creature's OnDeath inside it (CNWSObject::RunEventScript 10,
//   0x42AD5C), then for an NPC that isn't Lootable (+0x4E8) and didn't die spectacularly queues its decay: event 11 on
//   the AI master, DecayTime (+0x4EC, ms) later (0x42B43B-0x42B447). A Lootable one gets its bag at once (SpawnBodyBag,
//   0x42B451) and no decay. A spectacular death (EffectDeath's integer 0, or +0x771 == 15; 0x42ACD7-0x42AD19): gore and
//   event 11 3 s later. A damage kill applies the same death effect, spectacular past half the HP maximum and -10 HP
//   (CNWSEffectListHandler::OnApplyDamage 0x429640-0x4296AA). It makes that effect only once the creature is dead
//   (CNWSObject::GetDead 0x429607), and an NPC is dead at 0 HP or less (GetDead 0x4953B0): a damage kill reaches
//   OnApplyDeath dead already. OnApplyDeath itself has no "dead already" test (it leaves at +0xFC or an immortal).
// - Event 11 (CNWSCreature::EventHandler 0x38F06D-0x38F0FC): a destroyable (+0xF0) NPC - with SpawnBodyBag first when
//   dead and not Lootable - leaves its area and is deleted, living or dead. Not destroyable: nothing.
// - CServerAIMaster::AddEventDeltaTime adds its delay with CWorldTimer::AddWorldTimes, which refuses a time of day of a
//   game day or more (0x596B46-0x596B51, the day's milliseconds at +0x30): no event is queued (0x557183). So the
//   investigation's "far decay, days away" can't be: a DecayTime stretched past a game day queues no decay at all.
//   That is what's wanted - a revived creature with a decay event still waiting would be deleted by it.
// - CNWSObject::SpawnBodyBag (0x49C170): a body with nothing droppable (GetItemCount(1): droppable items and gold)
//   gets no bag; else a new placeable of its BodyBag row (GetBodyBagAppearance; a Lootable body's is the invisible
//   157), named "Remains" (40108), takes them (AcquireItemsFromObject) and is put where the body lies 1 s later
//   (event 17). A non-Lootable body keeps no link to its bag.
// - SetIsDestroyable writes +0xF0 / +0xF4 / +0xF8 (0x542179, 0x542219, 0x542228). Selectable when dead (+0xF8) and
//   Lootable go to every client in a creature's update (CNWSMessage::ComputeUpdateRequired 0x4CACB2,
//   WriteGameObjUpdate_UpdateObject 0x4EDA17): set after a death, the clients see it.
// - Raiseable (+0xF4): CNWSCreatureStats::ReadStatsFromGff reads IsRaiseable with 1 for its default (0x410063-0x410082),
//   so a blueprint's creature can be raised unless its module says no; OnApplyResurrection checks it (0x430E6F).
// - DestroyObject queues the same event 11 at its delay (0x51610C).
//
// nwn5e:
// - A death: an NPC the engine would decay (not a player character or an associate, destroyable, not Lootable, not a
//   gory death, its DecayTime under a game day) has its DecayTime stretched past a game day for the engine's call, put
//   back after it: no decay is queued. 0.99.155 (KB-1: "Body disappears. Loot is correct"): any kill, a weapon's or a
//   spell's too - "dead already" kept every damage kill out before. A second death on a body nwn5e keeps (not a gory
//   one): its decay put off again and the body still kept as it was. After the call, dead, still destroyable and not
//   Lootable, its OnDeath having changed none of its flags: kept (the local n5kb_kept finds it after a load), and selectable when dead for
//   Revivify's minute. An OnDeath that changed its flags (keeping it for a story, or SetIsDestroyable(TRUE, ...) of its
//   own): the engine's decay queued as the engine would have - the module's. Made Lootable: the engine's bag, as ever.
//   An OnDeath that destroys the body: its DestroyObject takes it (and makes its bag), as it would have.
// - Its bag at its death + DecayTime (game time): SpawnBodyBag - the Remains as always, the body beside it. Its
//   droppable items (slot and id) and gold are noted on it first, for a revival.
// - Revived (Revivify, or any raising): what's left of its belongings in its bag goes back to it - each noted item
//   still in the bag (the equipped ones equipped again) and the bag's gold. What a player took stays taken; a container
//   stays in the bag. Then it's an ordinary creature again: its flags back, the locals gone.
// - Let go each second: every kept body in an area no player character is in - the engine's event 11 at once, its bag
//   already made (SpawnBodyBag finds nothing droppable: no second bag). While no player character is in any area
//   (between areas, a load), nothing is done: the left area's bodies go once its player has landed elsewhere. 40 an area at most (C2): a 41st lets the area's
//   oldest go the same way. After a load, once a player character is in an area, every area's marked bodies are found
//   again; those in areas no player is in go.
// `!bodies`: the kept bodies here; with [debug] test_commands, `!bodies cap <n>` a lower cap for this session.

#include <windows.h>

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "chat.h"
#include "config.h"
#include "creature.h"
#include "ee_layout.h"
#include "effects.h"
#include "engine.h"
#include "game_clock.h"
#include "hooks.h"
#include "kept_bodies.h"
#include "log.h"
#include "player_text.h"
#include "rules/body_keeping.h"
#include "rules/spells2024.h"  // kRevivifySeconds
#include "script_hooks.h"
#include "server_tick.h"
#include "spell_impact.h"  // AddGameStartListener

namespace {

// The creature's fields (D, above).
constexpr size_t kDestroyable = 0xf0;     // int32: SetIsDestroyable's bDestroyable
constexpr size_t kRaiseable = 0xf4;       // int32: bRaiseable
constexpr size_t kSelectableDead = 0xf8;  // int32: bSelectableWhenDead
constexpr size_t kLootable = 0x4e8;       // int32: "Leaves Lootable Corpse"
constexpr size_t kDecayTime = 0x4ec;      // uint32 ms: "Corpse Decay Time" (5000 at least from a blueprint)
constexpr size_t kGoryMode = 0x771;       // uint8: 15 makes OnApplyDeath's death spectacular (0x42ACF8)
constexpr uint8_t kGoryModeValue = 15;
constexpr size_t kWorldTimerDayMs = 0x30;  // uint32: a game day's milliseconds (AddWorldTimes' limit)
constexpr uint32_t kStretchedDecayMs = 0x7fffffff;  // past any game day (24 hours of 255 minutes at most)
constexpr uint32_t kEventDestroy = 11;     // the AI master's destroy event (the constant at 0x140DFC174)
constexpr const char* kSpawnBodyBag = "?SpawnBodyBag@CNWSObject@@QEAAXXZ";
constexpr const char* kAddEventDeltaTime = "?AddEventDeltaTime@CServerAIMaster@@QEAAHIIIIIPEAX@Z";
constexpr const char* kGetServerAIMaster = "?GetServerAIMaster@CServerExoApp@@QEAAPEAVCServerAIMaster@@XZ";
constexpr const char* kGetWorldTimer = "?GetWorldTimer@CServerExoApp@@QEAAPEAVCWorldTimer@@XZ";
constexpr const char* kGetFirstPCObject = "?GetFirstPCObject@CServerExoApp@@QEAAIXZ";
constexpr const char* kGetNextPCObject = "?GetNextPCObject@CServerExoApp@@QEAAIXZ";
constexpr const char* kGetAreaById = "?GetAreaByGameObjectID@CServerExoApp@@QEAAPEAVCNWSArea@@I@Z";

constexpr const char* kVarKept = "n5kb_kept";        // 1: a body nwn5e keeps (saved with the game)
constexpr const char* kVarBagged = "n5kb_bag";       // 1 once its bag was made
constexpr const char* kVarSelectable = "n5kb_sel";   // its selectable-when-dead flag before nwn5e's
constexpr const char* kVarAreas = "n5kb_areas";      // the module's areas, for the look after a load
constexpr const char* kVarModules = "n5kb_mod";      // 1: a death of it went to its module - never kept again
constexpr const char* kGoneScript = "n5_kb_gone";    // `!spawn ... gone`: an OnDeath that destroys its body

constexpr ULONGLONG kTickMs = 1000;
constexpr ULONGLONG kFindAfterLoadMs = 2000;  // a loaded game's bodies: looked for once a player is in an area
constexpr ULONGLONG kFindGiveUpMs = 120000;

using SpawnBodyBagFn = void (*)(void* object);
using AddEventFn = int (*)(void* master, uint32_t days, uint32_t ms, uint32_t caller, uint32_t object, uint32_t event,
                           void* data);
using AppGetterFn = void* (*)(void* app);
using PcObjectFn = uint32_t (*)(void* app);
using AreaByIdFn = void* (*)(void* app, uint32_t id);
using DeadFn = int (*)(void* object);

struct Api {
  void** app_manager = nullptr;
  SpawnBodyBagFn spawn_body_bag = nullptr;
  AddEventFn add_event = nullptr;
  AppGetterFn ai_master = nullptr;
  AppGetterFn world_timer = nullptr;
  PcObjectFn first_pc = nullptr;
  PcObjectFn next_pc = nullptr;
  AreaByIdFn area_by_id = nullptr;
  DeadFn dead = nullptr;
} g;

struct Body {
  uint64_t died_ms = 0;
  uint32_t decay_ms = 0;
  bool known_time = true;  // false: found again after a load (its death's time unknown)
  bool bagged = false;
  bool clickable = false;  // nwn5e made it selectable when dead (Revivify's minute)
  int selectable = 0;      // the flag before nwn5e's
  int destroyable = 1;     // its flags as it was kept: a later script's change makes it the module's
  int raiseable = 1;
  int lootable = 0;
};

bool g_installed = false;
rules::KeptBodies g_kept;
std::unordered_map<uint32_t, Body> g_bodies;
int g_cap = rules::kKeptBodiesPerArea;
ULONGLONG g_next_tick = 0;
bool g_find_after_load = false;
ULONGLONG g_game_started = 0;
int g_logged = 0;
bool LogSlot() { return g_logged < 400 && ++g_logged; }

void* App() { return g.app_manager && *g.app_manager ? Field<void*>(*g.app_manager, ee::kAppManagerServerApp) : nullptr; }

bool IsDead(void* creature) { return creature && g.dead && g.dead(creature) != 0; }

uint32_t AreaIdOf(void* object) {
  void* area = object ? engine::AreaOf(object) : nullptr;
  return area ? Field<uint32_t>(area, ee::kAreaObjectId) : 0;
}

uint32_t GameDayMs() {
  void* app = App();
  void* timer = app && g.world_timer ? g.world_timer(app) : nullptr;
  return timer ? Field<uint32_t>(timer, kWorldTimerDayMs) : 0;
}

// The engine's event 11 on `id`, `ms` from now - DestroyObject's way (no data); false if not queued.
bool QueueDestroy(uint32_t id, uint32_t ms, uint32_t caller) {
  void* app = App();
  void* master = app && g.ai_master ? g.ai_master(app) : nullptr;
  if (!master || !g.add_event) return false;
  return g.add_event(master, 0, ms, caller, id, kEventDestroy, nullptr) != 0;
}

void Run(const char* code, uint32_t self, const char* what) {
  const int result = RunScriptChunk(code, self);
  if (result != 0) Log("kept bodies: %s - its script returned %d", what, result);
}

// Its droppable items before its bag takes them: "slot:id;" (-1 for one carried), and its gold.
const char* const kNoteBelongings = R"nss(
object o = OBJECT_SELF; string s = ""; int i; object t;
for (i = 0; i < NUM_INVENTORY_SLOTS; i++) {
  t = GetItemInSlot(i, o);
  if (GetIsObjectValid(t) && GetDroppableFlag(t)) s += IntToString(i) + ":" + ObjectToString(t) + ";";
}
t = GetFirstItemInInventory(o);
while (GetIsObjectValid(t)) {
  if (GetDroppableFlag(t)) s += "-1:" + ObjectToString(t) + ";";
  t = GetNextItemInInventory(o);
}
SetLocalString(o, "n5kb_items", s);
SetLocalInt(o, "n5kb_gold", GetGold(o));
)nss";

// Revived: what's left of its belongings in its bag back to it. The bag: a noted item's possessor (a placeable), else
// (gold only) a placeable by the body holding that much gold. A noted item still in the bag (not in a container, not
// one) comes back, the equipped ones equipped again; the bag's gold too. Its marks go.
const char* const kGiveBack = R"nss(
object c = OBJECT_SELF;
string s = GetLocalString(c, "n5kb_items"); int gold = GetLocalInt(c, "n5kb_gold");
object bag = OBJECT_INVALID; string r = s; string e; int k; int colon; int slot; object t; object p; object n;
while (r != "" && !GetIsObjectValid(bag)) {
  k = FindSubString(r, ";"); if (k < 0) break;
  e = GetStringLeft(r, k); r = GetSubString(r, k + 1, GetStringLength(r) - k - 1);
  t = StringToObject(GetSubString(e, FindSubString(e, ":") + 1, 20));
  p = GetItemPossessor(t);
  if (GetIsObjectValid(p) && GetObjectType(p) == OBJECT_TYPE_PLACEABLE) bag = p;
}
if (!GetIsObjectValid(bag) && gold > 0) {
  location l = GetLocation(c);
  object o = GetFirstObjectInShape(SHAPE_SPHERE, 2.0, l, FALSE, OBJECT_TYPE_PLACEABLE);
  while (GetIsObjectValid(o) && !GetIsObjectValid(bag)) {
    t = GetFirstItemInInventory(o);
    while (GetIsObjectValid(t)) {
      if (GetBaseItemType(t) == BASE_ITEM_GOLD && GetItemStackSize(t) == gold) bag = o;
      t = GetNextItemInInventory(o);
    }
    o = GetNextObjectInShape(SHAPE_SPHERE, 2.0, l, FALSE, OBJECT_TYPE_PLACEABLE);
  }
}
int back = 0; int taken = 0; int left = 0; int coins = 0;
if (GetIsObjectValid(bag)) {
  r = s;
  while (r != "") {
    k = FindSubString(r, ";"); if (k < 0) break;
    e = GetStringLeft(r, k); r = GetSubString(r, k + 1, GetStringLength(r) - k - 1);
    colon = FindSubString(e, ":");
    slot = StringToInt(GetStringLeft(e, colon));
    t = StringToObject(GetSubString(e, colon + 1, 20));
    if (!GetIsObjectValid(t) || GetItemPossessor(t) != bag) { taken++; continue; }
    if (GetHasInventory(t) || GetObjectType(GetItemPossessor(t, TRUE)) == OBJECT_TYPE_ITEM) { left++; continue; }
    n = CopyItem(t, c, TRUE);
    if (!GetIsObjectValid(n)) { left++; continue; }
    DestroyObject(t);
    back++;
    if (slot >= 0) AssignCommand(c, ActionEquipItem(n, slot));
  }
  t = GetFirstItemInInventory(bag);
  while (GetIsObjectValid(t)) {
    if (GetBaseItemType(t) == BASE_ITEM_GOLD) { coins += GetItemStackSize(t); DestroyObject(t); }
    t = GetNextItemInInventory(bag);
  }
  if (coins > 0) GiveGoldToCreature(c, coins);
}
SetLocalString(c, "n5kb_found", ObjectToString(bag));
SetLocalInt(c, "n5kb_back", back); SetLocalInt(c, "n5kb_taken", taken); SetLocalInt(c, "n5kb_left", left);
SetLocalInt(c, "n5kb_coins", coins);
DeleteLocalString(c, "n5kb_items"); DeleteLocalInt(c, "n5kb_gold");
DeleteLocalInt(c, "n5kb_kept"); DeleteLocalInt(c, "n5kb_bag"); DeleteLocalInt(c, "n5kb_sel");
)nss";

const char* const kForgetMarks = R"nss(
DeleteLocalString(OBJECT_SELF, "n5kb_items"); DeleteLocalInt(OBJECT_SELF, "n5kb_gold");
DeleteLocalInt(OBJECT_SELF, "n5kb_kept"); DeleteLocalInt(OBJECT_SELF, "n5kb_bag"); DeleteLocalInt(OBJECT_SELF, "n5kb_sel");
)nss";

const char* const kListAreas = R"nss(
string s = ""; object a = GetFirstArea();
while (GetIsObjectValid(a)) { s += ObjectToString(a) + ";"; a = GetNextArea(); }
SetLocalString(OBJECT_SELF, "n5kb_areas", s);
)nss";

// Let go: forgotten, unmarked, the engine's event 11 at once (its bag first if it had none yet).
void Release(uint32_t id, const char* why) {
  g_bodies.erase(id);
  void* creature = CreatureById(id);
  if (!creature) return;
  engine::SetLocalInt(creature, kVarKept, 0);
  const bool queued = QueueDestroy(id, 0, id);
  if (LogSlot()) Log("kept bodies: 0x%08X let go - %s%s", id, why, queued ? "" : " (its destroy NOT queued)");
}

// The module's now (a script changed its flags): forgotten, its marks gone, its click as it was, never kept again.
void Forget(uint32_t id, const char* why) {
  const auto it = g_bodies.find(id);
  const Body body = it != g_bodies.end() ? it->second : Body{};
  g_kept.Forget(id);
  g_bodies.erase(id);
  if (void* creature = CreatureById(id)) {
    if (body.clickable && Field<int32_t>(creature, kSelectableDead) == 1) {
      SetField<int32_t>(creature, kSelectableDead, body.selectable);
    }
    engine::SetLocalInt(creature, kVarKept, 0);
    engine::SetLocalInt(creature, kVarModules, 1);
    Run(kForgetMarks, id, "a body's marks");
  }
  if (LogSlot()) Log("kept bodies: 0x%08X no longer kept - %s", id, why);
}

void Keep(void* creature, const KeptDeath& before) {
  const uint32_t id = before.id;
  const uint32_t area = AreaIdOf(creature);
  const std::vector<uint32_t> gone = g_kept.Keep(id, area, g_cap);
  Body& body = g_bodies[id];
  body = Body{};
  body.died_ms = GameMs();
  body.decay_ms = before.decay_ms;
  body.selectable = before.selectable;
  body.destroyable = before.destroyable;
  body.raiseable = before.raiseable;
  body.lootable = before.lootable;
  engine::SetLocalInt(creature, kVarKept, 1);
  engine::SetLocalInt(creature, kVarBagged, 0);
  engine::SetLocalInt(creature, kVarSelectable, before.selectable);
  SetField<int32_t>(creature, kSelectableDead, 1);  // Revivify's minute: it can be clicked
  body.clickable = true;
  if (LogSlot()) {
    Log("kept bodies: 0x%08X kept where it fell (area 0x%08X: %d of %d) - its bag in %u ms, clickable for %d s; "
        "raiseable %d",
        id, area, g_kept.CountIn(area), g_cap, before.decay_ms, rules::kRevivifySeconds, before.raiseable);
  }
  for (uint32_t old : gone) Release(old, "the area's oldest, past its cap");
}

void MakeBag(void* creature, uint32_t id, Body* body) {
  body->bagged = true;
  engine::SetLocalInt(creature, kVarBagged, 1);
  if (!engine::AreaOf(creature) || !g.spawn_body_bag) return;
  Run(kNoteBelongings, id, "a body's belongings");
  const std::string items = engine::GetLocalString(creature, "n5kb_items");
  const int gold = engine::GetLocalInt(creature, "n5kb_gold");
  g.spawn_body_bag(creature);
  if (LogSlot()) {
    int noted = 0;
    for (char c : items) noted += c == ';';
    Log("kept bodies: 0x%08X its bag (SpawnBodyBag: %d droppable items noted, %d gold) - the body stays beside it", id,
        noted, gold);
  }
}

void Revived(void* creature, uint32_t id) {
  const Body body = g_bodies.count(id) ? g_bodies[id] : Body{};
  g_kept.Forget(id);
  g_bodies.erase(id);
  SetField<int32_t>(creature, kSelectableDead, body.selectable);
  engine::SetLocalInt(creature, kVarKept, 0);
  if (!body.bagged) {
    Run(kForgetMarks, id, "a revived body's marks");
    if (LogSlot()) Log("kept bodies: 0x%08X revived before its bag - it has all it had", id);
    return;
  }
  Run(kGiveBack, id, "a revived body's belongings");
  if (LogSlot()) {
    Log("kept bodies: 0x%08X revived after its bag (%s) - %d items back (the equipped re-equipped), %d gold; %d taken "
        "already, %d left in the bag (containers)",
        id, engine::GetLocalString(creature, "n5kb_found").c_str(), engine::GetLocalInt(creature, "n5kb_back"),
        engine::GetLocalInt(creature, "n5kb_coins"), engine::GetLocalInt(creature, "n5kb_taken"),
        engine::GetLocalInt(creature, "n5kb_left"));
  }
}

std::set<uint32_t> AreasWithPlayers(uint32_t* first_pc) {
  std::set<uint32_t> areas;
  if (first_pc) *first_pc = 0;
  void* app = App();
  if (!app || !g.first_pc || !g.next_pc) return areas;
  int guard = 0;
  for (uint32_t pc = g.first_pc(app); pc && pc != ee::kObjectInvalid && guard < 512; pc = g.next_pc(app), ++guard) {
    void* creature = CreatureById(pc);
    const uint32_t area = AreaIdOf(creature);
    if (!area) continue;
    areas.insert(area);
    if (first_pc && !*first_pc) *first_pc = pc;
  }
  return areas;
}

uint32_t ParseHex(const std::string& text) { return static_cast<uint32_t>(strtoul(text.c_str(), nullptr, 16)); }

// After a load: every area's marked bodies kept again (their death's time unknown: their bag now if they had none,
// clickable no longer).
void FindAfterLoad(ULONGLONG real) {
  if (real < g_game_started + kFindAfterLoadMs) return;
  uint32_t pc = 0;
  AreasWithPlayers(&pc);
  if (!pc) {
    if (real > g_game_started + kFindGiveUpMs) {
      g_find_after_load = false;
      Log("kept bodies: no player character in an area 2 minutes after the game started - a saved game's kept bodies "
          "not looked for");
    }
    return;
  }
  g_find_after_load = false;
  void* player = CreatureById(pc);
  void* app = App();
  if (!player || !app || !g.area_by_id) return;
  Run(kListAreas, pc, "the module's areas");
  const std::string list = engine::GetLocalString(player, kVarAreas);
  engine::SetLocalString(player, kVarAreas, "");
  int areas = 0, found = 0, bagless = 0;
  size_t at = 0;
  while (at < list.size()) {
    const size_t end = list.find(';', at);
    const std::string hex = list.substr(at, end == std::string::npos ? std::string::npos : end - at);
    at = end == std::string::npos ? list.size() : end + 1;
    void* area = g.area_by_id(app, ParseHex(hex));
    if (!area) continue;
    ++areas;
    const uint32_t area_id = Field<uint32_t>(area, ee::kAreaObjectId);
    const uint32_t* ids = Field<const uint32_t*>(area, ee::kAreaObjectIds);
    const int count = Field<int32_t>(area, ee::kAreaObjectCount);
    if (!ids || count <= 0 || count > 100000) continue;
    for (int i = 0; i < count; ++i) {
      void* creature = CreatureById(ids[i]);
      if (!creature || engine::GetLocalInt(creature, kVarKept) != 1) continue;
      if (!IsDead(creature)) {  // raised while nwn5e wasn't looking (a game loaded without it)
        engine::SetLocalInt(creature, kVarKept, 0);
        continue;
      }
      g_kept.Keep(ids[i], area_id, rules::kKeptBodiesPerArea);
      Body& body = g_bodies[ids[i]];
      body = Body{};
      body.known_time = false;
      body.bagged = engine::GetLocalInt(creature, kVarBagged) == 1;
      body.selectable = engine::GetLocalInt(creature, kVarSelectable);
      body.clickable = Field<int32_t>(creature, kSelectableDead) != body.selectable;
      body.destroyable = Field<int32_t>(creature, kDestroyable);
      body.raiseable = Field<int32_t>(creature, kRaiseable);
      body.lootable = Field<int32_t>(creature, kLootable);
      ++found;
      bagless += !body.bagged;
    }
  }
  Log("kept bodies: a saved game's kept bodies - %d found in %d areas (%d without their bag yet); those in areas with no "
      "player character go now",
      found, areas, bagless);
}

void Tick() {
  const ULONGLONG real = GetTickCount64();
  if (real < g_next_tick) return;
  g_next_tick = real + kTickMs;
  if (g_find_after_load) FindAfterLoad(real);
  if (g_kept.Size() == 0) return;
  // No player character in any area (between areas, a game loading or closing, a server with no one on): nothing is
  // done until one is in an area again - an area's bodies go once its player has landed elsewhere.
  const std::set<uint32_t> areas = AreasWithPlayers(nullptr);
  if (areas.empty()) return;
  const uint64_t now = GameMs();
  for (uint32_t id : g_kept.Ids()) {
    void* creature = CreatureById(id);
    if (!creature) {
      g_kept.Forget(id);
      g_bodies.erase(id);
      if (LogSlot()) Log("kept bodies: 0x%08X gone (destroyed by a script, or !reset)", id);
      continue;
    }
    if (!IsDead(creature)) {
      Revived(creature, id);
      continue;
    }
    Body& body = g_bodies[id];
    const int destroyable = Field<int32_t>(creature, kDestroyable);
    const int raiseable = Field<int32_t>(creature, kRaiseable);
    const int lootable = Field<int32_t>(creature, kLootable);
    if (destroyable != body.destroyable || raiseable != body.raiseable || lootable != body.lootable) {
      // A script changed its flags since: the module's now. Before its bag, the engine's decay as it would have been.
      const bool before_bag = !body.bagged && body.known_time;
      const uint32_t left = before_bag && now - body.died_ms < body.decay_ms
                                ? static_cast<uint32_t>(body.decay_ms - (now - body.died_ms))
                                : 0;
      if (before_bag) QueueDestroy(id, left, id);
      Forget(id, before_bag ? "a script changed its flags - the module's, the engine's decay as it was due"
                            : "a script changed its flags - the module's");
      continue;
    }
    g_kept.MoveTo(id, AreaIdOf(creature));
    if (!body.bagged && (!body.known_time || rules::BagDue(now, body.died_ms, body.decay_ms))) {
      MakeBag(creature, id, &body);
    }
    if (body.clickable && (!body.known_time || !rules::ClickableNow(now, body.died_ms))) {
      SetField<int32_t>(creature, kSelectableDead, body.selectable);  // its bag beside it easy to click again
      body.clickable = false;
    }
  }
  for (uint32_t id : g_kept.LetGoWhereNoPlayer(areas)) {
    Release(id, "no player character is left in its area");
  }
}

void GameStarted() {
  if (g_kept.Size()) Log("kept bodies: a game started - %zu kept bodies forgotten (found again by their mark)",
                         g_kept.Size());
  g_kept.Clear();
  g_bodies.clear();
  g_find_after_load = true;
  g_game_started = GetTickCount64();
  g_logged = 0;
}

// `!spawn <blueprint> gone`'s OnDeath: a module's own clean-up, the body destroyed as it dies.
void GoneOnDeath(uint32_t self) {
  Run("DestroyObject(OBJECT_SELF);", self, "a test OnDeath (gone)");
  if (LogSlot()) Log("kept bodies: 0x%08X - its OnDeath destroys its body (!spawn ... gone)", self);
}

std::vector<std::string> BodiesCommand(void* creature, const std::string& args) {
  if (!g_installed) return {PlayerText("kept_bodies.off")};
  char word[16] = {};
  int number = 0;
  const int fields = sscanf_s(args.c_str(), "%15s %d", word, 16u, &number);
  std::string verb = fields >= 1 ? word : "";
  for (char& c : verb) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
  if (verb == "cap" && g_config.debug_test_commands) {
    g_cap = fields >= 2 && number >= 1 && number <= rules::kKeptBodiesPerArea ? number : rules::kKeptBodiesPerArea;
    Log("kept bodies: !bodies cap - %d an area this session", g_cap);
    return {PlayerText("kept_bodies.cap_set", {{"cap", std::to_string(g_cap)},
                                               {"default", std::to_string(rules::kKeptBodiesPerArea)}})};
  }
  if (!verb.empty()) return {PlayerText("kept_bodies.usage")};
  const uint32_t area = AreaIdOf(creature);
  return {PlayerText("kept_bodies.status", {{"here", std::to_string(g_kept.CountIn(area))},
                                            {"cap", std::to_string(g_cap)},
                                            {"all", std::to_string(g_kept.Size())}})};
}

}  // namespace

KeptDeath KeptBodyBeforeDeath(void* object, void* effect, int load_game) {
  KeptDeath kept;
  if (!g_installed || !object || !effect) return kept;
  const uint32_t id = Field<uint32_t>(object, ee::kObjectId);
  void* creature = CreatureById(id);
  if (!creature) return kept;  // a door's or a placeable's death
  rules::DyingBody body;
  body.load_game = load_game != 0;
  // Not IsDead: a damage kill comes here at 0 HP already (above). Its mark too: after a load, before it's found again.
  body.kept = g_kept.Has(id) || engine::GetLocalInt(creature, kVarKept) == 1;
  body.modules = engine::GetLocalInt(creature, kVarModules) == 1;
  body.player = Field<int32_t>(creature, ee::kCreatureIsPlayerCharacter) != 0;
  const uint32_t master = Field<uint32_t>(creature, ee::kCreatureMaster);
  body.associate = Field<uint16_t>(creature, ee::kCreatureAssociateType) != 0 ||
                   (master != 0 && master != ee::kObjectInvalid);
  body.destroyable = Field<int32_t>(creature, kDestroyable) != 0;
  body.lootable = Field<int32_t>(creature, kLootable) != 0;
  body.spectacular = effects::Integer(effect, 0) != 0 || Field<uint8_t>(creature, kGoryMode) == kGoryModeValue;
  const uint32_t decay = Field<uint32_t>(creature, kDecayTime);
  const uint32_t day = GameDayMs();
  body.engine_decays = day > 0 && decay < day;
  body.in_area = engine::AreaOf(creature) != nullptr;
  if (!rules::TakesOverDeath(body)) return kept;
  kept.taken = true;
  kept.kept = body.kept;
  kept.id = id;
  kept.decay_ms = decay;
  kept.destroyable = Field<int32_t>(creature, kDestroyable);
  kept.raiseable = Field<int32_t>(creature, kRaiseable);
  kept.selectable = Field<int32_t>(creature, kSelectableDead);
  kept.lootable = Field<int32_t>(creature, kLootable);
  SetField<uint32_t>(creature, kDecayTime, kStretchedDecayMs);  // the engine queues no decay (AddWorldTimes refuses it)
  return kept;
}

void KeptBodyAfterDeath(void* object, void* effect, const KeptDeath& before) {
  if (!before.taken) return;
  void* creature = CreatureById(before.id);
  if (!creature) return;
  SetField<uint32_t>(creature, kDecayTime, before.decay_ms);
  rules::DeadBody body;
  body.dead = IsDead(creature);
  body.kept = before.kept;
  body.destroyable = Field<int32_t>(creature, kDestroyable) != 0;
  body.lootable = Field<int32_t>(creature, kLootable) != 0;
  body.flags_changed = Field<int32_t>(creature, kDestroyable) != before.destroyable ||
                       Field<int32_t>(creature, kRaiseable) != before.raiseable ||
                       Field<int32_t>(creature, kSelectableDead) != before.selectable ||
                       Field<int32_t>(creature, kLootable) != before.lootable;
  switch (rules::AfterTheDeath(body)) {
    case rules::AfterDeath::kKeep:
      Keep(creature, before);
      return;
    case rules::AfterDeath::kStillKept:
      if (LogSlot()) Log("kept bodies: 0x%08X - a second death on its kept body: still kept as it was", before.id);
      return;
    case rules::AfterDeath::kEnginesDecay: {
      const uint32_t creator = effect ? effects::Creator(effect) : before.id;
      const bool queued = QueueDestroy(before.id, before.decay_ms, creator);
      if (before.kept) {
        Forget(before.id, "its flags changed since it was kept (a script, its OnDeath) - the module's");
      } else {
        engine::SetLocalInt(creature, kVarModules, 1);
      }
      if (LogSlot()) {
        Log("kept bodies: 0x%08X - its OnDeath changed its flags (destroyable %d, raiseable %d, selectable %d, "
            "Lootable %d): the module's, the engine's decay in %u ms%s",
            before.id, Field<int32_t>(creature, kDestroyable), Field<int32_t>(creature, kRaiseable),
            Field<int32_t>(creature, kSelectableDead), Field<int32_t>(creature, kLootable), before.decay_ms,
            queued ? "" : " (NOT queued)");
      }
      return;
    }
    case rules::AfterDeath::kNothing:
      if (LogSlot() && body.dead) Log("kept bodies: 0x%08X - made Lootable by its OnDeath: the engine's", before.id);
      return;
  }
}

bool InstallKeptBodies() {
  AddChatCommand("!bodies", &BodiesCommand);
  if (g_config.spellcasting != rules::RuleVariant::kFaithful) {
    Log("kept bodies: NWN's decay (spellcasting NWN)");
    return false;
  }
  g.app_manager = reinterpret_cast<void**>(EngineExport(ee::kAppManager));
  g.spawn_body_bag = reinterpret_cast<SpawnBodyBagFn>(EngineExport(kSpawnBodyBag));
  g.add_event = reinterpret_cast<AddEventFn>(EngineExport(kAddEventDeltaTime));
  g.ai_master = reinterpret_cast<AppGetterFn>(EngineExport(kGetServerAIMaster));
  g.world_timer = reinterpret_cast<AppGetterFn>(EngineExport(kGetWorldTimer));
  g.first_pc = reinterpret_cast<PcObjectFn>(EngineExport(kGetFirstPCObject));
  g.next_pc = reinterpret_cast<PcObjectFn>(EngineExport(kGetNextPCObject));
  g.area_by_id = reinterpret_cast<AreaByIdFn>(EngineExport(kGetAreaById));
  g.dead = reinterpret_cast<DeadFn>(EngineExport(ee::kGetDead));
  if (!g.app_manager || !g.spawn_body_bag || !g.add_event || !g.ai_master || !g.world_timer || !g.first_pc ||
      !g.next_pc || !g.area_by_id || !g.dead) {
    Log("SKIP kept bodies: an engine export is missing - NWN's decay stays");
    return false;
  }
  if (!AddServerTickListener(&Tick) || !AddGameStartListener(&GameStarted)) {
    Log("SKIP kept bodies: the server tick or the game start isn't hooked - NWN's decay stays");
    return false;
  }
  AddScriptHandler(kGoneScript, &GoneOnDeath);
  g_installed = true;
  Log("kept bodies: an NPC's body stays where it fell beside its bag until no player character is left in its area, "
      "%d an area at most, clickable for Revivify's minute (#39, Revivify B)",
      rules::kKeptBodiesPerArea);
  return true;
}
