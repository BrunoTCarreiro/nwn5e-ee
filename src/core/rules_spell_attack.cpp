// SK10 (port of 1.69's rules_spell_attack.cpp; docs/EE-PORT.md E3c),
// `spell_attacks` faithful: spell attacks the 2024 way. NWN's TouchAttackMelee
// / TouchAttackRanged (one handler, ExecuteCommandDoTouchAttack) roll their
// own d20 with the melee / ranged attack bonus (asked with touch = 1) against
// touch AC, with NWN's threat and confirmation roll; ResolveAttackRoll is never
// called, so the attack-roll rules don't see it. Faithful, for a creature
// casting on a creature:
// - the bonus is the proficiency bonus + the casting ability modifier of the
//   spell being cast (the class slot or item it is cast from, as the spell DC
//   reads it, C5; a scroll's 2024 attack bonus for items) + the touch-attack
//   effect bonuses the engine adds (Bless and the like) — answered in the
//   attack-bonus hooks (rules_sheet.cpp) while the handler runs;
// - against full AC (2024 has no touch AC): the AC hook asks without touch;
// - the d20 with advantage / disadvantage as for any attack (NWN's
//   situational terms, close combat for ranged, conditions — concealment
//   too, its miss chance being gone; Halfling Luck), by the dice filter at
//   the handler's d20;
// - with crit_no_confirmation, a natural 20 is a critical hit: the
//   confirmation die passes (the spell script still decides the critical
//   damage — later).
// A caster that is not a creature (a trap, a placeable) keeps NWN's roll.
// EE: the script functions take a third argument, the attacker, so the
// caster is read from the calls, not OBJECT_SELF. NWN mode: NWN's (with the
// global attack conversion).
// #201 (owner, 2026-11-30: "go with your recommendations"; docs/PLAN.md "Cover (#166)"): a spell attack at a creature
// with Total Cover from its caster is refused, as a melee attack is - no roll, a miss given to the script, no effect on
// that target (RefusedByCover). With the cover rules' switches (cover_objects, the faithful rules); NWN mode unchanged.

#include <stdint.h>

#include <string>
#include <vector>

#include "config.h"
#include "creature.h"
#include "dice.h"
#include "ee_layout.h"
#include "effects.h"
#include "hooks.h"
#include "log.h"
#include "log_once.h"
#include "object_cover.h"
#include "saves.h"
#include "rules/spells2024.h"

int RollSpellAttackD20(void* caster, void* target, bool ranged, std::string* note);  // rules_advantage.cpp

