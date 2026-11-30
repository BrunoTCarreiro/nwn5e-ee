// SK5 (port of 1.69's rules_perception.cpp; docs/EE-PORT.md E3d), `perception`
// faithful: Stealth against Perception the 2024 way. EE rolls a hider's Hide
// / Move Silently d20 and every creature's Spot / Listen die each 6 s
// (DoStealthDetection) and compares them in DoListenDetection / DoSpotDetection.
// Faithful:
// - the hider rolls Stealth once, when it starts hiding (SetStealthMode) —
//   one d20 for Hide and Move Silently, both Stealth (SK1) — and keeps it until
//   it stops hiding (the 6 s re-rolls answer the kept roll); with
//   hiding_needs_15 a total below 15 is no hide (A);
// - an observer uses passive Perception (10 + its modifier; 5 with
//   disadvantage) unless it searches (detect mode, or in combat with
//   alert_creatures_search: one d20 for Spot and Listen, both Perception);
//   NWN gave an observer that isn't searching half its skill — the checks are
//   told it searches, so the skill is whole;
// - no size modifier (the term the engine adds to the observer's score is
//   added to the hider's skill too), no -10 while in combat, no Favored Enemy
//   bonus, and a Stealth total of 0 no longer means "can't hide";
// - found_up_close (B): an observer whose Spot check got as far as its score
//   finds a hider in front of it within 2 m with a clear line between them;
// - hiders_need_search (D; owner, 2026-10-25: "hiding should succeed by
//   default, enemy investigation rolls should test it"): an observer that isn't
//   searching can't pick a hider out by sight - it can hear one, and then comes
//   to look (stealth_watch.cpp), searching: its Perception rolls (a d20) are
//   what find the hider. A searcher's roll against a hiding player character is
//   told to it (once, and again when the result changes). With it, hiding needs
//   no 15 (hiding_needs_15 is off by default);
// - vision cones (E; owner, 2026-10-25: "Go with option 2"): a calm observer
//   does see a hider inside its vision cone - vision_cone degrees centred on its
//   facing (120), rules::WithinVisionCone - its passive Perception against the
//   Stealth total (EE's own terms still apply: -5 when the hider is 135 degrees
//   or more off a computer observer's facing, -5 for a still hider, +5 for a
//   still observer); outside the cone, not at all. Searching observers see all
//   round. A calm look that sees or misses a hiding player character is told
//   to it too. vision_cone=0 is D as it was (calm observers see no hider);
//   cut at walls (#9 c, cone_walls): a calm observer whose cone is drawn in
//   slices (stealth_watch.cpp) sees a hider only inside a drawn slice, no
//   farther than its length - never past where the drawing is cut;
//   a searching one's cone (#9; owner, 2026-11-22: "1.A" - its glances, not a
//   sweep): a searching observer no longer sees all round - only inside its
//   cone (search_cone degrees, on its real facing, drawn or not), and there
//   with its d20 Perception roll as before; up close still finds;
// - found ends hiding (F; owner, 2026-10-25: "once discovered the PC leaves
//   stealth mode"): a hostile that sees a hiding player character - a search,
//   a look inside its cone, or up close - takes it out of stealth mode (on the
//   next script tick, not inside the engine's detection), told why; its
//   markers, rings and cones go with it (stealth_watch.cpp). found_ends_hiding;
//   a red cone finds at once (#193; owner, 2026-11-29: "red where there should
//   be no need for a roll and the player should be detected immediately"): a
//   calm hostile whose look sees the hider (SpotMargin 1+, its cone red) with
//   the hider inside its cone as drawn looks now, within the watch's second,
//   not on the engine's own detection timer (LookForHiderNow: this same check);
//   with found_ends_hiding off it changes nothing;
// - light (G; owner, 2026-10-25: "explore if we can make it so that
//   environmental light sources can increase detection" - "do the sensible
//   distances"): the light where a hiding player character stands - bright, dim
//   or dark, worked out once a second by stealth_watch.cpp (local
//   nwn5e_light_level, +1) - is 2024's: bright, nothing; dim (lightly obscured),
//   -5 to an observer's sight; dark (heavily obscured), unseen - but an observer
//   with darkvision (feat 228, or the darkvision visual) within 18 m sees it as
//   dim. Up close still finds - inside its cone as drawn (#9, 0.99.125: a guard
//   without darkvision draws none into the dark, so there it never finds you,
//   even right in front; SW9-15). EE's own night terms (SPOT_NO_LIGHT_MODIFIER,
//   HIDING_LIGHT_MODIFIER) are zeroed then (data/rows/ruleset.if_light2024.txt):
//   this replaces them. stealth_light. A player's henchman hiding counts too
//   (0.35.0, HS3): stealth_watch.cpp works out its light as well;
// - henchmen (0.35.0; owner, 2026-10-25: "how do henchmen deal with stealth
//   mode? If they're following the PC they should also enter stealth mode" -
//   "go with all your recommendations"): a player's henchman found while hiding
//   (F) is taken out of stealth mode on its own - the player is told - and stays
//   out until the player hides again (local nwn5e_found_out; stealth_watch.cpp's
//   follow); the player character found takes its followers out with it;
// - Reliable Talent (0.35.0, RB2; SRD 5.2 Rogue 7): a rogue of level 7+
//   proficient in Stealth treats a Stealth d20 of 9 or lower as a 10
//   (class_features faithful).
// - a light the hider carries (0.36.0; owner, 2026-10-25: "the brighter the
//   weapon & equipment the greater penalty"): by its reach (the item property
//   Light puts a light effect 153-180 on the wearer: 5 / 10 / 15 / 20 m) a
//   watcher spots it at +2 / +4 / +6 / +8 - the brightest one counts - and it
//   stands in dim light (5 m) or bright (10 m+; stealth_watch.cpp). This
//   replaces EE's flat +10 for a lit hider at night (zeroed with stealth_light).
// Distance, area, movement, facing and light terms stay (NWN's real-time
// stealth needs them). A deafened observer can't hear and a blinded one can't
// see: EE's own checks already fail them (SK11). NWN mode: NWN's.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <intrin.h>

#include <algorithm>
#include <chrono>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "chat.h"
#include "cast_action.h"
#include "condition_effects.h"
#include "config.h"
#include "creature.h"
#include "data_serving.h"
#include "dice.h"
#include "ee_layout.h"
#include "effects.h"
#include "engine.h"
#include "extra_actions.h"
#include "feats.h"
#include "game_clock.h"
#include "hooks.h"
#include "log.h"
#include "grenades.h"
#include "mastery.h"
#include "rules/class_features.h"
#include "rules/cover_objects.h"
#include "rules/grenades.h"
#include "rules/hide_end.h"
#include "rules/hide_start.h"
#include "rules/skills.h"
#include "data/twoda.h"
#include "object_cover.h"
#include "spell_gather.h"
#include "spell_mask.h"
#include "round_casts.h"
#include "round_swings.h"
#include "rules_loaded.h"
#include "ruleset.h"
#include "skill_rank.h"
#include "player_text.h"
#include "script_hooks.h"
#include "spell_impact.h"

bool StealthParts(void* creature, int* extra, bool* proficient);  // rules_skills.cpp
int ReliableTalentRoll(void* creature, int nwn_skill, int d20);    // rules_skills.cpp (Rogue R9)
bool InFogCloud(void* creature);                                  // rules_spells2024.cpp (#39 build 2c)
bool IllusionReactionUnderWay(uint32_t creature);                 // rules_utility_cantrips.cpp (#152's ordering)
void IllusionReactionResume(uint32_t creature);                   // rules_utility_cantrips.cpp
bool MindSpikeKnows(void* observer, void* target);                // rules_spells2024.cpp (#39 level 2 build 1a)
int DrawnConeSees(void* observer, void* hider, float* metres, float* reach);  // stealth_watch.cpp (#9 c)
bool SearchConesOn();                                                        // stealth_watch.cpp (#9)
int HideSpotNow(void* creature, bool* darkness);                             // stealth_watch.cpp (#195)
bool EngineLineClear(void* observer, void* hider);                           // stealth_watch.cpp (#197)
bool LightDrawnCones();                                                      // stealth_watch.cpp (#9)
extern "C" __declspec(dllimport) unsigned short __stdcall RtlCaptureStackBackTrace(unsigned long skip, unsigned long count,
                                                                                 void** frames, unsigned long* hash);
extern "C" __declspec(dllimport) unsigned long long __stdcall GetTickCount64();

void InstallEmergencySearch();  // emergency_watch.cpp (#9)

// A calm look's two totals as the engine adds them up (below, with SpotMargin): false when nothing to weigh; 
// `unseen` when the light hides the hider from it.
bool SpotTotals(void* observer, void* hider, int* perception, int* stealth, bool* unseen);

namespace {

using SetStealthModeFn = void (*)(void* creature, uint8_t mode);
using StealthDetectionFn = int (*)(void* creature, void* target, int spot, int* seen, int* heard, int flag);
using DetectionFn = int (*)(void* observer, void* target, int flag);
using DetectModeFn = uint8_t (*)(void* creature);
using FavoredEnemyFn = int (*)(void* stats, void* creature);
using SkillRankFn = char (*)(void* stats, uint8_t skill, void* vs, int base_only);
using WalkableLineFn = int (*)(void* area, float x1, float y1, float x2, float y2);
using StaticLineFn = int (*)(void* area, float x1, float y1, float x2, float y2, float z1, float z2, float radius,
                             uint32_t exclude, uint32_t* blocker, int flag, void* exclude_list, int doors);

SetStealthModeFn g_set_stealth_mode = nullptr;

// #129 B: an attack from hiding (the 2024 Hide).
using ActivityManagerFn = void (*)(void* creature, uint32_t action);
using ResolveAttackFn = void (*)(void* creature, uint32_t target, int attacks, int animation);
using SetActivityFn = void (*)(void* creature, int activity, int on);
constexpr const char* kActivityManager = "?ActivityManager@CNWSCreature@@QEAAXI@Z";
constexpr const char* kResolveAttack = "?ResolveAttack@CNWSCreature@@IEAAXIHH@Z";
constexpr const char* kSetActivity = "?SetActivity@CNWSCreature@@QEAAXHH@Z";
constexpr size_t kCreatureActivityBits = 0x8e0;   // uint32: bit 0 stealth (SetActivity)
constexpr size_t kCreatureActivitiesLeft = 0x8e4; // uint32: activities ActivityManager / SetActivity leave alone
constexpr uint32_t kActivityStealth = 1;
constexpr uint32_t kActivityForAttack = 4;        // ResolveAttack's ActivityManager(4)
constexpr uint32_t kActivityForCast = 1;          // AIActionCastSpell's and AIActionItemCastSpell's ActivityManager(1)
ActivityManagerFn g_activity_manager = nullptr;
// #132: CNWSCreature::AIActionItemCastSpell (a grenade is a spell cast from an item) - a throw running now.
using AIActionItemCastSpellFn = uint32_t (*)(void* creature, void* node);
constexpr const char* kAIActionItemCastSpell = "?AIActionItemCastSpell@CNWSCreature@@QEAAIPEAVCNWSObjectActionNode@@@Z";
AIActionItemCastSpellFn g_item_cast_spell = nullptr;
thread_local bool t_grenade_throw = false;
// 2026-11-09 (A): the spells without a Verbal component (the served spells.2da's VS, read at the first rules load)
// - cast from hiding they keep the hide.
std::unordered_set<int> g_spells_without_verbal;
bool g_spell_components_read = false;
std::unordered_map<uint32_t, int64_t> g_cast_logged;  // id -> ms: once a cast (its ActivityManager(1) each tick)
std::unordered_map<uint32_t, int64_t> g_throw_logged;  // id -> ms: ActivityManager(1) comes each tick of a cast (0.71.1)
// #133: where each creature last heard each hider ((observer << 32) | hider -> x, y, z), the search's goal; and when
// a creature last turned an attack into a search (id -> ms).
struct HeardAt {
  float x, y, z;
};
std::unordered_map<uint64_t, HeardAt> g_heard_at;
std::unordered_map<uint32_t, int64_t> g_hunt_at;
std::unordered_map<uint32_t, int64_t> g_hunt_logged;
// #136: where each creature's own search last sent it (id -> the spot, when) - that move isn't turned again.
struct SearchMove {
  float x, y, z;
  int64_t at;
};
std::unordered_map<uint32_t, SearchMove> g_search_move;
int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}
ResolveAttackFn g_resolve_attack = nullptr;
std::unordered_set<uint32_t> g_hide_ends_after_attack;  // ids: a swing started from hiding, its roll to come
// #9 / #33 T3 (owner, 2026-11-23: "yes to both, go with your recommendations"; rules/hide_end.h): a Verbal cast from
// hiding keeps the hide through its impact script (the spell's attack roll made hidden), then it ends; a Stealth
// Attack's hide is decided at the end of the Rogue's round.
struct CastReveal {
  int spell = -1;
  std::string impact;  // spells.2da ImpactScript, lower case
  int64_t at = 0;
};
std::unordered_map<uint32_t, CastReveal> g_cast_reveal;   // id -> its Verbal cast from hiding
bool g_script_start_heard = false;                         // ScriptStarted hooked: a cast's impact can end the hide
std::unordered_map<uint32_t, int64_t> g_stealth_attack;   // id -> when its Sneak Attack took Stealth Attack
std::unordered_set<uint32_t> g_turn_end_hide;              // ids: a Stealth Attack's hide decided at its round's end
std::unordered_map<uint64_t, int64_t> g_heard_ms;          // (observer, hider) -> when it last heard it (#9)
std::unordered_map<uint32_t, int64_t> g_revealed;          // id -> when RevealAfter last ended its hide

// #129 (0.66.6): a hide checked for at once.
using PerceptionUpdateFn = void (*)(void* observer, void* target, int flag);
constexpr const char* kDoPerceptionUpdateOnCreature = "?DoPerceptionUpdateOnCreature@CNWSCreature@@QEAAXPEAV1@H@Z";
constexpr int kFeatHideInPlainSight = 433;  // 0x1B1: what keeps DoPerceptionUpdateOnCreature's flag
CodeRange g_perception_update_code;
thread_local void* t_rechecked_hider = nullptr;  // PerceiveHiderNow's hider (its stats) while its checks run
StealthDetectionFn g_stealth_detection = nullptr;
DetectionFn g_listen_detection = nullptr;
DetectionFn g_spot_detection = nullptr;
DetectModeFn g_detect_mode = nullptr;
FavoredEnemyFn g_favored_enemy = nullptr;

