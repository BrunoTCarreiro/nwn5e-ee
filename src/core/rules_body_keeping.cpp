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
// - #194, the engine's own Lootable body (read for it): SpawnBodyBag on a Lootable body links the two - the body's
//   +0x4F0 the bag's id, the bag's +0x510 the body's (0x49C2A5-0x49C2B1; saved as BodyBagId) - and queues event 11 on
//   the body DecayTime later (0x49C452-0x49C48F). CNWSObject::AIActionUseObject on a dead Lootable creature uses its bag
//   instead (0x4A9EC3-0x4A9F24; the bag gone: feedback 247 and its Lootable and selectable cleared). Opening a bag
//   linked to a body destroys the body's droppable worn things and strips them from its look (0x4AA6B0-0x4AA776):
//   AcquireItemsFromObject (0x4B14A5-0x4B15FC) gave the bag copies of the head's, chest's and hands' things, the body
//   keeping the originals on for its look; the other droppable things moved. The bag emptied and closed
//   (CNWSPlaceable::AIUpdate 0x4B102F-0x4B1118): a Lootable body - event 11 on it and on the bag at the body's
//   DecayTime, its Lootable and selectable cleared; else the bag destroyed at once. SetLootable changes only a living
//   creature (0x543732-0x543759), so a dead body's Lootable changes only by the engine. ReadStatsFromGff makes a
//   Lootable blueprint selectable when dead (0x4100B9-0x4100C1): the engine's Lootable body is meant to be clicked.
//   The client (nwmain-linux, its symbols): a creature's update carries selectable and Lootable (client +0x248,
//   +0x24C); a dead NPC not selectable is left out of the click's hit check (HandleServerToPlayerCreatureUpdate_Update
//   0x7A4455-0x7A58BF). A click on a dead Lootable creature sends "use" on it (PerformDefaultActionOnCreature 0x65E320-
//   0x65E4D6; the cursor a neutral highlight, GetFeedbackInfoOnCreature 0x65E8AE), and its radial has Loot
//   (CGuiCreatureMenu::RadialMenuLoot). A useable bag linked to a body is left out of the hit check
//   (CNWCObject::SetUseable 0x7E9450-0x7E94C6): the click goes to the body.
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
// - Its bag at its death + DecayTime (game time): #194 (owner, 2026-11-29: "go for ... KB-1b (dead body as a
//   container)") the body is its own container - the engine's Lootable body: made Lootable for SpawnBodyBag (its
//   DecayTime stretched for the call: no decay), so its bag is the invisible one linked to it, and a click on the body
//   opens it. It stays Lootable, its DecayTime stretched (the emptied bag's event 11 refused), while it holds that
//   loot. Its droppable items (slot and id) are noted first, then noted again as the bag holds them (a worn thing's
//   copy for its original's slot), for a revival.
// - Clickable (selectable when dead) while it holds its loot and in Revivify's minute (rules::KeptBodyClickable). Its
//   bag emptied: the engine clears its Lootable (and selectable) - its DecayTime put back, clickable until the minute's
//   end.
// - Revived (Revivify, or any raising): Lootable no longer, its DecayTime back; what's left of its belongings in its
//   bag goes back to it - each noted item still in the bag (the equipped ones equipped again; a copy whose original it
//   still wears destroyed) and the bag's gold. What a player took stays taken; a container stays in the bag. Then it's
//   an ordinary creature again: its flags back, the locals gone.
// - A second death on it: Lootable cleared for the engine's call (no second bag), put back after it. A gory one: its
//   loot back on it first (below), so the engine's event 11 makes the Remains.
// - Let go each second: every kept body in an area no player character is in - its loot back on it (the invisible bag
//   destroyed, Lootable cleared), then the engine's event 11 at once: SpawnBodyBag makes the Remains, as always, and the
//   body goes. A body with nothing left gets no bag. While no player character is in any area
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
constexpr size_t kBodyBagId = 0x4f0;      // uint32: a Lootable body's bag (SpawnBodyBag; saved as BodyBagId)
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
constexpr const char* kGetPlaceableById = "?GetPlaceableByGameObjectID@CServerExoApp@@QEAAPEAVCNWSPlaceable@@I@Z";