int BlessDie(void* creature, const char* what);  // rules_spells2024.cpp (#39 2a: Bless, Bane)
// rules_spells2024.cpp (#39 2a build 3): a spell attack's hit the target's Shield would turn - its Reaction taken.
bool ShieldReaction(void* defender, void* attacker, int total, int armor_class, bool natural_twenty);
namespace {

using TouchCommandFn = int (*)(void* commands, int command, int parameters);
using TotalEffectBonusFn = int (*)(void* creature, uint8_t type, void* vs, int a3, int a4, uint8_t a5, uint8_t a6,
                                   uint8_t a7, uint8_t a8, int a9);
using ArmorClassFn = int16_t (*)(void* stats, void* attacker, int touch);

TouchCommandFn g_touch_command = nullptr;
TotalEffectBonusFn g_total_effect_bonus = nullptr;
uintptr_t g_d20_caller = 0;      // the creature path's d20
uintptr_t g_confirm_caller = 0;  // ... and its confirmation die

// The touch attack being resolved (the engine's server thread).
struct Touch {
  bool active = false;
  bool ranged = false;
  void* caster = nullptr;  // from the AC call
  void* target = nullptr;
  int bonus = 0;
  bool bonus_known = false;
  int blessing = 0;  // #39 2a: Bless's +1d4 / Bane's -1d4, rolled once a touch attack
  bool blessing_rolled = false;
  int pre_d20 = 0;          // #39 2a build 3: the d20 rolled at the AC (Shield's look), the dice's then
  bool pre_rolled = false;
  std::string pre_note;
};
Touch g_touch;
LogOnce g_logged(300);
int g_roll_lines = 0;
bool g_rolls = false;  // the 2024 roll's hooks in place (spell_attacks faithful)

// #201: Total Cover's refusal - the script stack's calls, and the last touch attack refused (caster, target).
using PopIntFn = int (*)(void* vm, int* value);
using PopObjectFn = int (*)(void* vm, uint32_t* value);
using PushIntFn = int (*)(void* vm, int value);
using PushObjectFn = int (*)(void* vm, uint32_t value);
bool g_cover_refuses = false;
void** g_vm = nullptr;
PopIntFn g_pop_int = nullptr;
PopObjectFn g_pop_object = nullptr;
PushIntFn g_push_int = nullptr;
PushObjectFn g_push_object = nullptr;
struct Refusal {
  uint32_t caster = 0;
  uint32_t target = 0;
};
Refusal g_last_refusal;

bool Faithful() { return g_config.spell_attacks == rules::RuleVariant::kFaithful; }
uint32_t IdOf(const void* object) { return Field<uint32_t>(object, ee::kObjectId); }

// #201: a spell attack at a creature with Total Cover from its caster (object_cover.cpp) is refused, as a melee attack
// is: no roll, no effect - the call's arguments (the target, then bDisplayFeedback) taken off the script's stack and 0
// (a miss) given back, so the spell's script deals nothing (no damage, no rider, no drain); nwn5e's own spells ask
// SpellAttackRefusedByCover for what a miss would still do (Acid Arrow's splash, Ice Knife's burst). Peeked first:
// with any other arguments, or a caster or target that isn't a creature, NWN's handler runs as before.
bool RefusedByCover(void* commands, int command, int parameters) {
  g_last_refusal = Refusal();
  if (!g_cover_refuses || !commands || !g_vm || !*g_vm) return false;
  if (parameters < 1 || parameters > 2) {
    static bool told = false;
    if (!told) {
      told = true;
      Log("spell attacks: a touch attack with %d arguments (expected the target and bDisplayFeedback) - Total Cover "
          "isn't refused for it (#201): +5 AC, as before", parameters);
    }
    return false;
  }
  void* vm = *g_vm;
  uint32_t target_id = ee::kObjectInvalid;
  if (!g_pop_object(vm, &target_id)) return false;
  g_push_object(vm, target_id);  // put back: only a look
  void* caster = CreatureById(Field<uint32_t>(commands, ee::kVmCommandsObjectSelf));
  void* target = CreatureById(target_id);
  if (!caster || !target) return false;
  const int spell = Field<int32_t>(caster, ee::kObjectLastSpellId);
  if (!TotalCoverRefusesSpellAttack(caster, target, spell)) return false;
  uint32_t popped = ee::kObjectInvalid;
  int feedback = 1;
  if (!g_pop_object(vm, &popped)) return false;
  if (parameters == 2 && !g_pop_int(vm, &feedback)) {
    g_push_object(vm, popped);  // not an int: NWN's handler takes it as it was
    return false;
  }
  g_push_int(vm, 0);  // a miss: no roll made
  const bool ranged = command == ee::kCommandTouchAttackRanged;
  TellSpellAttackRefused(caster, target, spell, ranged);
  g_last_refusal = Refusal{IdOf(caster), target_id};
  return true;
}

int TouchCommand(void* commands, int command, int parameters) {
  if (RefusedByCover(commands, command, parameters)) return 0;
  if (!g_rolls) return g_touch_command(commands, command, parameters);
  const Touch outer = g_touch;
  g_touch = Touch();
  g_touch.active = true;
  g_touch.ranged = command == ee::kCommandTouchAttackRanged;
  const int result = g_touch_command(commands, command, parameters);
  g_touch = outer;
  return result;
}

bool LogPlayerInvolved(void* a, void* b) {
  for (void* creature : {a, b}) {
    void* stats = creature ? StatsOf(creature) : nullptr;
    if (stats && ReadCreatureFacts(stats).is_player) return true;
  }
  return false;
}

// The dice of the touch attack: its d20, and the confirmation of a natural 20.
bool TouchDice(uintptr_t caller, int count, int sides, int* result) {
  if (!g_touch.active || count != 1 || sides != 20) return false;
  if (caller == g_confirm_caller && g_config.crit_no_confirmation) {
    *result = 1000;  // the confirmation passes: a natural 20 is a critical hit (its die is not shown)
    return true;
  }
  if (caller != g_d20_caller || !g_touch.caster || !g_touch.target) return false;
  std::string note = g_touch.pre_note;
  const int d20 = g_touch.pre_rolled ? g_touch.pre_d20
                                     : RollSpellAttackD20(g_touch.caster, g_touch.target, g_touch.ranged, &note);
  if (g_config.log_attacks && g_roll_lines < 300 && LogPlayerInvolved(g_touch.caster, g_touch.target)) {
    ++g_roll_lines;
    static const auto armor_class = reinterpret_cast<ArmorClassFn>(EngineExport(ee::kGetArmorClassVersus));
    void* target_stats = StatsOf(g_touch.target);
    const int ac = armor_class && target_stats ? armor_class(target_stats, g_touch.caster, 0) : 0;
    const int total = d20 + g_touch.bonus;
    Log("spell attack roll: 0x%08X vs 0x%08X (%s touch): d20 %d %+d = %d vs AC %d -> %s (%s)", IdOf(g_touch.caster),
        IdOf(g_touch.target), g_touch.ranged ? "ranged" : "melee", d20, g_touch.bonus, total, ac,
        d20 == 20 ? "critical hit (natural 20)" : d20 == 1 ? "miss (natural 1)" : total >= ac ? "hit" : "miss",
        note.empty() ? "normal" : note.c_str());
  }
  *result = d20;
  return true;
}

}  // namespace