struct Api {
  SkillRankFn skill_rank = reinterpret_cast<SkillRankFn>(EngineExport(ee::kGetSkillRank));  // through the hooks
  WalkableLineFn walkable_line = reinterpret_cast<WalkableLineFn>(EngineExport(ee::kTestLineWalkable));
  StaticLineFn static_line = reinterpret_cast<StaticLineFn>(EngineExport(ee::kStaticObjectsOnLine));
};

const Api& E() {
  static const Api api;
  return api;
}

// The engine's call sites, found at load (D: 4 GetSkillRank calls, 2
// GetDetectMode, 1 GetFavoredEnemyBonus in each detection check; 5 RollDice in
// DoStealthDetection).
CodeRange g_listen_code;
CodeRange g_spot_code;
uintptr_t g_listen_zero_test = 0;  // the hider's Move Silently: 0 = can't hide
uintptr_t g_listen_hider_skill = 0;
uintptr_t g_listen_skill[2] = {};
uintptr_t g_spot_hider_skill = 0;
uintptr_t g_spot_zero_test = 0;
uintptr_t g_spot_skill[2] = {};
uintptr_t g_stealth_dice[5] = {};  // Hide, Move Silently, Spot d10, Spot d20, Listen

std::unordered_map<uint32_t, int> g_stealth_roll;  // hiding creature -> its d20 for this hide
std::unordered_set<uint32_t> g_not_hidden;         // ... whose Stealth total missed 15
std::unordered_map<uint64_t, int> g_noticed;       // (observer, hider, sense) -> last result, for the log
std::unordered_map<uint64_t, int> g_told;          // (searcher, hiding player) -> last result told to the player
int g_log_lines = 0;

thread_local void* t_roller = nullptr;    // DoStealthDetection's creature
thread_local int t_die = -1;              // its Spot / Listen die this 6 s
thread_local void* t_observer = nullptr;  // the detection check's observer
thread_local void* t_target = nullptr;    // ... and its target
thread_local bool t_scored = false;       // that check got as far as its score
// #193: LookForHiderNow's look - its observer and hider while it runs, and whether its sight check found the hider.
thread_local void* t_look_observer = nullptr;
thread_local void* t_look_hider = nullptr;
thread_local bool t_look_found = false;
// #197: that look is one that sees the hider clearly - found whatever the Stealth total (its d20 or passive score).
thread_local bool t_look_clearly = false;

bool LogSlot() { return g_config.log_attacks && g_log_lines < 400 && ++g_log_lines; }
uint32_t IdOf(const void* object) { return Field<uint32_t>(object, ee::kObjectId); }
bool IsPlayer(void* creature) {
  void* stats = creature ? StatsOf(creature) : nullptr;
  return stats && ReadCreatureFacts(stats).is_player;
}
bool Hiding(const void* creature) { return Field<uint8_t>(creature, ee::kCreatureStealthMode) == 1; }

// #9 (owner, 2026-11-23): the 2024 Hide's end - an attack roll, a Verbal cast (attack_ends_hiding, faithful).
bool HideRuleOn() { return g_config.attack_ends_hiding && g_config.perception == rules::RuleVariant::kFaithful; }

// Subtle Spell's hook (#9; not in nwn5e yet): a cast made without its Verbal component doesn't end the hide.
bool CastWithoutVerbal(void* /*creature*/) { return false; }
// A player character's henchman.
bool PlayersHenchman(void* creature) {
  if (!creature || Field<uint16_t>(creature, ee::kCreatureAssociateType) != ee::kAssociateTypeHenchman) return false;
  const uint32_t master = Field<uint32_t>(creature, ee::kCreatureMaster);
  return master && master != ee::kObjectInvalid && IsPlayer(CreatureById(master));
}
// A hider whose finding is told and ends its hiding (F): a player character or a player's henchman.
bool PartyHider(void* creature) { return IsPlayer(creature) || PlayersHenchman(creature); }
bool InCombat(const void* creature) { return Field<int32_t>(creature, ee::kCreatureInCombat) != 0; }
bool Searching(const void* creature) {
  return Field<uint8_t>(creature, ee::kCreatureDetectMode) != 0 || (g_config.alert_creatures_search && InCombat(creature));
}

// A Stealth d20 (`rolled` the die as rolled): RB2 Reliable Talent - a rogue 7+ proficient in Stealth treats 9 or
// lower as 10.
int StealthD20(void* creature, int* rolled) {
  *rolled = RollEngineDice(1, 20);
  void* rogue_stats = StatsOf(creature);
  const int rogue = rogue_stats && g_config.class_features == rules::RuleVariant::kFaithful
                        ? ClassLevel2024(rogue_stats, rules::CharacterClass::kRogue)
                        : 0;
  int extra = 0;
  bool proficient = false;
  const bool parts = StealthParts(creature, &extra, &proficient);
  return rules::ReliableTalentD20(*rolled, rogue, parts && proficient);
}

// The Stealth d20 kept for this hide (the 6 s checks answer it).
void KeepStealthRoll(void* creature, int roll) {
  SetField<uint8_t>(creature, ee::kCreatureHideRoll, static_cast<uint8_t>(roll));
  SetField<uint8_t>(creature, ee::kCreatureMoveSilentlyRoll, static_cast<uint8_t>(roll));
  g_stealth_roll[IdOf(creature)] = roll;
}

// The hider's Stealth bonus (its Hide skill: the 2024 Stealth).
int StealthBonus(void* creature) {
  void* stats = StatsOf(creature);
  return stats && E().skill_rank ? static_cast<int8_t>(E().skill_rank(stats, ee::kSkillHide, nullptr, 0)) : 0;
}

int RollStealth(void* creature, const char* when) {
  const uint32_t id = IdOf(creature);
  int rolled = 0;
  const int roll = StealthD20(creature, &rolled);
  KeepStealthRoll(creature, roll);
  const int skill = StealthBonus(creature);
  const int total = roll + skill;
  const bool hidden = !g_config.hiding_needs_15 || total >= 15;
  if (hidden) {
    g_not_hidden.erase(id);
  } else {
    g_not_hidden.insert(id);
  }
  if (IsPlayer(creature)) {
    const char* key = !g_config.hiding_needs_15 && g_config.hiders_need_search ? "perception.hidden_search"
                      : !g_config.hiding_needs_15                             ? "perception.stealth_kept"
                      : hidden                                                ? "perception.stealth_hidden"
                                                                              : "perception.stealth_not_hidden";
    std::string line = PlayerText(key, {{"total", std::to_string(total)}, {"roll", std::to_string(roll)},
                                        {"bonus", (skill >= 0 ? "+" : "") + std::to_string(skill)}});
    if (roll != rolled) {
      line = PlayerText("perception.reliable_talent", {{"line", line}, {"rolled", std::to_string(rolled)}});
    }
    TellPlayer(id, line);
  }
  if (LogSlot() && PartyHider(creature)) {
    Log("stealth: 0x%08X %s: Stealth d20 %d%s %+d = %d%s, kept until it stops hiding", id, when, roll,
        roll != rolled ? " (Reliable Talent)" : "", skill, total,
        g_config.hiding_needs_15 ? (hidden ? " (hidden)" : " (below 15: not hidden)") : "");
  }
  return roll;
}

// Whether this stealth change comes through CNWSCreature::ToggleMode - the
// player's stealth button, or a script's SetActionMode (a find, F) - looked for
// in the frames above SetActivity.
bool FromToggleMode() {
  static const CodeRange toggle = FunctionAt(EngineExport("?ToggleMode@CNWSCreature@@QEAAHE@Z"));
  void* frames[5] = {};
  const unsigned short count = RtlCaptureStackBackTrace(0, 5, frames, nullptr);
  for (unsigned short i = 1; i < count; ++i) {
    if (toggle.Valid() && toggle.Contains(reinterpret_cast<uintptr_t>(frames[i]))) return true;
  }
  return false;
}

// A ranged Snuff's mark (light_sources.cpp: the second it was set): good for 30 s.
bool Snuffing(void* creature) {
  const int mark = engine::GetLocalInt(creature, "nwn5e_snuffing");
  const long long now = static_cast<long long>((GetTickCount64() / 1000) & 0x7FFFFFFF);
  return mark > 0 && mark <= now && now - mark <= 30;
}

// #129 (0.66.6; the owner on 0.66.5: "check the logs, the enemy never lost sight of me" - a creature checks the
// hiders it sees at its perception update, every 6 s, and both hides were attacked from within 5.4 s): a hide takes
// effect at once, as the 2024 Hide does - every creature in the hider's area checks for it now
// (CNWSCreature::DoPerceptionUpdateOnCreature(observer, hider, 1): the Stealth and Perception rules above, then its
// visible list), as SetStealthMode itself does for Hide in Plain Sight (feat 433) - not at its next update. One who
// still finds it (up close, a look in its cone, a search) keeps seeing it, and a hostile takes it out of stealth
// mode (F).
// 0.66.7 (the owner on 0.66.6: "no matter where I am, even if I'm behind them and outside the passive perception
// range (blue dashed line) the enemy will still have me as seen"): DoPerceptionUpdateOnCreature skips the stealth
// checks for a target its observer both sees and hears (visibility node +4, bits 0 and 1) unless its flag holds,
// and it keeps the flag only for a target with Hide in Plain Sight (HasFeat(433) at its start) - so the 0.66.6 call
// changed nothing. A HasFeat filter answers yes there, for the hider, while these checks run: the engine's own
// re-check (its detection, its visible list, its perception events).
bool ForcedRecheck(void* stats, int feat, uintptr_t caller, int* answer) {
  if (feat != kFeatHideInPlainSight || !t_rechecked_hider || stats != t_rechecked_hider) return false;
  if (!g_perception_update_code.Valid() || !g_perception_update_code.Contains(caller)) return false;
  *answer = 1;
  return true;
}

int PerceiveHiderNow(void* hider) {
  static const auto update = reinterpret_cast<PerceptionUpdateFn>(EngineExport(kDoPerceptionUpdateOnCreature));
  void* area = engine::AreaOf(hider);
  if (!update || !area) return 0;
  const uint32_t* ids = Field<uint32_t*>(area, ee::kAreaObjectIds);
  const int count = Field<int32_t>(area, ee::kAreaObjectCount);
  if (!ids || count <= 0) return 0;
  const std::vector<uint32_t> others(ids, ids + count);  // copied: the updates may touch the area's lists
  const uint32_t self = IdOf(hider);
  void* outer = t_rechecked_hider;
  t_rechecked_hider = StatsOf(hider);
  int checked = 0;
  for (uint32_t id : others) {
    if (id == self) continue;
    void* observer = CreatureById(id);
    if (!observer) continue;
    update(observer, hider, 1);
    ++checked;
  }
  t_rechecked_hider = outer;
  return checked;
}

// --- #195: the 2024 Hide's start conditions and its DC 15 (faithful perception; rules/hide_start.h) ---------------
// Owner, 2026-11-30 ("build 195 with the 1,2 and 4 picks"): a player character's Hide (the stealth button, a script's
// SetActionMode, Cunning Action: Hide) - with an enemy nearby (the engine's own rest check: GetNearestEnemy within
// REST_ENEMY_CHECK_DISTANCE, 30 m, seen or not - CNWSCreature::Rest 0x39F360 calls it at 0x39F480 with the Rest's
// own bEnemyLOS, 0 for the player's Rest button, and refuses with feedback 0xBA), it starts only when every enemy that
// could see the character doesn't: out of its cone as drawn (the engine's sight - range, walls - and its facing), or
// Heavily Obscured to it (a dark spot, unless its darkvision reaches; a Fog Cloud or a darkness effect), or behind
// Three-Quarters or Total Cover from it (#166's lines, crouched as in stealth mode); Naturally Stealthy (a Halfling,
// species faithful): a creature at least one size larger between them too. NWN's Hide in Plain Sight: no exception
// (feat 433 is only ForcedRecheck's trick above). Refused: no Stealth roll, out of stealth mode at once, told why.
// The DC 15: no enemy nearby - rolled until 15 or more (refused when 20 + the bonus can't reach it); an enemy nearby,
// not in combat - one roll, below 15 not hidden (out of stealth mode; try again, no cost); in combat (its in-combat
// flag, or a hostile it sees within the nearby distance that is fighting - in combat or with an attack target) - one
// roll, and it takes the round's action: its attacks stop and none this round (round_swings.cpp asks
// HideHoldsAttacks), a second Hide this round refused, and (owner, 2026-11-30: "go with your recs on all, build it" -
// B) refused after an attack swung this round (round_swings.cpp's SwungThisRound: the action went on the Attack), and
// (#196; owner, 2026-11-30: "should a spell cast this round also block a Hide in combat, like a swing?" - "1. yes")
// after a spell cast with its action this round (round_casts.cpp's CastThisRound: the Magic action; a Bonus Action
// spell or a potion doesn't count); Cunning Action's Hide is a Bonus Action, held to none of them. The nearby
// distance is read from the ruleset (30 m if not). NWN mode (perception=nwn): unchanged, as NPCs and henchmen are.
using NearestEnemyFn = uint32_t (*)(void* creature, float range, uint32_t exclude, int must_be_seen, int check_path);
constexpr float kBetweenMetres = 0.8f;      // Naturally Stealthy: a creature this close to the line between them
thread_local bool t_bonus_hide = false;     // Cunning Action: Hide running (extra_actions.cpp)
struct HideActionSpent {
  uint32_t round = 0;
  uint64_t at = 0;
};
std::unordered_map<uint32_t, HideActionSpent> g_hide_action;  // id -> its round's action spent on a Hide
std::unordered_set<uint32_t> g_hide_refused;                  // ids: a Hide refused, stealth mode going off
int g_hide_lines = 0;
bool HideLogSlot() { return g_hide_lines < 300 && ++g_hide_lines; }

bool LightRule();
bool SeesInDark(void* observer, void* hider);
bool InVisionCone(void* observer, void* hider, int degrees);

bool HideStartRulesOn(void* creature) {
  return creature && g_config.perception == rules::RuleVariant::kFaithful && IsPlayer(creature);
}

NearestEnemyFn NearestEnemy() {
  static const auto fn = reinterpret_cast<NearestEnemyFn>(EngineExport(ee::kGetNearestEnemy));
  return fn;
}

bool HideActionFreeNow(uint32_t id) {
  const auto it = g_hide_action.find(id);
  if (it == g_hide_action.end()) return true;
  if (rules::HideActionFree(true, CombatRoundsEnded(id) != it->second.round,
                            static_cast<long long>(GameMs() - it->second.at))) {
    g_hide_action.erase(it);
    return true;
  }
  return false;
}