constexpr const char* kVarKept = "n5kb_kept";        // 1: a body nwn5e keeps (saved with the game)
constexpr const char* kVarBagged = "n5kb_bag";       // 1 once its bag was made
constexpr const char* kVarSelectable = "n5kb_sel";   // its selectable-when-dead flag before nwn5e's
constexpr const char* kVarAreas = "n5kb_areas";      // the module's areas, for the look after a load
constexpr const char* kVarModules = "n5kb_mod";      // 1: a death of it went to its module - never kept again
constexpr const char* kVarDecay = "n5kb_decay";      // its own DecayTime while it holds its loot (stretched meanwhile)
constexpr const char* kVarBagObject = "n5kb_bagobj"; // its bag (ObjectToString's hex), for the scripts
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
using PlaceableByIdFn = void* (*)(void* app, uint32_t id);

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
  PlaceableByIdFn placeable = nullptr;
} g;

struct Body {
  uint64_t died_ms = 0;
  uint32_t decay_ms = 0;
  bool known_time = true;  // false: found again after a load (its death's time unknown)
  bool bagged = false;
  bool holds_loot = false;  // #194: Lootable, its invisible bag linked to it - a click on it opens the bag
  uint32_t bag = 0;
  bool clickable = false;  // nwn5e made it selectable when dead (its loot, Revivify's minute)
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

// #194: its bag made - the noted items as the bag holds them: a moved one by its id, a worn one (the engine copies the
// head's, chest's and hands' things into the bag, the body keeping the originals on) by its copy, for its slot.
const char* const kNoteBag = R"nss(
object c = OBJECT_SELF; object bag = StringToObject(GetLocalString(c, "n5kb_bagobj"));
string r = GetLocalString(c, "n5kb_items"); string out = ""; string claimed = ";";
string e; int k; int colon; int slot; object t; object x;
while (r != "") {
  k = FindSubString(r, ";"); if (k < 0) break;
  e = GetStringLeft(r, k); r = GetSubString(r, k + 1, GetStringLength(r) - k - 1);
  colon = FindSubString(e, ":");
  slot = StringToInt(GetStringLeft(e, colon));
  t = StringToObject(GetSubString(e, colon + 1, 20));
  if (GetItemPossessor(t) == bag) {
    out += IntToString(slot) + ":" + ObjectToString(t) + ";"; claimed += ObjectToString(t) + ";";
  } else if (slot >= 0 && GetItemPossessor(t) == c) {
    x = GetFirstItemInInventory(bag);
    while (GetIsObjectValid(x)) {
      if (FindSubString(claimed, ";" + ObjectToString(x) + ";") < 0 && GetBaseItemType(x) == GetBaseItemType(t) &&
          GetResRef(x) == GetResRef(t) && GetTag(x) == GetTag(t)) {
        out += IntToString(slot) + ":" + ObjectToString(x) + ";"; claimed += ObjectToString(x) + ";";
        break;
      }
      x = GetNextItemInInventory(bag);
    }
  }
}
SetLocalString(c, "n5kb_items", out);
)nss";