bool SpellAttackRefusedByCover(uint32_t caster, uint32_t target) {
  return g_last_refusal.caster == caster && g_last_refusal.target == target && caster != 0;
}

// rules_sheet.cpp: the attack-bonus hooks with touch = 1 (only the touch handler asks so).
int TouchAttackBonus(void* stats, int value, bool ranged) {
  if (!g_touch.active || !Faithful() || !stats) return value;
  void* creature = CreatureOf(stats);
  int casting = 0;
  const char* source = "";
  if (!creature || !SpellAttackCasting(creature, &casting, &source)) return value;
  const int effects = g_total_effect_bonus ? g_total_effect_bonus(creature, ee::kEffectBonusTypeTouchAttack, nullptr,
                                                                  0, 0, 0, 0, 0xFF, 0xFF, 0)
                                           : 0;
  if (!g_touch.blessing_rolled) {
    g_touch.blessing = BlessDie(creature, "spell attack roll");
    g_touch.blessing_rolled = true;
  }
  const int bonus = casting + effects + g_touch.blessing;
  g_touch.bonus = bonus;
  g_touch.bonus_known = true;
  if (g_config.log_attacks && g_logged.First(LogOnce::Key(ObjectIdOf(stats), value, bonus) ^ (ranged ? 1ull << 63 : 0))) {
    Log("spell attack: object 0x%08X %s touch (%s): NWN %+d -> 2024 %+d (casting %+d, effects %+d)", ObjectIdOf(stats),
        ranged ? "ranged" : "melee", source, value, bonus, casting, effects);
  }
  return bonus;
}

// rules_attack.cpp: the AC hook asked for touch AC. Inside a touch attack
// (faithful) it is full AC; the caster and target are noted for the d20.
bool SpellAttackAgainstFullAc(void* target_stats, void* attacker) {
  if (!g_touch.active || !Faithful()) return false;
  g_touch.target = CreatureOf(target_stats);
  g_touch.caster = attacker;
  return true;
}