// The cone the sight checks use (StealthDetection's in_cone): the drawn one when there is one, else its angle (calm:
// vision_cone; searching: search_cone, or all round); no cones (hiders_need_search off): all round.
bool InConeNow(void* observer, void* hider) {
  if (!g_config.hiders_need_search) return true;
  const bool searching = Searching(observer);
  const bool sweeping = searching && SearchConesOn();
  float metres = 0.0f, reach = 0.0f;
  const int drawn = !searching || sweeping ? DrawnConeSees(observer, hider, &metres, &reach) : -1;
  if (drawn >= 0) return drawn == 1;
  if (sweeping) return InVisionCone(observer, hider, g_config.search_cone);
  return searching || InVisionCone(observer, hider, g_config.vision_cone);
}

struct WatcherSearch {
  void* hider;
  std::vector<std::pair<uint32_t, void*>> enemies;
};
void LookForWatcher(void* context, uint32_t id, void* other) {
  auto* search = static_cast<WatcherSearch*>(context);
  if (!other || engine::IsDeadOrDying(other) || !engine::IsEnemy(search->hider, id)) return;
  search->enemies.emplace_back(id, other);
}

struct BetweenSearch {
  float hx, hy, wx, wy;
  uint32_t watcher;
  int hider_size;
  uint32_t found;
};
void LookBetween(void* context, uint32_t id, void* other) {
  auto* s = static_cast<BetweenSearch*>(context);
  if (s->found || !other || id == s->watcher || engine::IsDeadOrDying(other)) return;
  if (!rules::LargerForNaturallyStealthy(s->hider_size, Field<int32_t>(other, ee::kCreatureSize))) return;
  if (rules::StandsBetween(s->hx, s->hy, s->wx, s->wy, Field<float>(other, ee::kObjectPositionX),
                           Field<float>(other, ee::kObjectPositionY), kBetweenMetres)) {
    s->found = id;
  }
}

struct HideStart {
  rules::HideCase which = rules::HideCase::kNoEnemyNearby;
  bool nearby = false;
  bool in_combat = false;
  bool met = true;
  uint32_t seen_by = 0;
  std::string seen_how;  // the log's: why it sees the hider
  std::string hidden;    // the log's: why each other enemy doesn't
  int watchers = 0;
};

const char* HiddenWords(rules::HiddenFrom why) {
  switch (why) {
    case rules::HiddenFrom::kOutOfSight: return "out of its sight";
    case rules::HiddenFrom::kHeavilyObscured: return "Heavily Obscured to it";
    case rules::HiddenFrom::kCover: return "behind Three-Quarters or Total Cover";
    case rules::HiddenFrom::kNaturallyStealthy: return "Naturally Stealthy: a larger creature between";
    default: return "seen";
  }
}

// "Nearby": the rest check's REST_ENEMY_CHECK_DISTANCE, read from the ruleset (30 m, the engine's default, if not).
float NearbyMetres() { return RulesetFloatValue("REST_ENEMY_CHECK_DISTANCE", rules::kHideNearbyMetres); }

// In combat besides its own flag: a hostile it sees within the nearby distance that is fighting itself (in combat,
// or with an attack target) - an idle one farther off, or unseen, doesn't make it a fight.
struct FightSearch {
  void* hider;
  float metres;
  uint32_t found;
};
void LookForFight(void* context, uint32_t id, void* other) {
  auto* s = static_cast<FightSearch*>(context);
  if (s->found || !other || engine::IsDeadOrDying(other) || !engine::IsEnemy(s->hider, id)) return;
  if (!InCombat(other) && Field<uint32_t>(other, ee::kCreatureAttackTarget) == ee::kObjectInvalid) return;
  if (engine::EdgeDistance(s->hider, other) > s->metres || !engine::Sees(s->hider, id)) return;
  s->found = id;
}

// Naturally Stealthy (the Halfling's, faithful species rules): #195's exception for a larger creature between.
bool NaturallyStealthy(void* hider) {
  void* stats = StatsOf(hider);
  return stats && g_config.species == rules::RuleVariant::kFaithful && engine::RaceOf(stats) == ee::kRaceHalfling;
}

// The light where a hider stands (HideSpotNow: a script of its own), read once when an enemy first needs it.
struct HiderSpot {
  bool read = false;
  int light = rules::kLightBright;  // 0 dark, 1 dim, 2 bright
  bool darkness = false;            // a darkness effect on the hider
};
void ReadHiderSpot(void* hider, HiderSpot* spot) {
  if (spot->read) return;
  spot->read = true;
  spot->light = HideSpotNow(hider, &spot->darkness);
}

// #195 / #197: one enemy's view of the hider, as the rules::HideWatcher facts - `sees` (in its sight) and `in_cone` as
// the caller read them; the light, darkvision, a fog or darkness, cover (`by`: what gives it) and Naturally Stealthy's
// larger creature only when the hider is in its sight and cone (the light read then, once for every enemy).
rules::HideWatcher WatcherFacts(void* other, uint32_t other_id, void* hider, bool sees, bool in_cone, HiderSpot* spot,
                                bool naturally_stealthy, std::string* by) {
  rules::HideWatcher w;
  w.sees = sees;
  w.in_cone = sees && in_cone;
  if (!w.in_cone) return w;
  ReadHiderSpot(hider, spot);
  w.dark_spot = LightRule() && spot->light == 0;
  w.darkvision = w.dark_spot && SeesInDark(other, hider);
  w.obscuring_area = InFogCloud(hider) || InFogCloud(other) || spot->darkness;
  if (CoverObjectsOn()) w.cover = rules::CoverHides(CoverBetween(other, hider, by, nullptr));
  if (naturally_stealthy) {
    BetweenSearch between{Field<float>(hider, ee::kObjectPositionX), Field<float>(hider, ee::kObjectPositionY),
                          Field<float>(other, ee::kObjectPositionX), Field<float>(other, ee::kObjectPositionY),
                          other_id, Field<int32_t>(hider, ee::kCreatureSize), 0};
    engine::ForEachOtherCreatureInArea(hider, &LookBetween, &between);
    w.larger_between = between.found != 0;
  }
  return w;
}

HideStart CheckHideStart(void* hider) {
  HideStart h;
  const uint32_t id = IdOf(hider);
  const NearestEnemyFn nearest = NearestEnemy();
  const float metres = NearbyMetres();
  h.nearby = nearest && nearest(hider, metres, ee::kObjectInvalid, 0, 0) != ee::kObjectInvalid;
  FightSearch fight{hider, metres, 0};
  if (!InCombat(hider)) engine::ForEachOtherCreatureInArea(hider, &LookForFight, &fight);
  h.in_combat = InCombat(hider) || fight.found != 0;
  h.which = rules::HideCaseOf(h.nearby, h.in_combat);
  if (!h.nearby) return h;  // hide anywhere
  WatcherSearch search{hider, {}};
  engine::ForEachOtherCreatureInArea(hider, &LookForWatcher, &search);
  const bool naturally_stealthy = NaturallyStealthy(hider);
  HiderSpot spot;
  std::vector<rules::HideWatcher> facts;
  for (const auto& enemy : search.enemies) {
    void* other = enemy.second;
    const bool sees = engine::Sees(other, id);
    std::string by;
    const rules::HideWatcher w =
        WatcherFacts(other, enemy.first, hider, sees, sees && InConeNow(other, hider), &spot, naturally_stealthy, &by);
    facts.push_back(w);
    const rules::HiddenFrom why = rules::HiddenFromWatcher(w, naturally_stealthy);
    if (why != rules::HiddenFrom::kSeen && h.hidden.size() < 600) {
      char part[160];
      sprintf_s(part, "%s0x%08X %s%s%s", h.hidden.empty() ? "" : "; ", enemy.first, HiddenWords(why),
                why == rules::HiddenFrom::kCover ? " (" : "", why == rules::HiddenFrom::kCover ? by.c_str() : "");
      h.hidden += part;
      if (why == rules::HiddenFrom::kCover) h.hidden += ")";
    }
  }
  h.watchers = static_cast<int>(facts.size());
  const int first = rules::FirstSeeingWatcher(facts.data(), h.watchers, naturally_stealthy);
  h.met = rules::HideStartMet(true, first);
  if (first >= 0) {
    const rules::HideWatcher& w = facts[first];
    h.seen_by = search.enemies[first].first;
    h.seen_how = std::string("in its cone, no cover, not obscured") +
                 (w.dark_spot && w.darkvision ? " (dark, but its darkvision reaches)" : "") +
                 (spot.read && spot.light == 1 ? " (dim light)" : "") +
                 (naturally_stealthy ? ", no larger creature between" : "");
  }
  return h;
}

// The refusal for being seen: the creature named only when the player sees it ("if you can see a creature, you can
// discern whether it can see you"), else an enemy unnamed. The name is read by a script into a local of the player's,
// deleted once read (not kept into a save).
void TellSeenBy(void* player, uint32_t named) {
  if (!engine::Sees(player, named)) {
    TellPlayer(IdOf(player), PlayerText("hide.refused_seen_unseen"));
    return;
  }
  char code[160];
  sprintf_s(code, "SetLocalString(OBJECT_SELF, \"nwn5e_hide_seen_by\", GetName(StringToObject(\"%x\")));", named);
  RunScriptChunk(code, IdOf(player));
  const std::string name = engine::GetLocalString(player, "nwn5e_hide_seen_by");
  RunScriptChunk("DeleteLocalString(OBJECT_SELF, \"nwn5e_hide_seen_by\");", IdOf(player));
  TellPlayer(IdOf(player), PlayerText("hide.refused_seen", {{"name", name}}));
}

// A Hide refused (or a roll below 15): not hidden - every check finds it (PerceptionSkill) until stealth mode is off,
// a moment later (as a find takes a hider out of it).
void LeaveStealthMode(void* creature) {
  const uint32_t id = IdOf(creature);
  if (!g_stealth_roll.count(id)) KeepStealthRoll(creature, 1);  // no roll: the 6 s checks don't roll one either
  g_not_hidden.insert(id);
  g_hide_refused.insert(id);
  RunScriptChunk("DelayCommand(0.0, SetActionMode(OBJECT_SELF, ACTION_MODE_STEALTH, FALSE));", id);
}

// The Hide's attack stop: no line of its own (the roll's line already says "no attacks until your next round").
const AttackStop& HideActionStop() {
  static const AttackStop stop{"Hide (the round's action)", "the Hide took its action this round",
                               " - the Hide took its action this round", ""};
  return stop;
}

const char* CaseWords(rules::HideCase which) {
  switch (which) {
    case rules::HideCase::kNoEnemyNearby: return "no enemy nearby";
    case rules::HideCase::kEnemyNearby: return "an enemy nearby, not in combat";
    default: return "in combat";
  }
}

// A game started or loaded: the round state goes with the last game (ids and the game clock start over).
void HideGameStarted() {
  g_hide_action.clear();
  g_hide_refused.clear();
  ForgetSwings();
  ForgetCasts();
}

// The 2024 Hide as it starts (stealth mode just on): refused, or its Stealth roll against 15.
void StartHide2024(void* creature) {
  const uint32_t id = IdOf(creature);
  g_hide_refused.erase(id);  // a new hide: nothing left from the last one
  g_not_hidden.erase(id);
  const bool bonus = t_bonus_hide;
  const HideStart h = CheckHideStart(creature);
  const int skill = StealthBonus(creature);
  const rules::HideRefusal refusal =
      rules::HideRefusedBeforeRoll(h.which, h.met, skill, HideActionFreeNow(id), bonus, SwungThisRound(id),
                                   CastThisRound(id));
  const std::string bonus_text = (skill >= 0 ? "+" : "") + std::to_string(skill);
  if (refusal != rules::HideRefusal::kNone) {
    LeaveStealthMode(creature);
    if (refusal == rules::HideRefusal::kSeen) {
      TellSeenBy(creature, h.seen_by);
      if (HideLogSlot()) {
        Log("hide: 0x%08X refused - seen by 0x%08X (%s); %s, %d enem%s checked%s%s - no Stealth roll", id, h.seen_by,
            h.seen_how.c_str(), CaseWords(h.which), h.watchers, h.watchers == 1 ? "y" : "ies",
            h.hidden.empty() ? "" : "; ", h.hidden.c_str());
      }
    } else if (refusal == rules::HideRefusal::kAttacked) {
      TellPlayer(id, PlayerText("hide.refused_attacked"));
      if (HideLogSlot()) Log("hide: 0x%08X refused - in combat: it attacked this round (its action went on the Attack)", id);
    } else if (refusal == rules::HideRefusal::kCastSpell) {
      TellPlayer(id, PlayerText("hide.refused_cast"));
      if (HideLogSlot()) {
        Log("hide: 0x%08X refused - in combat: it cast a spell this round (its action went on the Magic action)", id);
      }
    } else if (refusal == rules::HideRefusal::kActionUsed) {
      TellPlayer(id, PlayerText("hide.refused_action"));
      if (HideLogSlot()) Log("hide: 0x%08X refused - in combat: its action this round already went on a Hide", id);
    } else {
      TellPlayer(id, PlayerText("hide.refused_cannot_reach", {{"best", std::to_string(20 + skill)}}));
      if (HideLogSlot()) {
        Log("hide: 0x%08X refused - no enemy nearby, but its best Stealth total %d (20 %s) is below 15", id,
            20 + skill, bonus_text.c_str());
      }
    }
    return;
  }
  int rolled = 0, rolls = 1;
  int roll = 0;
  if (h.which == rules::HideCase::kNoEnemyNearby) {
    roll = rules::HideRollUntilDc(skill, [&]() { return StealthD20(creature, &rolled); }, &rolls);
  } else {
    roll = StealthD20(creature, &rolled);
  }
  KeepStealthRoll(creature, roll);
  const int total = roll + skill;
  const bool hidden = rules::HideRollHides(total);
  const bool action = rules::HideCostsAction(h.which, bonus);
  if (action) g_hide_action[id] = HideActionSpent{CombatRoundsEnded(id), GameMs()};
  const char* key = !hidden ? (action ? "hide.below_15_action" : "hide.below_15")
                    : h.which == rules::HideCase::kNoEnemyNearby ? "hide.hidden_until_15"
                    : action                                      ? "hide.hidden_action"
                                                                  : "perception.hidden_search";
  const std::string rolls_text = std::to_string(rolls) + (rolls == 1 ? " roll" : " rolls");
  std::string line = PlayerText(key, {{"total", std::to_string(total)}, {"roll", std::to_string(roll)},
                                      {"bonus", bonus_text}, {"rolls", rolls_text}});
  if (roll != rolled && rolls == 1) {
    line = PlayerText("perception.reliable_talent", {{"line", line}, {"rolled", std::to_string(rolled)}});
  }
  TellPlayer(id, line);
  if (hidden) {
    g_not_hidden.erase(id);
  } else {
    LeaveStealthMode(creature);
  }
  if (HideLogSlot()) {
    char how[96] = "";
    if (h.which == rules::HideCase::kNoEnemyNearby) {
      sprintf_s(how, "rolled until 15: d20 %d (%d roll%s)", roll, rolls, rolls == 1 ? "" : "s");
    } else {
      sprintf_s(how, "one roll: d20 %d%s", roll, roll != rolled ? " (Reliable Talent)" : "");
    }
    Log("hide: 0x%08X %s - Stealth %s %s = %d: %s; %s%s%s%s%s", id, hidden ? "hidden" : "NOT hidden", how,
        bonus_text.c_str(), total, hidden ? "15 or more" : "below 15, out of stealth mode", CaseWords(h.which),
        action ? " - its action this round (no attacks until its next round; a second Hide refused)" : "",
        bonus && h.which == rules::HideCase::kInCombat ? " - Cunning Action: a Bonus Action, not its action" : "",
        h.hidden.empty() ? "" : "; enemies: ", h.hidden.c_str());
  }
  if (action) StopOwnAttacks(creature, HideActionStop());  // its own line is silent: the roll's line says it
  if (hidden) {
    const int checked = PerceiveHiderNow(creature);
    if (LogSlot()) {
      Log("stealth: 0x%08X hides - %d creature(s) in its area check for it now (#129: as Hide in Plain Sight)", id,
          checked);
    }
  }
}