// #194: its loot back on the body (let go, or a gory death): every thing in its invisible bag moves to it - a worn
// thing's copy destroyed (its original still on it) - and the bag's gold; the bag destroyed. Then the engine's event
// 11 (the body not Lootable) makes the Remains, as always.
const char* const kReturnLoot = R"nss(
object c = OBJECT_SELF; object bag = StringToObject(GetLocalString(c, "n5kb_bagobj"));
string r = GetLocalString(c, "n5kb_items"); string worn = ";";
string e; int k; int colon; int slot; object t; object x;
while (r != "") {
  k = FindSubString(r, ";"); if (k < 0) break;
  e = GetStringLeft(r, k); r = GetSubString(r, k + 1, GetStringLength(r) - k - 1);
  colon = FindSubString(e, ":");
  slot = StringToInt(GetStringLeft(e, colon));
  t = StringToObject(GetSubString(e, colon + 1, 20));
  if (slot < 0 || GetItemPossessor(t) != bag) continue;
  x = GetItemInSlot(slot, c);
  if (GetIsObjectValid(x) && x != t && GetResRef(x) == GetResRef(t) && GetTag(x) == GetTag(t)) {
    worn += ObjectToString(t) + ";";
  }
}
int moved = 0; int copies = 0; int coins = 0; int kept = 0;
if (GetIsObjectValid(bag)) {
  t = GetFirstItemInInventory(bag);
  while (GetIsObjectValid(t)) {
    if (GetObjectType(GetItemPossessor(t, TRUE)) != OBJECT_TYPE_ITEM) {  // one inside a container goes with it
      if (GetBaseItemType(t) == BASE_ITEM_GOLD) {
        coins += GetItemStackSize(t); DestroyObject(t);
      } else if (FindSubString(worn, ";" + ObjectToString(t) + ";") >= 0) {
        copies++; DestroyObject(t);
      } else if (GetIsObjectValid(CopyItem(t, c, TRUE))) {
        moved++; DestroyObject(t);
      } else {
        kept++;
      }
    }
    t = GetNextItemInInventory(bag);
  }
  if (coins > 0) GiveGoldToCreature(c, coins);
  if (kept == 0) DestroyObject(bag);
}
SetLocalInt(c, "n5kb_moved", moved); SetLocalInt(c, "n5kb_copies", copies); SetLocalInt(c, "n5kb_coins", coins);
SetLocalInt(c, "n5kb_stuck", kept);
DeleteLocalString(c, "n5kb_bagobj");
)nss";

// Revived: what's left of its belongings in its bag back to it. The bag: #194's link (n5kb_bagobj), else a noted
// item's possessor (a placeable), else (gold only) a placeable by the body holding that much gold. A noted item still
// in the bag (not in a container, not one) comes back, the equipped ones equipped again - a copy whose original it
// still wears destroyed instead; the bag's gold too. Its marks go.
const char* const kGiveBack = R"nss(
object c = OBJECT_SELF;
string s = GetLocalString(c, "n5kb_items"); int gold = GetLocalInt(c, "n5kb_gold");
object bag = StringToObject(GetLocalString(c, "n5kb_bagobj"));
if (GetObjectType(bag) != OBJECT_TYPE_PLACEABLE) bag = OBJECT_INVALID;
int linked = GetIsObjectValid(bag);  // #194: the body's invisible bag, linked to it - emptied and destroyed here
string r = s; string e; int k; int colon; int slot; object t; object p; object n; object x;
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
    if (GetObjectType(GetItemPossessor(t, TRUE)) == OBJECT_TYPE_ITEM) { if (!linked) left++; continue; }  // its box's
    if (GetHasInventory(t) && !linked) { left++; continue; }  // the visible Remains keep a container
    if (slot >= 0) {
      x = GetItemInSlot(slot, c);
      if (GetIsObjectValid(x) && x != t && GetResRef(x) == GetResRef(t) && GetTag(x) == GetTag(t)) {
        DestroyObject(t); back++; continue;  // its original still on it (the bag never opened)
      }
    }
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
  if (linked && left == 0) DestroyObject(bag);  // else nothing would ever remove it (its event 11 refused)
}
SetLocalString(c, "n5kb_found", ObjectToString(bag));
SetLocalInt(c, "n5kb_back", back); SetLocalInt(c, "n5kb_taken", taken); SetLocalInt(c, "n5kb_left", left);
SetLocalInt(c, "n5kb_coins", coins);
DeleteLocalString(c, "n5kb_items"); DeleteLocalInt(c, "n5kb_gold");
DeleteLocalInt(c, "n5kb_kept"); DeleteLocalInt(c, "n5kb_bag"); DeleteLocalInt(c, "n5kb_sel");
DeleteLocalInt(c, "n5kb_decay"); DeleteLocalString(c, "n5kb_bagobj");
)nss";