// rules_attack.cpp (#39 2a build 3): the AC a touch attack meets. The d20 is rolled here (the dice filter gives it
// after: the log's roll is the true one); a hit the target's Shield would turn - its Reaction taken - meets AC + 5.
int16_t SpellAttackShieldAc(void* target_stats, void* attacker, int16_t armor_class) {
  if (!g_touch.active || !Faithful() || g_touch.pre_rolled || !g_touch.bonus_known || !attacker) return armor_class;
  void* target = CreatureOf(target_stats);
  if (!target) return armor_class;
  g_touch.pre_d20 = RollSpellAttackD20(attacker, target, g_touch.ranged, &g_touch.pre_note);
  g_touch.pre_rolled = true;
  const int total = g_touch.pre_d20 + g_touch.bonus;
  if (g_touch.pre_d20 != 1 &&
      ShieldReaction(target, attacker, total, armor_class, g_touch.pre_d20 == 20)) {
    return static_cast<int16_t>(armor_class + rules::kShieldAc);
  }
  return armor_class;
}

void InstallSpellAttackRules() {
  // #201: Total Cover refuses a spell attack - the cover rules' switches (cover_objects, the faithful rules), whatever
  // spell_attacks says; the table's read is asked at each roll (CoverObjectsOn).
  const bool cover = g_config.cover_objects && g_config.mode == rules::RuleVariant::kFaithful;
  if (!Faithful() && !cover) return;
  bool rolls = false;
  if (Faithful()) {
    g_total_effect_bonus = reinterpret_cast<TotalEffectBonusFn>(EngineExport(ee::kGetTotalEffectBonus));
    const std::vector<uintptr_t> dice =
        FindCallsTo(FunctionAt(EngineExport(ee::kExecuteCommandDoTouchAttack)), EngineExport(ee::kRollDice));
    if (dice.size() != 4) {
      Log("SKIP spell attacks: %zu RollDice calls in the touch attack handler (expected 4)", dice.size());
    } else {
      g_d20_caller = dice[0] + kCallLength;      // creature caster: the d20 (+0x199) ...
      g_confirm_caller = dice[1] + kCallLength;  // ... and the confirmation (+0x23d)
      rolls = true;
    }
  }
  g_vm = reinterpret_cast<void**>(EngineExport(ee::kVirtualMachine));
  g_pop_int = reinterpret_cast<PopIntFn>(EngineExport(ee::kStackPopInteger));
  g_pop_object = reinterpret_cast<PopObjectFn>(EngineExport(ee::kStackPopObject));
  g_push_int = reinterpret_cast<PushIntFn>(EngineExport(ee::kStackPushInteger));
  g_push_object = reinterpret_cast<PushObjectFn>(EngineExport(ee::kStackPushObject));
  const bool stack = g_vm && g_pop_int && g_pop_object && g_push_int && g_push_object;
  if (cover && !stack) Log("SKIP spell attacks at Total Cover #201: the script stack's calls aren't found - +5 AC, as before");
  if (!rolls && !(cover && stack)) return;
  if (!HookExport("script TouchAttackMelee / TouchAttackRanged (2024 spell attacks)", ee::kExecuteCommandDoTouchAttack,
                  reinterpret_cast<void*>(&TouchCommand), reinterpret_cast<void**>(&g_touch_command))) {
    return;
  }
  if (rolls) {
    g_rolls = true;
    AddDiceFilter(&TouchDice);
    Log("spell attacks: PB + casting ability against full AC, the d20 with advantage / disadvantage (faithful)");
  }
  if (cover && stack) {
    g_cover_refuses = true;
    Log("spell attacks: Total Cover refuses one, as a melee attack - no roll, no effect on that target (#201)");
  }
}