void SetStealthMode(void* creature, uint8_t mode) {
  // A ranged Snuff (light_sources.cpp, 0.39.1; owner: "would it be possible with
  // 'snuff' to maintain stealth if it is performed while in stealth?"): its
  // attack doesn't take the hider out of stealth mode. 0.39.2 (owner: "I can't
  // turn off stealth mode now" - a mark kept in a saved game held every stealth
  // change back): only the engine's own attack path is held back - never one
  // through ToggleMode (the player's button, a script's find) - and the mark
  // lasts 30 s. Who tried is logged (the first few). 0.39.3 (owner: "once a
  // light source is snuffed while in stealth I can no longer toggle off the
  // stealth"): CNWSCreature::SetActivity clears the stealth activity bit (+0x8e0
  // bit 0) before it asks for stealth off, so a kept hider was hiding with the
  // activity off - and the stealth button, finding it off, had nothing to turn
  // off. The bit is set back with it.
  if (creature && mode != 1 && Hiding(creature) && Snuffing(creature) && !FromToggleMode()) {
    constexpr size_t kCreatureActivities = 0x8e0;  // uint32: bit 0 stealth (SetActivity / ActivityManager)
    SetField<uint32_t>(creature, kCreatureActivities, Field<uint32_t>(creature, kCreatureActivities) | 1u);
    static int told = 0;
    if (told < 6) {
      ++told;
      uintptr_t offset = 0;
      const char* where = ExportContaining(reinterpret_cast<uintptr_t>(_ReturnAddress()), &offset);
      Log("stealth: 0x%08X snuffing a light - kept hidden (stealth off asked from %s+0x%llx)", IdOf(creature),
          where ? where : "?", static_cast<unsigned long long>(offset));
    }
    return;
  }
  if (creature && mode == 1 && !Hiding(creature)) {  // a new hide: no find, no snuff mark yet
    engine::SetLocalInt(creature, "nwn5e_found_out", 0);
    engine::SetLocalInt(creature, "nwn5e_snuffing", 0);
  }
  const bool starts = creature && mode == 1 && !Hiding(creature);
  g_set_stealth_mode(creature, mode);
  if (!creature) return;
  const uint32_t id = IdOf(creature);
  if (mode != 1) g_hide_refused.erase(id);
  if (starts && engine::AreaOf(creature) && Hiding(creature) && HideStartRulesOn(creature)) {
    StartHide2024(creature);  // #195: refused, or its roll against 15
  } else if (starts && engine::AreaOf(creature)) {
    RollStealth(creature, "starts hiding");
    const int checked = PerceiveHiderNow(creature);
    if (LogSlot()) {
      Log("stealth: 0x%08X hides - %d creature(s) in its area check for it now (#129: as Hide in Plain Sight)", id,
          checked);
    }
  } else if (starts || mode != 1) {
    // Stopped hiding, or being placed (a loaded game restores the mode before
    // the creature is in its area): the next 6 s update rolls if it hides.
    g_stealth_roll.erase(id);
    g_not_hidden.erase(id);  // #195: placed or stopped - no refusal carried over
    g_hide_refused.erase(id);
  }
  if (mode != 1) {
    for (auto it = g_told.begin(); it != g_told.end();) it = static_cast<uint32_t>(it->first) == id ? g_told.erase(it) : ++it;
  }
}

// #129 B (the owner, 2026-11-03: "do A and B now before I continue with the matrix"): an attack from hiding is
// rolled hidden, and the hide ends after its roll - the 2024 Hide (rules::WhenAttackEndsHide). Each swing's
// CNWSCreature::ResolveAttack calls ActivityManager(4) before its roll, which turns the stealth activity off
// (SetActivity -> SetStealthMode(0)) - NWN's way, the roll then made in plain view. Here that call leaves the stealth
// activity (marked left alone for the call: +0x8E4 bit 0, as ActivityManager reads it), and once ResolveAttack is
// done - its roll (Advantage while the target can't see the hider: rules_advantage.cpp) and damage - the hide ends
// by SetActivity(stealth, 0).
void ActivityManager(void* creature, uint32_t action) {
  // #132 (owner, 2026-11-04: "go with your recommendations" - A): a grenade thrown from hiding keeps the hide (2024:
  // its target saves, no attack roll). The item cast's ActivityManager(1) turns the stealth activity off unless it is
  // left alone (+0x8E4 bit 0, as above for an attack) - left alone for that call; the rest (combat modes) as NWN's.
  if (creature && action == kActivityForCast && t_grenade_throw &&
      rules::ThrowKeepsHiding(Hiding(creature), true, true) &&
      (Field<uint32_t>(creature, kCreatureActivityBits) & kActivityStealth)) {
    const uint32_t left = Field<uint32_t>(creature, kCreatureActivitiesLeft);
    SetField<uint32_t>(creature, kCreatureActivitiesLeft, left | kActivityStealth);
    g_activity_manager(creature, action);
    SetField<uint32_t>(creature, kCreatureActivitiesLeft, left);
    // Once a throw (the call comes each tick while the cast runs): 3 s apart per thrower.
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now().time_since_epoch()).count();
    int64_t& last = g_throw_logged[IdOf(creature)];
    if (now - last > 3000 && LogSlot()) {
      last = now;
      Log("stealth: 0x%08X throws a grenade from hiding - still hidden (2024: a save, no attack roll; #132)%s",
          IdOf(creature), Hiding(creature) ? "" : " - NOT hidden: the engine ended it anyway");
    }
    return;
  }
  // 2026-11-09 (owner: "go with A"): a spell without a Verbal component cast from hiding keeps the hide - its
  // cast's ActivityManager(1) leaves the stealth activity alone, as a grenade's.
  // #9 (2026-11-23, attack_ends_hiding): a Verbal one keeps it too while it's cast, and it ends right after its impact
  // script (ScriptStarted, below) - its attack roll made hidden.
  const int spell = action == kActivityForCast && !t_grenade_throw ? CastingSpellNow() : -1;
  rules::HideActFacts cast;
  cast.on = HideRuleOn();
  cast.hiding = creature && Hiding(creature);
  cast.act = rules::HideAct::kCast;
  // A spell's later use (Heat Metal's Again, Spiritual Weapon's Strike ...) isn't a cast: no Verbal component.
  cast.verbal = spell >= 0 && !rules::SpellRowIsALaterUse(spell) && g_spells_without_verbal.count(spell) == 0;
  cast.without_verbal = creature && CastWithoutVerbal(creature);
  const rules::HideAfter after_cast = rules::HideAfterAct(cast);
  static const std::vector<std::string> impacts = GameTableColumn("spells", "ImpactScript");
  const std::string impact = spell >= 0 && static_cast<size_t>(spell) < impacts.size() ? impacts[spell] : "";
  if (creature && spell >= 0 && g_spell_components_read && after_cast == rules::HideAfter::kEndsAfter &&
      !impact.empty() && impact != "****" && (Field<uint32_t>(creature, kCreatureActivityBits) & kActivityStealth)) {
    const uint32_t left = Field<uint32_t>(creature, kCreatureActivitiesLeft);
    SetField<uint32_t>(creature, kCreatureActivitiesLeft, left | kActivityStealth);
    g_activity_manager(creature, action);
    SetField<uint32_t>(creature, kCreatureActivitiesLeft, left);
    CastReveal& reveal = g_cast_reveal[IdOf(creature)];
    if (reveal.spell != spell || NowMs() - reveal.at > 10000) {
      reveal.spell = spell;
      reveal.impact = impact;
      for (char& c : reveal.impact) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
      reveal.at = NowMs();
      if (LogSlot()) {
        Log("stealth: 0x%08X casts spell %d from hiding - a Verbal component: hidden through its cast, out of hiding "
            "after its impact (%s; the 2024 Hide)", IdOf(creature), spell, reveal.impact.c_str());
      }
    }
    return;
  }
  if (creature && spell >= 0 && g_spell_components_read && after_cast == rules::HideAfter::kStays &&
      (Field<uint32_t>(creature, kCreatureActivityBits) & kActivityStealth)) {
    const uint32_t left = Field<uint32_t>(creature, kCreatureActivitiesLeft);
    SetField<uint32_t>(creature, kCreatureActivitiesLeft, left | kActivityStealth);
    g_activity_manager(creature, action);
    SetField<uint32_t>(creature, kCreatureActivitiesLeft, left);
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now().time_since_epoch()).count();
    int64_t& last = g_cast_logged[IdOf(creature)];
    if (now - last > 3000 && LogSlot()) {
      last = now;
      // Why it stays: a spell's later use (not a cast), a cast without its Verbal component (Subtle Spell's hook), or a
      // spell with none.
      const char* const why = rules::SpellRowIsALaterUse(spell) ? "a later use of the spell, not a cast: still hidden"
                              : cast.without_verbal ? "cast without its Verbal component (Subtle Spell): still hidden"
                                                    : "no Verbal component, still hidden";
      Log("stealth: 0x%08X %s spell %d from hiding - %s (2024's Hide)%s", IdOf(creature),
          rules::SpellRowIsALaterUse(spell) ? "uses" : "casts", spell, why,
          Hiding(creature) ? "" : " - NOT hidden: the engine ended it anyway");
    }
    return;
  }
  if (!creature || action != kActivityForAttack || !HideRuleOn() ||
      rules::WhenAttackEndsHide(Hiding(creature), true) != rules::HideAtAttack::kEndsAfterRoll ||
      !(Field<uint32_t>(creature, kCreatureActivityBits) & kActivityStealth)) {
    g_activity_manager(creature, action);
    return;
  }
  const uint32_t left = Field<uint32_t>(creature, kCreatureActivitiesLeft);
  SetField<uint32_t>(creature, kCreatureActivitiesLeft, left | kActivityStealth);
  g_activity_manager(creature, action);
  SetField<uint32_t>(creature, kCreatureActivitiesLeft, left);
  g_hide_ends_after_attack.insert(IdOf(creature));
}

// 2026-11-09 (A): the served spells.2da's spells (UserType 1 - not a feat's or a creature's power, NWN's for those)
// without a Verbal component (rules::SpellHasVerbal on VS), once.
void ReadSpellComponents(void* /*rules*/, bool /*reload*/) {
  if (g_spell_components_read) return;
  std::string bytes, why, error;
  data::TwoDA table;
  if (!ReadGameResource("spells", ee::kResourceType2da, &bytes, &why) || !data::ParseTwoDA(bytes, &table, &error)) {
    Log("SKIP stealth: spells.2da not read (%s%s) - every cast ends stealth mode", why.c_str(), error.c_str());
    return;
  }
  size_t vs = table.columns.size(), user_type = table.columns.size();
  for (size_t i = 0; i < table.columns.size(); ++i) {
    if (table.columns[i] == "VS") vs = i;
    if (table.columns[i] == "UserType") user_type = i;
  }
  if (vs == table.columns.size() || user_type == table.columns.size()) {
    Log("SKIP stealth: spells.2da has no VS or UserType column - every cast ends stealth mode");
    return;
  }
  for (size_t row = 0; row < table.rows.size(); ++row) {
    const std::vector<std::string>& values = table.rows[row];
    if (vs < values.size() && user_type < values.size() && values[user_type] == "1" &&
        !rules::SpellHasVerbal(values[vs])) {
      g_spells_without_verbal.insert(static_cast<int>(row));
    }
  }
  g_spell_components_read = true;
  Log("stealth: %zu of %zu spells.2da rows are spells with no Verbal component - cast from hiding, they keep the "
      "hide",
      g_spells_without_verbal.size(), table.rows.size());
}

// #132: the item cast marks a grenade's throw for ActivityManager (above) while it runs.
uint32_t AIActionItemCastSpell(void* creature, void* node) {
  const bool outer = t_grenade_throw;
  t_grenade_throw = GrenadesFaithful() && IsGrenadeCast(node);
  const uint32_t result = g_item_cast_spell(creature, node);
  t_grenade_throw = outer;
  return result;
}

void ResolveAttack(void* creature, uint32_t target, int attacks, int animation) {
  const int64_t start = NowMs();
  g_resolve_attack(creature, target, attacks, animation);
  if (!creature || g_hide_ends_after_attack.erase(IdOf(creature)) == 0 || !Hiding(creature)) return;
  // #33 T3: a Sneak Attack that took Supreme Sneak's Stealth Attack - the hide decided at the round's end.
  rules::HideActFacts attack;
  attack.hiding = true;
  const auto stealth = g_stealth_attack.find(IdOf(creature));
  attack.stealth_attack = stealth != g_stealth_attack.end() && stealth->second >= start;
  if (rules::HideAfterAct(attack) == rules::HideAfter::kAtTurnEnd) {
    g_turn_end_hide.insert(IdOf(creature));
    TellPlayer(IdOf(creature), PlayerText("hide_end.stealth_attack"));
    if (LogSlot()) {
      Log("stealth: 0x%08X attacked 0x%08X from hiding with Stealth Attack (Supreme Sneak) - hidden still; decided at "
          "its round's end (Three-Quarters or Total Cover)", IdOf(creature), target);
    }
    return;
  }
  static const auto set_activity = reinterpret_cast<SetActivityFn>(EngineExport(kSetActivity));
  if (set_activity) set_activity(creature, static_cast<int>(kActivityStealth), 0);
  TellPlayer(IdOf(creature), PlayerText("hide_end.attack"));
  if (LogSlot()) {
    Log("stealth: 0x%08X attacked 0x%08X from hiding - the roll made hidden, out of stealth mode after it (the 2024 "
        "Hide)%s", IdOf(creature), target, Hiding(creature) ? " - STILL hiding: the engine kept it" : "");
  }
}