const char* const kForgetMarks = R"nss(
DeleteLocalString(OBJECT_SELF, "n5kb_items"); DeleteLocalInt(OBJECT_SELF, "n5kb_gold");
DeleteLocalInt(OBJECT_SELF, "n5kb_kept"); DeleteLocalInt(OBJECT_SELF, "n5kb_bag"); DeleteLocalInt(OBJECT_SELF, "n5kb_sel");
DeleteLocalInt(OBJECT_SELF, "n5kb_decay"); DeleteLocalString(OBJECT_SELF, "n5kb_bagobj");
)nss";

const char* const kListAreas = R"nss(
string s = ""; object a = GetFirstArea();
while (GetIsObjectValid(a)) { s += ObjectToString(a) + ";"; a = GetNextArea(); }
SetLocalString(OBJECT_SELF, "n5kb_areas", s);
)nss";

// #194: its linked invisible bag destroyed if it holds nothing (n5kb_dropped 1), its mark gone either way.
const char* const kDropEmptyBag = R"nss(
object c = OBJECT_SELF;
object bag = StringToObject(GetLocalString(c, "n5kb_bagobj"));
int dropped = 0;
if (GetObjectType(bag) == OBJECT_TYPE_PLACEABLE && !GetIsObjectValid(GetFirstItemInInventory(bag))) {
  DestroyObject(bag); dropped = 1;
}
SetLocalInt(c, "n5kb_dropped", dropped);
DeleteLocalString(c, "n5kb_bagobj");
)nss";

std::string Hex(uint32_t id) {
  char text[16];
  snprintf(text, sizeof(text), "%x", id);
  return text;
}

void* PlaceableById(uint32_t id) {
  void* app = App();
  return app && g.placeable && id && id != ee::kObjectInvalid ? g.placeable(app, id) : nullptr;
}

// #194: it holds its loot - the engine's Lootable body, its bag linked to it (nwn5e's, by its mark).
bool HoldsLoot(void* creature) {
  return Field<int32_t>(creature, kLootable) == 1 && !engine::GetLocalString(creature, kVarBagObject).empty();
}

// Not the engine's Lootable body any more: Lootable cleared, its bag's link gone, its own DecayTime back.
void EndLoot(void* creature, Body* body) {
  SetField<int32_t>(creature, kLootable, 0);
  SetField<uint32_t>(creature, kBodyBagId, ee::kObjectInvalid);
  const int decay = engine::GetLocalInt(creature, kVarDecay);
  if (decay > 0) SetField<uint32_t>(creature, kDecayTime, static_cast<uint32_t>(decay));
  engine::SetLocalInt(creature, kVarDecay, 0);
  if (body) {
    body->holds_loot = false;
    body->lootable = 0;
  }
}

// Its loot back on the body (let go, a gory death): the invisible bag's things moved to it, the bag destroyed, Lootable
// cleared - so the engine's event 11 makes the Remains, as always. False if it held none.
bool ReturnLoot(void* creature, uint32_t id, const char* why) {
  if (!HoldsLoot(creature)) return false;
  Run(kReturnLoot, id, "a body's loot back on it");
  const auto it = g_bodies.find(id);
  EndLoot(creature, it != g_bodies.end() ? &it->second : nullptr);  // a gory death's: its record holds no loot now
  if (LogSlot()) {
    Log("kept bodies: 0x%08X its loot back on it (%s) - %d things moved, %d gold, %d copies of what it wears "
        "destroyed%s; the Remains come with the engine's event 11",
        id, why, engine::GetLocalInt(creature, "n5kb_moved"), engine::GetLocalInt(creature, "n5kb_coins"),
        engine::GetLocalInt(creature, "n5kb_copies"),
        engine::GetLocalInt(creature, "n5kb_stuck") ? " - some couldn't be moved: its bag stays" : "");
  }
  return true;
}