// #9: out of hiding just after what's running now (a script's DelayCommand), the player told `line`.
void RevealAfter(void* creature, const std::string& line, const char* why) {
  g_revealed[IdOf(creature)] = NowMs();
  RunScriptChunk("DelayCommand(0.0, SetActionMode(OBJECT_SELF, ACTION_MODE_STEALTH, FALSE));", IdOf(creature));
  TellPlayer(IdOf(creature), line);
  if (LogSlot()) Log("stealth: 0x%08X %s - out of hiding right after it (the 2024 Hide)", IdOf(creature), why);
}

// #9: a Verbal cast from hiding - out of hiding once its impact script runs (its attack roll, if any, made hidden).
void ScriptStarted(uint32_t self, const char* name, uint32_t length) {
  if (g_cast_reveal.empty()) return;
  const auto it = g_cast_reveal.find(self);
  if (it == g_cast_reveal.end()) return;
  if (NowMs() - it->second.at > 15000) {  // never came (an interrupted cast): no cast, still hidden
    g_cast_reveal.erase(it);
    return;
  }
  const std::string& impact = it->second.impact;
  if (impact.empty() || impact.size() != length) return;
  for (uint32_t i = 0; i < length; ++i) {
    if (static_cast<char>(tolower(static_cast<unsigned char>(name[i]))) != impact[i]) return;
  }
  const int spell = it->second.spell;
  g_cast_reveal.erase(it);
  void* creature = CreatureById(self);
  if (!creature || !Hiding(creature)) return;
  char why[96];
  sprintf_s(why, "cast spell %d (a Verbal component), its impact running", spell);
  RevealAfter(creature, PlayerText("hide_end.cast_aloud", {{"spell", SpellNameOf(spell)}}), why);
}

// #9 (owner's HE-1, 2026-11-23): a cast nwn5e carries out itself ends the hide as any Verbal cast. The hide's Verbal
// check lives in ActivityManager(1), which only the engine's cast action (AIActionCastSpell) calls: a Bonus Action
// spell cast through its feat's use (rules_spells2024.cpp's order guard, rules_cantrips.cpp's) and Spiritual Weapon
// at a spot (carried out with no cast at all) never reached it - HE-1's log had no "casts spell ... from hiding" line,
// and the hide ended only on the first strike's attack roll. `spell` the row cast (its VS, its name); `impact_row`
// the row whose impact script runs for it (-1: none - out of hiding at once).
void OwnCastFromHidingNow(void* creature, int spell, int impact_row) {
  if (!creature || spell < 0 || !g_spell_components_read) return;
  rules::HideActFacts cast;
  cast.on = HideRuleOn();
  cast.hiding = Hiding(creature);
  cast.act = rules::HideAct::kCast;
  // A spell's later use (Heat Metal's Again, Spiritual Weapon's Strike ...) isn't a cast: no Verbal component.
  cast.verbal = !rules::SpellRowIsALaterUse(spell) && g_spells_without_verbal.count(spell) == 0;
  cast.without_verbal = CastWithoutVerbal(creature);
  static const std::vector<std::string> impacts = GameTableColumn("spells", "ImpactScript");
  std::string impact = impact_row >= 0 && static_cast<size_t>(impact_row) < impacts.size() ? impacts[impact_row] : "";
  if (impact == "****") impact.clear();
  for (char& c : impact) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
  const rules::OwnCastHideEnd end = rules::OwnCastEndsHide(cast, !impact.empty() && g_script_start_heard);
  if (end == rules::OwnCastHideEnd::kNone) return;
  const uint32_t id = IdOf(creature);
  if (end == rules::OwnCastHideEnd::kAfterImpact) {
    CastReveal& reveal = g_cast_reveal[id];
    reveal.spell = spell;
    reveal.impact = impact;
    reveal.at = NowMs();
    if (LogSlot()) {
      Log("stealth: 0x%08X casts spell %d from hiding (nwn5e's own cast, its impact %s) - a Verbal component: out of "
          "hiding after its impact (the 2024 Hide)", id, spell, impact.c_str());
    }
    return;
  }
  char why[96];
  sprintf_s(why, "cast spell %d (a Verbal component; nwn5e's own cast, no impact script)", spell);
  RevealAfter(creature, PlayerText("hide_end.cast_aloud", {{"spell", SpellNameOf(spell)}}), why);
}

int StealthDetection(void* creature, void* target, int spot, int* seen, int* heard, int flag) {
  void* outer_roller = t_roller;
  const int outer_die = t_die;
  t_roller = creature;
  t_die = -1;
  const int result = g_stealth_detection(creature, target, spot, seen, heard, flag);
  t_roller = outer_roller;
  t_die = outer_die;
  return result;
}

// The 6 s dice: the kept Stealth roll; one Perception die for Spot and Listen.
bool StealthDice(uintptr_t caller, int count, int sides, int* result) {
  if (!t_roller || count != 1) return false;
  int index = -1;
  for (int i = 0; i < 5; ++i) {
    if (g_stealth_dice[i] && caller == g_stealth_dice[i]) index = i;
  }
  if (index < 0) return false;
  void* creature = t_roller;
  if (index <= 1) {  // Hide / Move Silently
    const auto kept = g_stealth_roll.find(IdOf(creature));
    *result = kept != g_stealth_roll.end() ? kept->second : RollStealth(creature, "is hiding without a roll (loaded)");
    return true;
  }
  if (t_die < 0) {
    const bool worse = !CheckDisadvantage(creature).empty();  // SK11: passive 5, or the lower of two d20s
    t_die = rules::PassiveCheckBase(worse);
    if (Searching(creature)) {
      const int first = RollEngineDice(1, 20);
      t_die = rules::KeptCheckD20(first, worse ? RollEngineDice(1, 20) : 0, 0, worse ? 1 : 0);
      t_die = ReliableTalentRoll(creature, ee::kSkillSpot, t_die);  // Rogue R9: Perception
    }
  }
  (void)sides;
  *result = t_die;
  return true;
}

// The detection checks ask whether the observer searches only to halve its
// skill when it doesn't: 2024's passive Perception is the whole modifier.
uint8_t GetDetectMode(void* creature) {
  const uintptr_t caller = reinterpret_cast<uintptr_t>(_ReturnAddress());
  if (g_listen_code.Contains(caller) || g_spot_code.Contains(caller)) return 1;
  return g_detect_mode(creature);
}

int GetFavoredEnemyBonus(void* stats, void* creature) {
  const uintptr_t caller = reinterpret_cast<uintptr_t>(_ReturnAddress());
  if (g_listen_code.Contains(caller) || g_spot_code.Contains(caller)) {
    t_scored = true;  // the check got as far as its score
    return 0;
  }
  return g_favored_enemy(stats, creature);
}

int ListenSizeTerm(int hider_size) {
  switch (hider_size) {
    case 1: return -8;
    case 2: return -4;
    case 4: return 4;
    case 5: return 8;
    default: return 0;
  }
}

int SpotSizeTerm(int difference) {
  if (difference <= -2) return -8;
  if (difference == -1) return -4;
  if (difference == 1) return 4;
  if (difference >= 2) return 8;
  return 0;
}

// G: the light where a hider stands - 0 dark, 1 dim, 2 bright (also: unknown).
constexpr const char* kVarLightLevel = "nwn5e_light_level";  // stealth_watch.cpp writes it, + 1
constexpr int kFeatDarkvision = 228;
constexpr float kDarkvisionMetres = 18.0f;  // 60 feet

bool LightRule() { return g_config.stealth_light; }

int HiderLight(void* hider) {
  const int stored = engine::GetLocalInt(hider, kVarLightLevel) - 1;
  return stored < 0 ? 2 : stored;
}

bool HasDarkvisionVisual(void* object) {
  const int count = Field<int32_t>(object, 0x168);
  const uint8_t* list = Field<const uint8_t*>(object, 0x160);
  if (!list || count <= 0 || count > 256) return false;
  for (int i = 0; i < count; ++i) {
    if (*reinterpret_cast<const uint16_t*>(list + 0x20 * i) == 182) return true;
  }
  return false;
}

// Darkvision reaching the hider: it sees the dark as dim.
bool SeesInDark(void* observer, void* hider) {
  void* stats = StatsOf(observer);
  if (!(stats && engine::HasFeat(stats, kFeatDarkvision)) && !HasDarkvisionVisual(observer)) return false;
  const float dx = Field<float>(hider, ee::kObjectPositionX) - Field<float>(observer, ee::kObjectPositionX);
  const float dy = Field<float>(hider, ee::kObjectPositionY) - Field<float>(observer, ee::kObjectPositionY);
  return dx * dx + dy * dy <= kDarkvisionMetres * kDarkvisionMetres;
}

// The reach of the brightest light it carries itself (its light effects 153-180:
// 5 x (1 + (row - 153) % 4) m), 0 if none.
int CarriedLightRadiusOf(void* object) {
  const int count = Field<int32_t>(object, 0x168);
  const uint8_t* list = Field<const uint8_t*>(object, 0x160);
  if (!list || count <= 0 || count > 256) return 0;
  int radius = 0;
  for (int i = 0; i < count; ++i) {
    const int id = *reinterpret_cast<const uint16_t*>(list + 0x20 * i);
    if (id >= 153 && id <= 180) radius = (std::max)(radius, 5 * (1 + (id - 153) % 4));
  }
  return radius;
}

// What the hider's carried light gives a watcher: +2 per 5 m of its reach.
int CarriedLightTerm(void* hider) {
  if (!LightRule() || !hider || !Hiding(hider)) return 0;
  return rules::CarriedLightSpotBonus(CarriedLightRadiusOf(hider));
}

// What the hider's light does to this observer's sight: 0, -5 (dim), or unseen. #9 (2026-11-22): in darkness inside
// the observer's cone as light drew it (it reaches through the dark to a lit patch: "a contiguous slice of
// detectability"), -5 as in dim light (rules::HiderLightTerm).
constexpr int kUnseen = rules::kLightUnseen;
int LightTerm(void* observer, void* hider) {
  if (!LightRule() || !hider || !Hiding(hider)) return 0;
  // #39 build 2c (Q2 A): Fog Cloud is Heavily Obscured - a hider in it, or an observer in it, unseen.
  if (InFogCloud(hider) || (observer && InFogCloud(observer))) return kUnseen;
  const int level = HiderLight(hider);
  bool inside = false;
  if (level == 0 && observer && LightDrawnCones()) {
    float metres = 0.0f, reach = 0.0f;
    inside = DrawnConeSees(observer, hider, &metres, &reach) == 1;
  }
  return rules::HiderLightTerm(level, level == 0 && observer && SeesInDark(observer, hider), inside);
}

int PerceptionSkill(const SkillQuery& query, int value) {
  const uintptr_t caller = query.caller;
  if (!caller || query.base_only) return value;
  void* creature = CreatureOf(query.stats);
  if (!creature) return value;
  if (caller == g_listen_zero_test || caller == g_spot_zero_test) {  // the hider's stealth
    // No hide: noticed (hiding_needs_15's below 15; #195's refused Hide or roll below 15, until stealth mode is off).
    if (g_not_hidden.count(IdOf(creature))) return 0;
    return value == 0 ? 1 : value;  // a total of 0 can hide (a 3e ranks rule)
  }
  if (caller == g_listen_hider_skill) return value + ListenSizeTerm(Field<int32_t>(creature, ee::kCreatureSize));
  if (caller == g_spot_hider_skill && t_observer) {
    return value + SpotSizeTerm(Field<int32_t>(creature, ee::kCreatureSize) - Field<int32_t>(t_observer, ee::kCreatureSize));
  }
  if (caller == g_spot_skill[0] || caller == g_spot_skill[1]) {
    const int light = t_target ? LightTerm(creature, t_target) : 0;  // G: dim light, -5
    const int carried = t_target ? CarriedLightTerm(t_target) : 0;   // its own light: +2 per 5 m
    // 2026-11-29 (ties): + kMeetsTheDc - the engine finds a hider on a higher total only, 2024 on an equal one.
    return (InCombat(creature) ? value + 10 : value) + (light == kUnseen ? 0 : light) + carried + rules::kMeetsTheDc;
  }
  if (caller == g_listen_skill[0] || caller == g_listen_skill[1]) {
    // The engine takes 10 off in combat; + kMeetsTheDc, as for sight.
    return (InCombat(creature) ? value + 10 : value) + rules::kMeetsTheDc;
  }
  return value;
}

// SK5 B: a hider in front of the observer within 2 m, nothing between them.
constexpr float kUpCloseMetres = 2.0f;

bool ClearLine(void* from, void* to) {
  void* area = engine::AreaOf(from);
  if (!area || engine::AreaOf(to) != area || !E().walkable_line || !E().static_line) return false;
  const float ax = Field<float>(from, ee::kObjectPositionX);
  const float ay = Field<float>(from, ee::kObjectPositionY);
  const float az = Field<float>(from, ee::kObjectPositionZ);
  const float bx = Field<float>(to, ee::kObjectPositionX);
  const float by = Field<float>(to, ee::kObjectPositionY);
  if (E().walkable_line(area, ax, ay, bx, by) != 1) return false;
  uint32_t blocker = ee::kObjectInvalid;
  return E().static_line(area, ax, ay, bx, by, az + 0.5f, az + 1.6f, 0.05f, ee::kObjectInvalid, &blocker, 1, nullptr,
                         0) == 1;
}

bool FoundUpClose(void* observer, void* hider, float* metres) {
  const float dx = Field<float>(hider, ee::kObjectPositionX) - Field<float>(observer, ee::kObjectPositionX);
  const float dy = Field<float>(hider, ee::kObjectPositionY) - Field<float>(observer, ee::kObjectPositionY);
  const float fx = Field<float>(observer, ee::kObjectOrientationX);
  const float fy = Field<float>(observer, ee::kObjectOrientationY);
  *metres = sqrtf(dx * dx + dy * dy);
  return rules::InFrontWithin(dx, dy, fx, fy, kUpCloseMetres) && ClearLine(observer, hider);
}

// E: is the hider inside the observer's vision cone?
bool InVisionCone(void* observer, void* hider, int degrees) {
  const float dx = Field<float>(hider, ee::kObjectPositionX) - Field<float>(observer, ee::kObjectPositionX);
  const float dy = Field<float>(hider, ee::kObjectPositionY) - Field<float>(observer, ee::kObjectPositionY);
  return rules::WithinVisionCone(dx, dy, Field<float>(observer, ee::kObjectOrientationX),
                                 Field<float>(observer, ee::kObjectOrientationY), static_cast<float>(degrees));
}

// A sight check against a hiding player character, told to the player (once,
// and again when the result changes): a searcher's d20 or a calm look's passive
// score (its Spot die +0x7c6: the d20, or 10 / 5) and its Perception. Only a
// hostile's; one that finds the character takes it out of stealth mode (F).
void TellCheck(void* observer, void* hider, int found, bool searching, bool up_close, bool scored) {
  const uint64_t key = static_cast<uint64_t>(IdOf(observer)) << 32 | IdOf(hider);
  const auto it = g_told.find(key);
  if (it != g_told.end() && it->second == found) return;
  g_told[key] = found;
  const bool player = IsPlayer(hider);
  if (!player && !found) return;  // a henchman: told only when it is found
  void* stats = StatsOf(observer);
  const int skill = stats && E().skill_rank ? static_cast<int8_t>(E().skill_rank(stats, ee::kSkillSpot, nullptr, 0)) : 0;
  const int die = Field<uint8_t>(observer, 0x7c6);
  char how[160];
  if (player && found && t_look_clearly && observer == t_look_observer && hider == t_look_hider) {
    // #197: seen clearly (only ever the hiding player character) - no contest of totals to show.
    const std::string line = PlayerText("perception.sees_you_clearly");
    std::string safe;  // into a script's string literal: no quote or backslash
    for (char c : line) {
      if (c != '"' && c != '\\') safe += c;
    }
    _snprintf_s(how, sizeof(how), _TRUNCATE, "%s", safe.c_str());
  } else if (up_close) {
    sprintf_s(how, player ? "is right in front of you" : "is right in front of it");
  } else if (searching) {
    sprintf_s(how, "searches (Perception d20 %d %+d)", die, skill);
  } else {
    // 2026-11-29 (owner: "go with your recommendations" - CV3-5's "passive perception was not enough to see me?"):
    // both totals the look weighs (SpotTotals), found when its total equals or exceeds yours.
    int perception = 0, stealth = 0;
    bool unseen = false;
    // Only a look the engine scored (not one its sight range or line decided first): the totals are what it weighed.
    if (scored && SpotTotals(observer, hider, &perception, &stealth, &unseen) && !unseen) {
      std::string line =
          PlayerText(player ? "perception.looks_your_way" : "perception.looks_its_way",
                     {{"perception", std::to_string(perception)}, {"stealth", std::to_string(stealth)}});
      // Into a script's string literal: no quote or backslash from the catalogue's text, cut to the buffer.
      std::string safe;
      for (char c : line) {
        if (c != '"' && c != '\\') safe += c;
      }
      _snprintf_s(how, sizeof(how), _TRUNCATE, "%s", safe.c_str());
    } else {
      sprintf_s(how, player ? "looks your way (passive Perception %d)" : "looks its way (passive Perception %d)",
                die + skill);
    }
  }
  const bool ends = found && g_config.found_ends_hiding;
  const char* leave = ends ? "DelayCommand(0.0, SetActionMode(OBJECT_SELF, ACTION_MODE_STEALTH, FALSE));"
                            " SetLocalInt(OBJECT_SELF, \"nwn5e_found_exit\", 1);"
                            " SetLocalInt(OBJECT_SELF, \"nwn5e_found_out\", 1);"
                          : "";
  char code[700];
  if (player) {
    sprintf_s(code,
              "object o = StringToObject(\"%x\");"
              "if (GetIsEnemy(o)) {"
              " SendMessageToPC(OBJECT_SELF, \"nwn5e: \" + GetName(o) + \" %s: %s\");"
              " %s"
              "}",
              IdOf(observer), how,
              found ? (ends ? "you are found - you are no longer hidden" : "you are found") : "you stay hidden", leave);
  } else {
    // HS2: a henchman found on its own - out of stealth until the player hides again.
    sprintf_s(code,
              "object o = StringToObject(\"%x\");"
              "if (GetIsEnemy(o)) {"
              " SendMessageToPC(GetMaster(OBJECT_SELF), \"nwn5e: \" + GetName(o) + \" %s: \" + GetName(OBJECT_SELF)"
              "  + \"%s\");"
              " %s"
              "}",
              IdOf(observer), how, ends ? " is found - out of hiding" : " is found", leave);
  }
  RunScriptChunk(code, IdOf(hider));
  if (ends) {
    const bool hostile = engine::GetLocalInt(hider, "nwn5e_found_exit") != 0;
    engine::SetLocalInt(hider, "nwn5e_found_exit", 0);
    if (LogSlot()) {
      Log("stealth: 0x%08X seen by 0x%08X - %s", IdOf(hider), IdOf(observer),
          hostile ? "a hostile: out of stealth mode (found_ends_hiding)" : "not hostile to it: stays hidden");
    }
  }
}

int Detection(DetectionFn original, bool spot, void* observer, void* target, int flag) {
  void* outer_observer = t_observer;
  void* outer_target = t_target;
  const bool outer_scored = t_scored;
  t_observer = observer;
  t_target = target;
  t_scored = false;
  int result = original(observer, target, flag);
  const bool scored = t_scored;
  t_observer = outer_observer;
  t_target = outer_target;
  t_scored = outer_scored;
  // #39 level 2 build 1a: Mind Spike - the creature it struck can't hide from its caster, and its invisibility gives
  // it nothing against it: the caster's every look and listen finds it.
  if (observer && target && MindSpikeKnows(observer, target)) {
    if (!result && LogSlot()) {
      Log("perception: 0x%08X %s 0x%08X - Mind Spike: it can't hide from its caster", IdOf(observer),
          spot ? "sees" : "hears", IdOf(target));
    }
    return 1;
  }
  if (!observer || !target || !Hiding(target)) return result;
  char up_close[128] = "";
  float metres = 0.0f;
  // D / E: a calm observer sees a hider only inside its vision cone (it can
  // hear one anywhere); searching ones see all round.
  const bool searching = Searching(observer);
  // #9: a searching one keeps a cone on its facing (search_cone); without it it sees all round, as before.
  const bool sweeping = searching && g_config.hiders_need_search && SearchConesOn();
  // #9 c: a cone drawn in slices decides - inside a drawn slice, within its length (the rows on it: the rule and the
  // drawing agree); else the cone's angle alone (calm: vision_cone, searching: search_cone, on its facing).
  float cut_metres = 0.0f, cut_reach = 0.0f;
  const int drawn = spot && g_config.hiders_need_search && (!searching || sweeping)
                        ? DrawnConeSees(observer, target, &cut_metres, &cut_reach)
                        : -1;
  bool in_cone = !g_config.hiders_need_search;  // no cones at all: all round, as before
  if (g_config.hiders_need_search) {
    if (drawn >= 0) {
      in_cone = drawn == 1;
    } else if (sweeping) {
      in_cone = InVisionCone(observer, target, g_config.search_cone);
    } else {
      in_cone = searching || InVisionCone(observer, target, g_config.vision_cone);
    }
  }
  // #9 (owner, 2026-11-22: "and if the player is outside the cone of vision they cannot be seen"): every sight check
  // of a hider - the 6 s pass, #129's at once, a search's d20, alert in combat - finds it only inside the cone as
  // drawn, and up close too (rules::HiderSeen).
  // #197: a look that sees the hider clearly (LookForHiderNow, from the stealth watch's weighing) finds it whatever the
  // Stealth total, once the engine got as far as its score (its sight range and line held): its cone, light and cover
  // below still apply.
  const bool clearly = spot && t_look_clearly && observer == t_look_observer && target == t_look_hider;
  const bool engine_saw = result != 0 || (clearly && scored);
  const bool lit_enough = !spot || LightTerm(observer, target) != kUnseen;
  if (spot && result && !in_cone) {
    if (drawn == 0) {
      sprintf_s(up_close, "; %s, outside its drawn cone or past where it is cut (%.1f m away, that slice %.0f m): unseen",
                searching ? "searching" : "calm", cut_metres, cut_reach);
    } else if (sweeping) {
      sprintf_s(up_close, "; searching, outside its %d-degree cone: unseen", g_config.search_cone);
    } else {
      sprintf_s(up_close, "; calm, outside its %d-degree cone: unseen", g_config.vision_cone);
    }
  }
  if (spot && result && in_cone && !lit_enough) sprintf_s(up_close, "; in darkness: unseen");  // G: no darkvision
  // #166 (owner, 2026-11-23: "A, and apply cover to all three"): behind Three-Quarters or Total Cover from it - its
  // eyes to the hider's six body points, walls and placeables' boxes - a hider can't be seen by it, inside its cone
  // or up close (2024 Hide: "Three-Quarters Cover or Total Cover").
  if (spot && in_cone && CoverObjectsOn()) {
    std::string by;
    const rules::Cover cover = CoverBetween(observer, target, &by, nullptr);
    if (rules::CoverHides(cover)) {
      in_cone = false;
      sprintf_s(up_close, "; behind %s from it (%s): unseen",
                cover == rules::Cover::kTotal ? "Total Cover" : "Three-Quarters Cover", by.c_str());
    }
  }
  bool close = false;
  if (spot && in_cone && !(engine_saw && lit_enough) && scored && g_config.found_up_close &&
      FoundUpClose(observer, target, &metres)) {
    close = true;
    sprintf_s(up_close, "; found up close: %.1f m in front, clear line, inside its cone", metres);
  }
  if (spot) result = rules::HiderSeen(in_cone, engine_saw, lit_enough, close) ? 1 : 0;
  if (spot && result && observer == t_look_observer && target == t_look_hider) t_look_found = true;  // #193
  if (spot && g_config.hiders_need_search && (in_cone || result) && PartyHider(target)) {
    TellCheck(observer, target, result, searching, close, scored);
  }
  // #133: where it heard a hider - a search goes there (UnseenHiderSearch).
  if (!spot && result && Hiding(target)) {
    g_heard_ms[static_cast<uint64_t>(IdOf(observer)) << 32 | IdOf(target)] = NowMs();
    g_heard_at[static_cast<uint64_t>(IdOf(observer)) << 32 | IdOf(target)] = {
        Field<float>(target, ee::kObjectPositionX), Field<float>(target, ee::kObjectPositionY),
        Field<float>(target, ee::kObjectPositionZ)};
  }
  if (!g_config.log_attacks) return result;
  const uint64_t key = (static_cast<uint64_t>(IdOf(observer)) << 32 | IdOf(target)) ^ (spot ? 1ull << 63 : 0);
  const auto it = g_noticed.find(key);
  if (it != g_noticed.end() && it->second == result) return result;
  g_noticed[key] = result;
  if ((IsPlayer(target) || IsPlayer(observer)) && LogSlot()) {
    Log("perception: 0x%08X %s 0x%08X (%s; its Stealth d20 %d; observer %s, die %d%s)", IdOf(observer),
        result ? (spot ? "sees" : "hears") : (spot ? "does not see" : "does not hear"), IdOf(target),
        scored ? "scored" : "decided before the score", Field<uint8_t>(target, ee::kCreatureHideRoll),
        Searching(observer) ? "searching" : "passive", Field<uint8_t>(observer, spot ? 0x7c6 : 0x7c7), up_close);
  }
  return result;
}

int DoListenDetection(void* observer, void* target, int flag) {
  return Detection(g_listen_detection, false, observer, target, flag);
}

int DoSpotDetection(void* observer, void* target, int flag) {
  return Detection(g_spot_detection, true, observer, target, flag);
}

std::vector<uintptr_t> Returns(const CodeRange& code, const char* target) {
  std::vector<uintptr_t> calls = FindCallsTo(code, EngineExport(target));
  for (uintptr_t& call : calls) call += kCallLength;
  return calls;
}

// #136: CNWSCreature::AddMoveToPointAction - a script's ActionMoveToLocation (ExecuteCommandMoveToPoint's call) onto a
// hider the mover doesn't see becomes #133's search (UnseenHiderMove, below). The Vector comes by pointer.
using AddMoveToPointFn = int (*)(void* creature, uint16_t group, const float* position, uint32_t area, uint32_t target,
                                 int run, float range, float timeout, int a, int b, int c, int d, int e, int f);
constexpr const char* kAddMoveToPointAction = "?AddMoveToPointAction@CNWSCreature@@QEAAHGVVector@@IIHMMHHHHHH@Z";
constexpr const char* kExecuteCommandMoveToPoint = "?ExecuteCommandMoveToPoint@CNWSVirtualMachineCommands@@QEAAHHH@Z";
AddMoveToPointFn g_add_move_to_point = nullptr;
uintptr_t g_script_move_site = 0;  // ExecuteCommandMoveToPoint's call (its return address)

}  // namespace

bool UnseenHiderMove(void* creature, const float* to);  // below

namespace {

int AddMoveToPoint(void* creature, uint16_t group, const float* position, uint32_t area, uint32_t target, int run,
                   float range, float timeout, int a, int b, int c, int d, int e, int f) {
  if (reinterpret_cast<uintptr_t>(_ReturnAddress()) == g_script_move_site && creature && position &&
      UnseenHiderMove(creature, position)) {
    return 1;  // a search instead
  }
  return g_add_move_to_point(creature, group, position, area, target, run, range, timeout, a, b, c, d, e, f);
}

}  // namespace