// Let go: forgotten, unmarked, its loot back on it, the engine's event 11 at once (the Remains with it).
void Release(uint32_t id, const char* why) {
  g_bodies.erase(id);
  void* creature = CreatureById(id);
  if (!creature) return;
  engine::SetLocalInt(creature, kVarKept, 0);
  ReturnLoot(creature, id, "let go");
  const bool queued = QueueDestroy(id, 0, id);
  if (LogSlot()) Log("kept bodies: 0x%08X let go - %s%s", id, why, queued ? "" : " (its destroy NOT queued)");
}

// The module's now (a script changed its flags): forgotten, its marks gone, its click as it was, never kept again.
// Holding its loot, it stays the engine's Lootable body (clickable, its bag linked), its own DecayTime back.
void Forget(uint32_t id, const char* why) {
  const auto it = g_bodies.find(id);
  const Body body = it != g_bodies.end() ? it->second : Body{};
  g_kept.Forget(id);
  g_bodies.erase(id);
  if (void* creature = CreatureById(id)) {
    const bool loot = HoldsLoot(creature);
    if (loot) {
      const int decay = engine::GetLocalInt(creature, kVarDecay);
      if (decay > 0) SetField<uint32_t>(creature, kDecayTime, static_cast<uint32_t>(decay));
    } else if (body.clickable && Field<int32_t>(creature, kSelectableDead) == 1) {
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
  int noted = 0;
  for (char c : items) noted += c == ';';
  // #194: the engine's Lootable body for the call - its bag the invisible one, linked to it; SpawnBodyBag's own decay
  // for a Lootable body (event 11 DecayTime later) refused by the stretched DecayTime.
  const uint32_t decay = Field<uint32_t>(creature, kDecayTime);
  SetField<int32_t>(creature, kLootable, 1);
  SetField<uint32_t>(creature, kBodyBagId, ee::kObjectInvalid);
  SetField<uint32_t>(creature, kDecayTime, kStretchedDecayMs);
  g.spawn_body_bag(creature);
  const uint32_t bag = Field<uint32_t>(creature, kBodyBagId);
  if (!PlaceableById(bag)) {  // nothing droppable: no bag, as ever
    SetField<int32_t>(creature, kLootable, 0);
    SetField<uint32_t>(creature, kBodyBagId, ee::kObjectInvalid);
    SetField<uint32_t>(creature, kDecayTime, decay);
    if (LogSlot()) Log("kept bodies: 0x%08X no bag (nothing droppable: %d items noted, %d gold)", id, noted, gold);
    return;
  }
  body->holds_loot = true;
  body->bag = bag;
  body->lootable = 1;
  engine::SetLocalInt(creature, kVarDecay, static_cast<int>(decay));
  engine::SetLocalString(creature, kVarBagObject, Hex(bag).c_str());
  Run(kNoteBag, id, "a body's loot");
  if (LogSlot()) {
    int bagged = 0;
    for (char c : engine::GetLocalString(creature, "n5kb_items")) bagged += c == ';';
    Log("kept bodies: 0x%08X its bag 0x%08X (SpawnBodyBag, Lootable: %d droppable items noted, %d found in the bag, "
        "%d gold) - the body is its container: a click on it opens the bag",
        id, bag, noted, bagged, gold);
  }
}

void Revived(void* creature, uint32_t id) {
  const Body body = g_bodies.count(id) ? g_bodies[id] : Body{};
  g_kept.Forget(id);
  g_bodies.erase(id);
  const bool loot = HoldsLoot(creature);
  EndLoot(creature, nullptr);  // before its bag empties: a Lootable body's emptied bag would queue its event 11
  SetField<int32_t>(creature, kSelectableDead, body.selectable);
  engine::SetLocalInt(creature, kVarKept, 0);
  if (loot && LogSlot()) Log("kept bodies: 0x%08X revived - Lootable no longer, its own DecayTime back", id);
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
      body.holds_loot = body.bagged && HoldsLoot(creature);
      body.bag = body.holds_loot ? ParseHex(engine::GetLocalString(creature, kVarBagObject)) : 0;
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
    if (body.holds_loot && (Field<int32_t>(creature, kLootable) != 1 || !PlaceableById(body.bag))) {
      // #194: its loot all taken - the engine cleared its Lootable (and selectable) as its bag emptied, or the bag is
      // gone (a script). A dead creature's Lootable changes only by the engine (SetLootable skips the dead).
      // Its emptied bag's event 11 (on body and bag, at the stretched DecayTime) was refused: the empty invisible bag
      // destroyed here, or it would stay in the area for good.
      const bool emptied = Field<int32_t>(creature, kLootable) != 1;
      EndLoot(creature, &body);
      body.clickable = Field<int32_t>(creature, kSelectableDead) == 1;
      Run(kDropEmptyBag, id, "a body's empty bag");
      if (LogSlot()) {
        Log("kept bodies: 0x%08X its loot all taken (%s) - Lootable no longer, its own DecayTime back%s", id,
            emptied ? "its bag emptied" : "its bag is gone",
            engine::GetLocalInt(creature, "n5kb_dropped") ? "; its empty bag destroyed" : "");
      }
    }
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
    const bool clickable = rules::KeptBodyClickable(now, body.died_ms, body.known_time, body.holds_loot);
    if (clickable != body.clickable) {
      SetField<int32_t>(creature, kSelectableDead, clickable ? 1 : body.selectable);
      body.clickable = clickable;
      if (LogSlot()) {
        Log("kept bodies: 0x%08X %s", id,
            !clickable ? "not clickable now (Revivify's minute over, nothing left to loot)"
            : body.holds_loot ? "clickable (its loot)" : "clickable (Revivify's minute)");
      }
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
  // #194: a kept body holding its loot is the engine's Lootable body - its death (Lootable: SpawnBodyBag at once,
  // 0x42B302-0x42B451) would make it a second bag. A gory one: its loot back on it first, so the engine's event 11 (3 s
  // later) makes the Remains. Else Lootable cleared for the call, put back after it.
  if (body.kept && HoldsLoot(creature)) {
    if (body.spectacular) {
      ReturnLoot(creature, id, "a gory death");
    } else {
      SetField<int32_t>(creature, kLootable, 0);
      kept.held_loot = true;
      kept.id = id;
    }
    body.lootable = false;
  }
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
  if (!before.taken && !before.held_loot) return;
  void* creature = CreatureById(before.id);
  if (!creature) return;
  if (!before.taken) {  // a death nwn5e left to the engine (a game loading): its Lootable back
    SetField<int32_t>(creature, kLootable, 1);
    return;
  }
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
  if (before.held_loot) SetField<int32_t>(creature, kLootable, 1);  // its loot still in its bag: Lootable again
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
  g.placeable = reinterpret_cast<PlaceableByIdFn>(EngineExport(kGetPlaceableById));
  if (!g.app_manager || !g.spawn_body_bag || !g.add_event || !g.ai_master || !g.world_timer || !g.first_pc ||
      !g.next_pc || !g.area_by_id || !g.dead || !g.placeable) {
    Log("SKIP kept bodies: an engine export is missing - NWN's decay stays");
    return false;
  }
  if (!AddServerTickListener(&Tick) || !AddGameStartListener(&GameStarted)) {
    Log("SKIP kept bodies: the server tick or the game start isn't hooked - NWN's decay stays");
    return false;
  }
  AddScriptHandler(kGoneScript, &GoneOnDeath);
  g_installed = true;
  Log("kept bodies: an NPC's body stays where it fell until no player character is left in its area, %d an area at "
      "most; it is its own container (a click opens its loot), clickable while it holds loot and for Revivify's "
      "minute (#39, Revivify B; #194)",
      rules::kKeptBodiesPerArea);
  return true;
}