void InstallPerceptionRules() {
  InstallCoverObjects();  // #166: the placeables' bounds (sight, cover) - attacks and saves use them in any perception
  InstallSpellMask();     // #184: the area spells' particle masks (spell_mask.cpp: spell_mask=1, faithful)
  InstallSpellGather();   // #184 decision A: NWN's area spells leave out Total Cover (spell_gather.cpp)
  if (g_config.perception != rules::RuleVariant::kFaithful) return;
  if (g_config.stealth_light) ServeConditionalRows("light2024");  // EE's night terms zeroed: G replaces them
  g_listen_code = FunctionAt(EngineExport(ee::kDoListenDetection));
  g_spot_code = FunctionAt(EngineExport(ee::kDoSpotDetection));
  const std::vector<uintptr_t> listen = Returns(g_listen_code, ee::kGetSkillRank);
  const std::vector<uintptr_t> spot = Returns(g_spot_code, ee::kGetSkillRank);
  const std::vector<uintptr_t> dice = Returns(FunctionAt(EngineExport(ee::kDoStealthDetection)), ee::kRollDice);
  if (listen.size() != 4 || spot.size() != 4 || dice.size() != 5) {
    Log("SKIP perception: the checks' calls differ from this build's (%zu / %zu skill, %zu dice)", listen.size(),
        spot.size(), dice.size());
    return;
  }
  g_listen_zero_test = listen[0];
  g_listen_hider_skill = listen[1];
  g_listen_skill[0] = listen[2];
  g_listen_skill[1] = listen[3];
  g_spot_hider_skill = spot[0];
  g_spot_zero_test = spot[1];
  g_spot_skill[0] = spot[2];
  g_spot_skill[1] = spot[3];
  for (int i = 0; i < 5; ++i) g_stealth_dice[i] = dice[i];
  HookExport("CNWSCreature::SetStealthMode (Stealth rolled when hiding starts)", ee::kSetStealthMode,
             reinterpret_cast<void*>(&SetStealthMode), reinterpret_cast<void**>(&g_set_stealth_mode));
  if (!AddGameStartListener(&HideGameStarted)) Log("hide: SKIP clearing the Hide's round state at a game start");
  if (!HookSpellGoesOff()) Log("hide: SKIP #196 - a spell cast this round doesn't refuse a Hide in combat (no hook)");
  if (!HearItemUses()) Log("hide: #196 - item uses not heard: a potion drunk from a stack of one may count as a cast");
  HookExport("CNWSCreature::DoStealthDetection (6 s rolls: kept Stealth, passive Perception)", ee::kDoStealthDetection,
             reinterpret_cast<void*>(&StealthDetection), reinterpret_cast<void**>(&g_stealth_detection));
  HookExport("CNWSCreature::DoListenDetection (log)", ee::kDoListenDetection, reinterpret_cast<void*>(&DoListenDetection),
             reinterpret_cast<void**>(&g_listen_detection));
  HookExport("CNWSCreature::DoSpotDetection (found up close, log)", ee::kDoSpotDetection,
             reinterpret_cast<void*>(&DoSpotDetection), reinterpret_cast<void**>(&g_spot_detection));
  HookExport("CNWSCreature::GetDetectMode (whole skill when not searching)", ee::kGetDetectMode,
             reinterpret_cast<void*>(&GetDetectMode), reinterpret_cast<void**>(&g_detect_mode));
  HookExport("CNWSCreatureStats::GetFavoredEnemyBonus (none on perception)", ee::kGetFavoredEnemyBonus,
             reinterpret_cast<void*>(&GetFavoredEnemyBonus), reinterpret_cast<void**>(&g_favored_enemy));
  // #129 (0.66.7): a hide checked for at once - the engine's re-check forced for it.
  g_perception_update_code = FunctionAt(EngineExport(kDoPerceptionUpdateOnCreature));
  if (!g_perception_update_code.Valid() || !AddFeatFilter(&ForcedRecheck)) {
    Log("stealth: a hide's at-once check NOT forced (no perception update code or HasFeat filter) - "
        "it waits for each creature's next update");
  }
  // #129 B: an attack from hiding rolled hidden, the hide ending after it.
  HookExport("CNWSCreature::ActivityManager (an attack leaves stealth mode until its roll is made)", kActivityManager,
             reinterpret_cast<void*>(&ActivityManager), reinterpret_cast<void**>(&g_activity_manager));
  HookExport("CNWSCreature::ResolveAttack (an attack from hiding ends the hide after its roll)", kResolveAttack,
             reinterpret_cast<void*>(&ResolveAttack), reinterpret_cast<void**>(&g_resolve_attack));
  // 2026-11-09 (A): a spell without a Verbal component cast from hiding keeps the hide.
  if (HideRuleOn()) {
    g_script_start_heard = AddScriptStartListener(&ScriptStarted);
    if (!g_script_start_heard) {
      Log("SKIP stealth: a Verbal cast from hiding - no script hook: its hide ends as the engine's, at the cast (nwn5e's "
          "own casts at once)");
    }
  }
  if (!HookCastAction() || !OnRulesLoaded(&ReadSpellComponents)) {
    Log("SKIP stealth: the cast action or the rules load isn't hooked - every cast ends stealth mode");
  }
  // #132: a grenade thrown from hiding keeps the hide.
  HookExport("CNWSCreature::AIActionItemCastSpell (a grenade thrown from hiding keeps the hide)", kAIActionItemCastSpell,
             reinterpret_cast<void*>(&AIActionItemCastSpell), reinterpret_cast<void**>(&g_item_cast_spell));
  // #136: a script's move onto a hider the mover doesn't see (NWN's OnDamaged) becomes #133's search.
  const uintptr_t move_command = EngineExport(kExecuteCommandMoveToPoint);
  const uintptr_t add_move = EngineExport(kAddMoveToPointAction);
  const std::vector<uintptr_t> move_calls =
      move_command && add_move ? FindCallsTo(FunctionAt(move_command), add_move) : std::vector<uintptr_t>();
  if (move_calls.size() == 1) {
    g_script_move_site = move_calls[0] + 5;
    HookExport("CNWSCreature::AddMoveToPointAction (a script's move onto an unseen hider becomes a search, #136)",
               kAddMoveToPointAction, reinterpret_cast<void*>(&AddMoveToPoint),
               reinterpret_cast<void**>(&g_add_move_to_point));
  } else {
    Log("SKIP stealth #136: a script's move onto an unseen hider isn't turned (%zu calls found)", move_calls.size());
  }
  AddSkillAdjuster(&PerceptionSkill);
  AddDiceFilter(&StealthDice);
  InstallEmergencySearch();  // #9 (2026-11-23): emergency_watch.cpp
  Log("perception: Stealth once per hide, passive Perception unless searching, no size / combat / Favored Enemy "
      "terms (faithful)");
}

// #133 (owner, 2026-11-04: "go with B"; rules::UnseenHiderSearched): an AI creature's attack on a hider it doesn't
// see becomes a search - it runs to where it last heard the hider (else where the hider is as it attacks: a grenade's
// thrower, where the throw came from), in search mode, looks about and waits; NWN's AI asks again (its combat round)
// and it goes on searching until it sees the hider - found ends the hide (#129) and the attack goes ahead. True: the
// attack is dropped (action_order.cpp's AIActionAttackObject hook). The search is queued by DelayCommand, outside the
// engine's action processing; at most once a second per creature.
// #133 / #136: the search itself - `instead` names what it replaces (the log's "attack", "run to").
// #152's ordering (0.99.74; owner, 2026-11-18: "The ordering is good and B"): a creature reacting to an illusion
// carries on - the attack is dropped with no search, and the reaction's step it was on is given again (the AI's round
// may have cleared it). Its hunt is still noted (HuntingUnseenHider), so its combat isn't taken for a fight.
bool SearchForUnseenHider(void* creature, void* hider, const char* instead) {
  const uint32_t target = IdOf(hider);
  const uint32_t id = IdOf(creature);
  const int64_t now = NowMs();
  int64_t& last = g_hunt_at[id];
  if (now - last < 1000) return true;  // searching already: the attack dropped
  last = now;
  if (IllusionReactionUnderWay(id)) {
    IllusionReactionResume(id);
    int64_t& told = g_hunt_logged[id];
    if (now - told > 6000 && LogSlot()) {
      told = now;
      Log("stealth: 0x%08X would %s 0x%08X unseen - it reacts to an illusion instead (#152's ordering)", id, instead,
          target);
    }
    return true;
  }
  const auto heard = g_heard_at.find(static_cast<uint64_t>(id) << 32 | target);
  const HeardAt at = heard != g_heard_at.end()
                         ? heard->second
                         : HeardAt{Field<float>(hider, ee::kObjectPositionX), Field<float>(hider, ee::kObjectPositionY),
                                   Field<float>(hider, ee::kObjectPositionZ)};
  char code[900];
  sprintf_s(code,
            "location at = Location(GetArea(OBJECT_SELF), Vector(%.2f, %.2f, %.2f), GetFacing(OBJECT_SELF));"
            "DelayCommand(0.10, SetActionMode(OBJECT_SELF, ACTION_MODE_DETECT, TRUE));"
            "DelayCommand(0.11, ActionMoveToLocation(at, TRUE));"
            "DelayCommand(0.12, ActionPlayAnimation(ANIMATION_FIREFORGET_HEAD_TURN_LEFT));"
            "DelayCommand(0.13, ActionPlayAnimation(ANIMATION_FIREFORGET_HEAD_TURN_RIGHT));"
            "DelayCommand(0.14, ActionWait(3.0));",
            at.x, at.y, at.z);
  g_search_move[id] = {at.x, at.y, at.z, now};  // #136: its own move
  RunScriptChunk(code, id);
  int64_t& logged = g_hunt_logged[id];
  if (now - logged > 6000 && LogSlot()) {
    logged = now;
    const float dx = at.x - Field<float>(hider, ee::kObjectPositionX);
    const float dy = at.y - Field<float>(hider, ee::kObjectPositionY);
    Log("stealth: 0x%08X would %s 0x%08X unseen - it searches where it %s instead (#133/#136; %.1f m from the "
        "hider now)", id, instead, target, heard != g_heard_at.end() ? "last heard it" : "was hit from",
        sqrtf(dx * dx + dy * dy));
  }
  return true;
}

// #152's ordering: a creature that searched for a hider it can't see within the last 8 s (the AI asks each 6 s
// round) - its combat is that hunt, an investigation, not a fight with a foe it sees.
bool HuntingUnseenHider(uint32_t creature) {
  const auto found = g_hunt_at.find(creature);
  return found != g_hunt_at.end() && NowMs() - found->second < 8000;
}

bool UnseenHiderSearch(void* creature, void* node) {
  if (!creature || !node) return false;
  const uint32_t target = Field<uint32_t>(node, ee::kActionFirstParam);
  void* hider = target != ee::kObjectInvalid ? CreatureById(target) : nullptr;
  if (!hider || hider == creature ||
      !rules::UnseenHiderSearched(g_config.perception == rules::RuleVariant::kFaithful, IsPlayer(creature),
                                  Hiding(hider), engine::Sees(creature, target))) {
    return false;
  }
  return SearchForUnseenHider(creature, hider, "attack");
}

// #136 B (owner, 2026-11-06: "Go with your recommendations for 1 and 4."; rules::MoveOntoUnseenHider): a script's
// move order onto a hider the mover doesn't see - NWN's OnDamaged (nw_c2_default6) runs a creature that can't see its
// damager to the damager's exact location, a hider's grenade or its lingering patch - becomes #133's search. Its own
// search's move (the spot it went to, the last 3 s) is let through. True: the move is dropped.
namespace {
struct MoveCheck {
  void* mover;
  const float* to;
  void* hider;
  float best;
};

void FindUnseenHider(void* context, uint32_t id, void* other) {
  auto* check = static_cast<MoveCheck*>(context);
  if (!other || !Hiding(other) || !engine::IsEnemy(check->mover, id)) return;
  const float dx = check->to[0] - Field<float>(other, ee::kObjectPositionX);
  const float dy = check->to[1] - Field<float>(other, ee::kObjectPositionY);
  const float distance = sqrtf(dx * dx + dy * dy);
  if (distance >= check->best ||
      !rules::MoveOntoUnseenHider(g_config.perception == rules::RuleVariant::kFaithful, IsPlayer(check->mover), true,
                                  engine::Sees(check->mover, id), distance)) {
    return;
  }
  check->best = distance;
  check->hider = other;
}
}  // namespace

// #9 (stealth_watch.cpp's light-shortened slices): how far its darkvision reaches - feat 228 or the darkvision
// visual 182: kDarkvisionMetres; 0 without.
float DarkvisionReach(void* creature) {
  void* stats = creature ? StatsOf(creature) : nullptr;
  return (stats && engine::HasFeat(stats, kFeatDarkvision)) || (creature && HasDarkvisionVisual(creature))
             ? kDarkvisionMetres
             : 0.0f;
}

// #9 (stealth_watch.cpp's glances): where `observer` last heard `hider`, if it has.
bool HeardSpot(uint32_t observer, uint32_t hider, float* x, float* y) {
  const auto heard = g_heard_at.find(static_cast<uint64_t>(observer) << 32 | hider);
  if (heard == g_heard_at.end()) return false;
  *x = heard->second.x;
  *y = heard->second.y;
  return true;
}

// #9's emergency search (emergency_watch.cpp): where and when (NowMs) `observer` last heard `hider`; false if never.
bool HeardWhen(uint32_t observer, uint32_t hider, int64_t* at, float* x, float* y, float* z) {
  const uint64_t key = static_cast<uint64_t>(observer) << 32 | hider;
  const auto heard = g_heard_at.find(key);
  const auto when = g_heard_ms.find(key);
  if (heard == g_heard_at.end() || when == g_heard_ms.end()) return false;
  *at = when->second;
  *x = heard->second.x;
  *y = heard->second.y;
  *z = heard->second.z;
  return true;
}

int64_t PerceptionNowMs() { return NowMs(); }

// #9: a spell attack rolled by a hider (rules_advantage.cpp, after its d20): out of a Verbal cast (Spiritual Weapon's
// Strike, a later strike of a spell) the hide ends right after it; inside one, at the cast's impact (ScriptStarted).
void SpellAttackFromHiding(void* caster) {
  if (!caster || !HideRuleOn() || !Hiding(caster) || g_cast_reveal.count(IdOf(caster))) return;
  const auto revealed = g_revealed.find(IdOf(caster));
  if (revealed != g_revealed.end() && NowMs() - revealed->second < 2000) return;  // its cast's impact is ending it
  rules::HideActFacts attack;
  attack.hiding = true;
  if (rules::HideAfterAct(attack) != rules::HideAfter::kEndsAfter) return;
  RevealAfter(caster, PlayerText("hide_end.attack"), "made a spell attack roll from hiding");
}

// #9 (owner's HE-1): a cast nwn5e carries out itself, from rules_spells2024.cpp and rules_cantrips.cpp - with no
// impact script (-1), or through a feat's use (its impact feat.2da's SPELLID row's script). Called before the feat's
// use; OwnCastCancelled if it wasn't used.
void OwnCastFromHiding(void* creature, int spell, int impact_row) { OwnCastFromHidingNow(creature, spell, impact_row); }
void OwnFeatCastFromHiding(void* creature, int spell, int feat) {
  static const std::vector<std::string> spell_ids = GameTableColumn("feat", "SPELLID");
  const int row = feat >= 0 && static_cast<size_t>(feat) < spell_ids.size() && !spell_ids[feat].empty() &&
                          spell_ids[feat] != "****"
                      ? atoi(spell_ids[feat].c_str())
                      : spell;
  OwnCastFromHidingNow(creature, spell, row);
}
void OwnCastCancelled(void* creature) {
  if (creature && g_cast_reveal.erase(IdOf(creature)) && LogSlot()) {
    Log("stealth: 0x%08X its cast from hiding wasn't made - still hidden", IdOf(creature));
  }
}

// #33 T3: Cunning Strike took Stealth Attack for this Sneak Attack (rules_cunning_strike.cpp).
void NoteStealthAttack(uint32_t rogue) { g_stealth_attack[rogue] = NowMs(); }

// #33 T3: the end of a Stealth Attacker's round (rules_mastery.cpp's EndCombatRound) - hidden still only behind
// Three-Quarters or Total Cover from every enemy within 30 m (the SRD names no one).
void HideOnRoundEnd(void* creature) {
  if (!creature || g_turn_end_hide.erase(IdOf(creature)) == 0 || !Hiding(creature)) return;
  struct Least {
    void* rogue;
    rules::Cover cover = rules::Cover::kTotal;
    std::string by;
    int enemies = 0;
  } least{creature};
  engine::ForEachOtherCreatureInArea(
      creature,
      [](void* context, uint32_t, void* other) {
        Least* l = static_cast<Least*>(context);
        if (engine::IsDeadOrDying(other) || !engine::IsEnemy(other, IdOf(l->rogue))) return;
        if (engine::CentreDistanceSquared(other, l->rogue) > 30.0f * 30.0f) return;
        ++l->enemies;
        std::string by;
        const rules::Cover c = CoverBetween(other, l->rogue, &by, nullptr);
        if (static_cast<int>(c) < static_cast<int>(l->cover)) {
          l->cover = rules::LessCover(l->cover, c);
          l->by = by;
        }
      },
      &least);
  if (rules::SupremeSneakKeeps(least.cover)) {
    TellPlayer(IdOf(creature), PlayerText("hide_end.stealth_attack_kept", {{"cover", CoverWords(least.cover)}}));
    if (LogSlot()) {
      Log("stealth: 0x%08X ends its round behind %s from all %d enemies within 30 m - Stealth Attack keeps the hide",
          IdOf(creature), least.cover == rules::Cover::kTotal ? "Total Cover" : "Three-Quarters Cover", least.enemies);
    }
    return;
  }
  static const auto set_activity = reinterpret_cast<SetActivityFn>(EngineExport(kSetActivity));
  if (set_activity) set_activity(creature, static_cast<int>(kActivityStealth), 0);
  TellPlayer(IdOf(creature), PlayerText("hide_end.stealth_attack_lost"));
  if (LogSlot()) {
    Log("stealth: 0x%08X ends its round with less than Three-Quarters Cover from an enemy (%s) - Stealth Attack's hide "
        "ends", IdOf(creature), least.by.empty() ? "in the open" : least.by.c_str());
  }
}

bool UnseenHiderMove(void* creature, const float* to) {
  if (IsPlayer(creature)) return false;
  // #9 (2026-11-22): nwn5e's own investigation (a noise heard, a light put out) walks to the sound itself - turned
  // into the search, that move waited behind the investigation's looks and 6 s wait at its post.
  if (rules::OwnInvestigationMove(g_config.perception == rules::RuleVariant::kFaithful,
                                  engine::GetLocalInt(creature, "nwn5e_seek"),
                                  engine::GetLocalInt(creature, "nwn5e_seek_why"))) {
    int64_t& logged = g_hunt_logged[IdOf(creature)];
    if (NowMs() - logged > 6000 && LogSlot()) {
      logged = NowMs();
      Log("stealth: 0x%08X investigates (nwn5e_seek_why %d) - its move to (%.1f, %.1f) goes ahead, not turned into a "
          "search", IdOf(creature), engine::GetLocalInt(creature, "nwn5e_seek_why"), to[0], to[1]);
    }
    return false;
  }
  const auto own = g_search_move.find(IdOf(creature));
  if (own != g_search_move.end() && NowMs() - own->second.at < 3000) {
    const float dx = to[0] - own->second.x;
    const float dy = to[1] - own->second.y;
    if (dx * dx + dy * dy < 0.25f) return false;  // its own search's move
  }
  MoveCheck check{creature, to, nullptr, 1e9f};
  engine::ForEachOtherCreatureInArea(creature, &FindUnseenHider, &check);
  return check.hider && SearchForUnseenHider(creature, check.hider, "run to");
}

// SK9 (rules_initiative.cpp) and Search: hidden = hiding with a hide that held.
bool HiddenByStealth(void* creature) {
  if (g_config.perception != rules::RuleVariant::kFaithful || !creature || !Hiding(creature)) return false;
  return !g_not_hidden.count(IdOf(creature));
}

// The wedge's colour (stealth_watch.cpp; owner, 2026-10-25: "would it be possible
// for the wedge to have different colors depending on how easy it would be for
// the enemy to spot the PC"): a calm observer's passive look at a hider, added up
// as the engine's spot check does (read from DoSpotDetection) - its passive
// Perception (10, 5 with disadvantage, + its Perception), the area's Spot
// modifier (+0x21c), +5 when it stands still, -5 when the hider does, and only at
// night (module +0x3d4 == 2, what GetIsNight reads) -5 without a light (visuals
// 153-180) or darkvision (182) on it and +10 when the hider carries a light -
// minus the hider's kept Stealth total. No size term (0.35.0, RB3): the engine
// adds one to the observer's score and PerceptionSkill cancels it on the
// hider's side, so the check weighs none - 0.34.0 added it on the hider's side
// only, 4 or 8 points off against a smaller or larger observer. SpotTotals gives
// the two totals (false when there's nothing to weigh); SpotMargin their margin
// (below).
namespace {

constexpr size_t kAreaSpotModifier = 0x21c;  // int32, the area's Spot modifier
constexpr size_t kModuleTimeOfDay = 0x3d4;    // uint8, 2 = night (GetIsNight)
constexpr size_t kObjectAnimation = 0xd8;     // uint16, what AnimationStationary is asked about
constexpr size_t kVisuals = 0x160;            // the visual effects on an object (0x20 bytes each, id first)
constexpr size_t kVisualCount = 0x168;

using StationaryFn = int (*)(void* object, uint16_t animation);
using GetModuleFn = void* (*)(void* server_app);

bool Still(void* object) {
  static const auto stationary =
      reinterpret_cast<StationaryFn>(EngineExport("?AnimationStationary@CNWSObject@@QEAAHG@Z"));
  return stationary && stationary(object, Field<uint16_t>(object, kObjectAnimation)) != 0;
}

bool Night() {
  static void** app_manager = reinterpret_cast<void**>(EngineExport(ee::kAppManager));
  static const auto get_module =
      reinterpret_cast<GetModuleFn>(EngineExport("?GetModule@CServerExoApp@@QEAAPEAVCNWSModule@@XZ"));
  if (!app_manager || !*app_manager || !get_module) return false;
  void* app = Field<void*>(*app_manager, ee::kAppManagerServerApp);
  void* module = app ? get_module(app) : nullptr;
  return module && Field<uint8_t>(module, kModuleTimeOfDay) == 2;
}

// A light visual on it (153-180); with `darkvision`, the darkvision one (182) counts too.
bool Lit(void* object, bool darkvision) {
  const int count = Field<int32_t>(object, kVisualCount);
  const uint8_t* list = Field<const uint8_t*>(object, kVisuals);
  if (!list || count <= 0 || count > 256) return false;
  for (int i = 0; i < count; ++i) {
    const int id = *reinterpret_cast<const uint16_t*>(list + 0x20 * i);
    if ((id >= 153 && id <= 180) || (darkvision && id == 182)) return true;
  }
  return false;
}

}  // namespace

bool SpotTotals(void* observer, void* hider, int* perception, int* stealth_total, bool* unseen) {
  *unseen = false;
  if (g_config.perception != rules::RuleVariant::kFaithful || !observer || !hider || !Hiding(hider)) return false;
  const auto kept = g_stealth_roll.find(IdOf(hider));
  if (kept == g_stealth_roll.end() || !E().skill_rank) return false;
  void* seer = StatsOf(observer);
  void* hid = StatsOf(hider);
  if (!seer || !hid) return false;
  const bool worse = !CheckDisadvantage(observer).empty();
  int score = rules::PassiveCheckBase(worse) + static_cast<int8_t>(E().skill_rank(seer, ee::kSkillSpot, nullptr, 0));
  if (void* area = engine::AreaOf(observer)) score += Field<int32_t>(area, kAreaSpotModifier);
  if (Still(observer)) score += 5;
  if (Still(hider)) score -= 5;
  if (LightRule()) {
    const int light = LightTerm(observer, hider);  // G replaces EE's night terms (zeroed in ruleset.2da)
    if (light == kUnseen) {
      *unseen = true;
      return true;
    }
    score += light + CarriedLightTerm(hider);
  } else if (Night()) {
    if (!Lit(observer, true)) score -= 5;
    if (Lit(hider, false)) score += 10;
  }
  *perception = score;
  *stealth_total = kept->second + static_cast<int8_t>(E().skill_rank(hid, ee::kSkillHide, nullptr, 0));
  return true;
}

// Over 0: inside its cone it sees the hider - an equal total too (2026-11-29, ties: + kMeetsTheDc, as the engine's
// check now gets it); -100 when the light hides the hider from it.
bool SpotMargin(void* observer, void* hider, int* margin) {
  int perception = 0, stealth = 0;
  bool unseen = false;
  if (!SpotTotals(observer, hider, &perception, &stealth, &unseen)) return false;
  *margin = unseen ? -100 : perception + rules::kMeetsTheDc - stealth;
  return true;
}

// #193 (owner, 2026-11-29: "red where there should be no need for a roll and the player should be detected
// immediately"): a calm hostile whose red cone holds the hider (stealth_watch.cpp) looks now, not at the engine's next
// detection: its own perception update of the hider, the stealth checks forced (#129's PerceiveHiderNow, for one
// observer) - the same check as a look on the engine's timer: its sight range and line, the passive Perception
// against the kept Stealth total, the cone as drawn, cover and light (Detection), and a find told and ending the hide
// (TellCheck, found_ends_hiding); its visible list and perception event follow. True when its sight check found it.
// #197: `clearly` - it sees the hider clearly (SeesHiderClearly): found whatever the Stealth total, a searching one's
// d20 too.
bool LookForHiderNow(void* observer, void* hider, bool clearly) {
  static const auto update = reinterpret_cast<PerceptionUpdateFn>(EngineExport(kDoPerceptionUpdateOnCreature));
  if (!update || !g_spot_detection || !observer || !hider || !Hiding(hider)) return false;
  void* outer = t_rechecked_hider;
  void* outer_observer = t_look_observer;
  void* outer_hider = t_look_hider;
  const bool outer_found = t_look_found;
  const bool outer_clearly = t_look_clearly;
  t_rechecked_hider = StatsOf(hider);
  t_look_observer = observer;
  t_look_hider = hider;
  t_look_found = false;
  t_look_clearly = clearly;
  update(observer, hider, 1);
  const bool found = t_look_found;
  t_rechecked_hider = outer;
  t_look_observer = outer_observer;
  t_look_hider = outer_hider;
  t_look_found = outer_found;
  t_look_clearly = outer_clearly;
  return found;
}

// #197 (stealth_watch.cpp's weighing, once a second): `observer` sees the hiding `hider` clearly - in its sight
// (within `sight` m, not blinded, the hider not Invisible to it, the engine's own line from its eyes clear:
// EngineLineClear) and in its cone as the sight checks read it (InConeNow: drawn, or its angle; a searching one's
// too), in bright light, with less than Three-Quarters Cover from it, not obscured to it (#195's facts,
// WatcherFacts). Only with the light rule (stealth_light): without it there is no "bright", so a contest. The hider's
// light (HideSpotNow, a script) is read only when an enemy has it in its sight and cone, then kept for the rest of
// the hider's pass (`pass`, the stealth watch's once-a-second pass) unless the hider moves a metre: so it can be up to
// a pass (1 s) behind a light put out or a Darkness landing where it stands. `metres`: how far it is.
bool SeesHiderClearly(void* observer, void* hider, float sight, int pass, float* metres) {
  static HiderSpot spot;
  static uint32_t spot_of = 0;
  static int spot_pass = -1;
  static float spot_x = 0.0f, spot_y = 0.0f;
  *metres = 0.0f;
  if (!LightRule() || !observer || !hider || !Hiding(hider)) return false;
  const float hx = Field<float>(hider, ee::kObjectPositionX), hy = Field<float>(hider, ee::kObjectPositionY);
  const float dx = hx - Field<float>(observer, ee::kObjectPositionX);
  const float dy = hy - Field<float>(observer, ee::kObjectPositionY);
  *metres = sqrtf(dx * dx + dy * dy);
  static const auto blind = reinterpret_cast<int (*)(void*)>(EngineExport(ee::kGetBlind));
  static const auto invisible = reinterpret_cast<int (*)(void*, void*, int)>(EngineExport(ee::kGetInvisible));
  if (*metres > sight || (blind && blind(observer) != 0) || (invisible && invisible(hider, observer, 0) != 0)) {
    return false;
  }
  if (!InConeNow(observer, hider) || !EngineLineClear(observer, hider)) return false;
  const float mx = hx - spot_x, my = hy - spot_y;
  if (IdOf(hider) != spot_of || pass != spot_pass || mx * mx + my * my > 1.0f) {
    spot = HiderSpot{};
    spot_of = IdOf(hider);
    spot_pass = pass;
    spot_x = hx;
    spot_y = hy;
  }
  const bool naturally_stealthy = NaturallyStealthy(hider);
  std::string by;
  const rules::HideWatcher w = WatcherFacts(observer, IdOf(observer), hider, true, true, &spot, naturally_stealthy, &by);
  return rules::SeenClearly(w, spot.light, naturally_stealthy);
}

// G (stealth_watch.cpp): a light it carries itself - a torch, a light item, the Light spell.
bool CarriesLight(void* creature) { return creature && Lit(creature, false); }
int CarriedLightRadius(void* creature) { return creature ? CarriedLightRadiusOf(creature) : 0; }

// Search's die (rules_skill_dcs.cpp), the 2024 way: a d20 when searching, else passive.
int SearchDie(void* searcher, bool worse) {
  if (Field<uint8_t>(searcher, ee::kCreatureDetectMode) == 0) return rules::PassiveCheckBase(worse);
  const int first = RollEngineDice(1, 20);
  const int kept = rules::KeptCheckD20(first, worse ? RollEngineDice(1, 20) : 0, 0, worse ? 1 : 0);
  return ReliableTalentRoll(searcher, ee::kSkillSearch, kept);  // Rogue R9
}

// #195 (extra_actions.cpp): Cunning Action's Hide running - a Bonus Action's, not held to the round's action.
void SetBonusActionHide(bool on) { t_bonus_hide = on; }
// #195 (extra_actions.cpp): the Hide that just started was refused (or rolled below 15) - stealth mode going off.
bool HideRefusedNow(void* creature) { return creature && g_hide_refused.count(IdOf(creature)) != 0; }
// #195 (extra_actions.cpp's HideHoldsAttacks, asked by round_swings.cpp): the round's action went on a Hide - no attack
// swings until a round of its own ended or 6 s went by.
bool HideActionHoldsAttacks(void* creature) {
  if (g_hide_action.empty() || !creature) return false;
  const uint32_t id = IdOf(creature);
  return g_hide_action.count(id) != 0 && !HideActionFreeNow(id);
}
