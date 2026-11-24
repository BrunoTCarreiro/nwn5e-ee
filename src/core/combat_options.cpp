// X8's second half (docs/PLAN.md "Phase 3 — Barbarian", X8: "a 'Combat
// options' NUI window (every class choice with descriptions and checkboxes, no
// five-option limit) when Cunning Strike comes"; Rogue R6, 0.50.0), class_features
// faithful. !options - or "Combat options" on Cunning Strike's and Devious
// Strikes' radial menus - opens a window with a checkbox per standing choice
// the character has: Reckless Attack (Barbarian 2), Brutal Strike's effects (9;
// 13; two at 17), Cunning Strike's (Rogue 5; two at 11; Devious Strikes' at
// 14), Open Hand Technique's (Monk 3, 0.60.0: one of three, or none). A click is
// the same pick the radial, the quickbar and the chat commands
// make (with their chat line), and the window follows every pick, wherever it
// was made (a second effect past the limit drops the older one).

#include <stdint.h>

#include <string>
#include <utility>
#include <vector>

#include "chat.h"
#include "config.h"
#include "creature.h"
#include "ee_layout.h"
#include "log.h"
#include "nui.h"
#include "bonus_actions.h"
#include "extra_actions.h"
#include "reactions.h"
#include "script_hooks.h"
#include "player_text.h"
#include "rules/class_features.h"

// rules_barbarian_strikes.cpp
int BrutalStrikeBarbarianLevel(void* creature);
bool RecklessAttackOn(void* creature);
void SetRecklessAttack(void* creature, bool on);
rules::BrutalChoice BrutalStrikeChoice(void* creature);
void PickBrutalStrike(void* creature, rules::BrutalEffect effect);
// rules_cunning_strike.cpp
int CunningStrikeRogueLevel(void* creature);
bool ShieldKnown(void* creature);  // rules_spells2024.cpp (#39 2a build 3)
rules::CunningChoice CunningStrikeChoice(void* creature);
int CunningStrikeDcOf(void* creature);
void PickCunningStrike(void* creature, rules::CunningEffect effect);
// bonus_actions.cpp (Phase 6, #52)
bool ActionEconomyOn();
int DefaultBonusKey(void* creature);
void SetDefaultBonusKey(void* creature, int key);
bool HasBonusFamily(void* creature, int family);
// rules_monk.cpp
int OpenHandMonkLevel(void* creature);
rules::OpenHandTechnique OpenHandTechniqueOf(void* creature);
int MonkFocusDc(void* creature);
void PickOpenHandTechnique(void* creature, rules::OpenHandTechnique technique);
// rules_spells2024.cpp (0.99.22, #39 2a)
int HuntersMarkRangerLevel(void* creature);
bool HuntersMarkArmOn(void* creature);
void SetHuntersMarkArm(void* creature, bool on);
bool RitualCaster(void* creature);  // rules_spells2024.cpp (build 4a)
bool RitualSwitch(void* creature);
void SetRitualSwitch(void* creature, bool on);
// rules_spells2024.cpp (#39 level 3 build 1b): Counterspell's settings (1) and (3)
bool CounterspellKnown(void* creature);
int CounterFromLevel(void* creature);
void CycleCounterFromLevel(void* creature);
bool CounterAimedOnly(void* creature);
void SetCounterAimedOnly(void* creature, bool on);
// rules_spells2024.cpp (#39 level 3 build 2): Spirit Guardians' picker (owner, 2026-11-24: "B should be toggleable in
// the options")
bool SpiritGuardiansCaster(void* creature);
bool SpiritGuardiansPickOn(void* creature);
void SetSpiritGuardiansPick(void* creature, bool on);

namespace {

constexpr const char* kWindow = "n5opts";
constexpr const char* kStatus = "o_status";
constexpr float kRowHeight = 28.0f;
constexpr float kCheckWidth = 190.0f;
// #39 level 3 build 1b (owner, 2026-11-24: "it's good"): Counterspell from level (a button: 3+ ... 9+, off, 1+) and
// only spells aimed at you or your party (a checkbox), beside the reaction switches.
constexpr const char* kCounterLevelButton = "o_cs_level";
constexpr const char* kCounterLevelText = "o_cs_level_t";
constexpr const char* kCounterAimedBind = "o_cs_aimed";
// #39 level 3 build 2: Spirit Guardians - pick who's unaffected (a checkbox, off by default), under Spellcasting.
constexpr const char* kGuardianPickBind = "o_sg_pick";

enum class Kind { kBonus, kReaction, kAutomatic, kDisplay, kReckless, kBrutal, kCunning, kOpenHand, kRanger, kRitual };

struct Option {
  const char* bind;  // the checkbox's bool bind (and its id)
  Kind kind;
  int effect;  // rules::BrutalEffect / rules::CunningEffect
  const char* label;
  const char* text;
};

const Option kOptions[] = {
    // 0.61.1: the default Bonus Action - one of these, or none (all off).
    {"o_ba_attack", Kind::kBonus, 0, "Bonus attack", "your off-hand attack, Martial Arts' strike or Flurry of Blows"},
    {"o_ba_secwind", Kind::kBonus, 1220, "Second Wind", "heals you (not at full hit points); a use a round"},
    {"o_ba_rage", Kind::kBonus, 293, "Rage", "starts a Rage (not while raging); a use"},
    {"o_ba_intim", Kind::kBonus, 1314, "Intimidating Presence", "frightens the enemies around you; a use"},
    {"o_ba_patient", Kind::kBonus, 1317, "Patient Defense", "Disengage and Dodge; a Focus point a round"},
    {"o_ba_step", Kind::kBonus, 1318, "Step of the Wind", "Disengage and Dash; a Focus point a round"},
    {"o_ba_whole", Kind::kBonus, 211, "Wholeness of Body", "heals you (not at full hit points); a use"},
    // #53: the Rogue's.
    {"o_ba_cadash", Kind::kBonus, 1326, "Cunning Action: Dash", "twice as fast this round"},
    {"o_ba_cadis", Kind::kBonus, 1327, "Cunning Action: Disengage", "no opportunity attacks as you move this round"},
    {"o_ba_cahide", Kind::kBonus, 1328, "Cunning Action: Hide", "into stealth mode (not while in it)"},
    {"o_ba_steady", Kind::kBonus, 1329, "Steady Aim", "Advantage on your next attack; you can't move this round"},
    // #53 (owner: "a lot of these automatic actions should be managed by the user"): automatic ones, switchable.
    {"o_au_thief", Kind::kAutomatic, 1, "Thief's Reflexes", "a fight's first round: your Attack action twice"},
    // #127: the round bar (also !roundbar).
    {"o_di_round", Kind::kDisplay, 1, "Round bar", "under the action queue: your round, its swings, what's left"},
    // #54 (owner, 2026-11-02): the reactions, each switchable; effect = rules::Reaction.
    {"o_re_aoo", Kind::kReaction, 0, "Opportunity attacks", "an attack at an enemy leaving your reach"},
    {"o_re_dodge", Kind::kReaction, 1, "Uncanny Dodge", "halves the first hit you see each round"},
    {"o_re_deflect", Kind::kReaction, 2, "Deflect Attacks",
     "less damage from the first weapon hit each round (any hit from Monk 13)"},
    {"o_re_redirect", Kind::kReaction, 4, "Deflect: redirect",
     "a hit taken to 0: a Focus point, its attacker saves (Dex) or takes 2 Martial Arts dice + Dex"},
    {"o_re_retal", Kind::kReaction, 3, "Retaliation", "an attack back at a creature in reach that damages you"},
    // #39 2a build 3: Shield, on by default.
    {"o_re_shield", Kind::kReaction, 5, "Shield",
     "+5 AC against a hit it turns into a miss, or Magic Missile (a spell slot, your Reaction)"},
    {"o_reckless", Kind::kReckless, 0, "Reckless Attack",
     "Advantage on your Strength attacks; attacks against you have Advantage until a round after your last"},
    {"o_bs_force", Kind::kBrutal, 1, "Forceful Blow", "pushed 15 ft straight away from you"},
    {"o_bs_ham", Kind::kBrutal, 2, "Hamstring Blow", "its speed -15 ft for a round"},
    {"o_bs_stag", Kind::kBrutal, 3, "Staggering Blow", "Disadvantage on its next save; no opportunity attacks for a round"},
    {"o_bs_sund", Kind::kBrutal, 4, "Sundering Blow", "+5 on the next attack roll another creature makes at it"},
    {"o_cs_poison", Kind::kCunning, 1, "Poison (1d6)", "Constitution save or Poisoned for a minute (saves again each round)"},
    {"o_cs_trip", Kind::kCunning, 2, "Trip (1d6)", "Large or smaller: Dexterity save or knocked prone for a round"},
    {"o_cs_wdraw", Kind::kCunning, 3, "Withdraw (1d6)", "you move away this round without provoking opportunity attacks"},
    {"o_cs_daze", Kind::kCunning, 4, "Daze (2d6)", "Constitution save or Slowed for a round"},
    {"o_cs_ko", Kind::kCunning, 5, "Knock Out (6d6)", "Constitution save or asleep for a minute, until it takes damage"},
    {"o_cs_obsc", Kind::kCunning, 6, "Obscure (3d6)", "Dexterity save or Blinded for a round"},
    // #33 T3 (2026-11-23): Thief 9's Supreme Sneak - its name and text the SRD's (5.2.1).
    {"o_cs_stealth", Kind::kCunning, 7, "Stealth Attack (Cost: 1d6)",
     "If you have the Hide action's Invisible condition, this attack doesn't end that condition on you if you end the "
     "turn behind Three-Quarters Cover or Total Cover."},
    {"o_oh_topple", Kind::kOpenHand, 1, "Topple", "Dexterity save or knocked prone for a round"},
    {"o_oh_push", Kind::kOpenHand, 2, "Push", "Strength save or pushed 15 ft away from you"},
    {"o_oh_addle", Kind::kOpenHand, 3, "Addle", "no opportunity attacks until its next turn"},
    // 0.99.22 (owner, 2026-11-12: "give rangers an option to keep it armed"): off by default.
    {"o_hm_arm", Kind::kRanger, 0, "Hunter's Mark: keep an early Move armed",
     "Move used while your quarry stands waits for it to drop, then marks the creature you picked (your Bonus "
     "Action that round)"},
    // #39 build 4a (owner, 2026-11-16, Q1 A): Rituals, on by default.
    {"o_ritual", Kind::kRitual, 0, "Rituals out of combat",
     "a Ritual spell cast out of a fight takes no spell slot; 10 minutes pass (11 for a 1-minute spell)"},
};

bool g_syncing = false;  // the window's own bind updates: not the player's clicks

bool Faithful() { return g_config.class_features == rules::RuleVariant::kFaithful; }

bool Available(void* creature, const Option& o) {
  switch (o.kind) {
    case Kind::kBonus: return ActionEconomyOn() && (o.effect == 0 || HasBonusFamily(creature, o.effect));
    case Kind::kReaction: {  // #54: the ones the character has
      if (!ActionEconomyOn()) return false;
      switch (static_cast<rules::Reaction>(o.effect)) {
        case rules::Reaction::kOpportunityAttack: return true;
        case rules::Reaction::kUncannyDodge: return rules::HasUncannyDodge(CunningStrikeRogueLevel(creature));
        case rules::Reaction::kDeflectAttacks:
        case rules::Reaction::kDeflectRedirect: return rules::HasDeflectAttacks(OpenHandMonkLevel(creature));
        case rules::Reaction::kRetaliation: return rules::HasRetaliation(BrutalStrikeBarbarianLevel(creature));
        case rules::Reaction::kShield: return ShieldKnown(creature);  // #39 2a build 3
      }
      return false;
    }
    case Kind::kAutomatic: return ActionEconomyOn() && rules::HasThiefsReflexes(CunningStrikeRogueLevel(creature));
    case Kind::kDisplay: return true;
    case Kind::kReckless: return rules::HasRecklessAttack(BrutalStrikeBarbarianLevel(creature));
    case Kind::kBrutal:
      return rules::BrutalEffectAvailable(static_cast<rules::BrutalEffect>(o.effect), BrutalStrikeBarbarianLevel(creature));
    case Kind::kCunning:
      return rules::CunningEffectAvailable(static_cast<rules::CunningEffect>(o.effect), CunningStrikeRogueLevel(creature));
    case Kind::kOpenHand: return rules::HasOpenHandTechnique(OpenHandMonkLevel(creature));
    case Kind::kRanger: return HuntersMarkRangerLevel(creature) > 0;
    case Kind::kRitual: return RitualCaster(creature);
  }
  return false;
}

bool Checked(void* creature, const Option& o) {
  switch (o.kind) {
    case Kind::kBonus: return DefaultBonusKey(creature) == o.effect;
    case Kind::kReaction: return ReactionSwitchOn(creature, static_cast<rules::Reaction>(o.effect));
    case Kind::kAutomatic: return ThiefsReflexesOn(creature);
    case Kind::kDisplay: return RoundBarEnabled(creature);
    case Kind::kReckless: return RecklessAttackOn(creature);
    case Kind::kBrutal: {
      for (rules::BrutalEffect e :
           rules::ActiveBrutalEffects(BrutalStrikeChoice(creature), BrutalStrikeBarbarianLevel(creature))) {
        if (static_cast<int>(e) == o.effect) return true;
      }
      return false;
    }
    case Kind::kCunning: {
      for (rules::CunningEffect e :
           rules::ActiveCunningEffects(CunningStrikeChoice(creature), CunningStrikeRogueLevel(creature))) {
        if (static_cast<int>(e) == o.effect) return true;
      }
      return false;
    }
    case Kind::kOpenHand: return static_cast<int>(OpenHandTechniqueOf(creature)) == o.effect;
    case Kind::kRanger: return HuntersMarkArmOn(creature);
    case Kind::kRitual: return RitualSwitch(creature);
  }
  return false;
}

// A pick toggles: a chosen effect is removed, another is chosen.
void Toggle(void* creature, const Option& o, bool on) {
  switch (o.kind) {
    case Kind::kBonus: SetDefaultBonusKey(creature, on ? o.effect : -1); break;  // one of them, or none
    case Kind::kReaction: SetReactionSwitch(creature, static_cast<rules::Reaction>(o.effect), on); break;
    case Kind::kAutomatic: SetThiefsReflexes(creature, on); break;
    case Kind::kDisplay: SetRoundBar(creature, on); break;
    case Kind::kReckless: SetRecklessAttack(creature, on); break;
    case Kind::kBrutal: PickBrutalStrike(creature, static_cast<rules::BrutalEffect>(o.effect)); break;
    case Kind::kCunning: PickCunningStrike(creature, static_cast<rules::CunningEffect>(o.effect)); break;
    case Kind::kOpenHand:  // one of three: a click on the chosen one turns the technique off
      PickOpenHandTechnique(creature, on ? static_cast<rules::OpenHandTechnique>(o.effect) : rules::OpenHandTechnique::kOff);
      break;
    case Kind::kRanger: SetHuntersMarkArm(creature, on); break;
    case Kind::kRitual: SetRitualSwitch(creature, on); break;
  }
}

std::string Status(void* creature) {
  std::string line;
  const int barbarian = BrutalStrikeBarbarianLevel(creature);
  if (rules::HasBrutalStrike(barbarian)) {
    std::string names;
    for (rules::BrutalEffect e : rules::ActiveBrutalEffects(BrutalStrikeChoice(creature), barbarian)) {
      names += (names.empty() ? "" : " + ") + std::string(rules::BrutalEffectName(e));
    }
    line += "Brutal Strike: " + (names.empty() ? std::string("off") : names) +
            (RecklessAttackOn(creature) ? "" : " (needs Reckless Attack on)");
  }
  const int rogue = CunningStrikeRogueLevel(creature);
  if (rules::HasCunningStrike(rogue)) {
    std::string names;
    int dice = 0;
    for (rules::CunningEffect e : rules::ActiveCunningEffects(CunningStrikeChoice(creature), rogue)) {
      names += (names.empty() ? "" : " + ") + std::string(rules::CunningEffectName(e));
      dice += rules::CunningEffectCost(e);
    }
    if (!line.empty()) line += ".  ";
    line += "Cunning Strike: " + (names.empty() ? std::string("off - full Sneak Attack dice")
                                                : names + " (" + std::to_string(dice) + "d6 of your " +
                                                      std::to_string(rules::SneakAttackDice2024(rogue)) + "d6)");
  }
  if (rules::HasOpenHandTechnique(OpenHandMonkLevel(creature))) {
    if (!line.empty()) line += ".  ";
    line += std::string("Open Hand Technique: ") + rules::OpenHandTechniqueName(OpenHandTechniqueOf(creature));
  }
  return line;
}

std::string Header(const std::string& text) { return nui::Sized(nui::Label(nui::Str(text)), 0.0f, 24.0f); }

std::string OptionRow(const Option& o) {
  return nui::Row(nui::List({nui::Sized(nui::Check(o.bind, o.label, o.bind), kCheckWidth, kRowHeight),
                             nui::Sized(nui::Label(nui::Str(o.text)), 0.0f, kRowHeight)}));
}

std::string Layout(void* creature, int* rows) {
  std::string children;
  auto add = [&children](const std::string& element) {
    if (!children.empty()) children += ",";
    children += element;
  };
  int count = 0;
  if (ActionEconomyOn()) {  // Phase 6 (#52)
    add(Header("Bonus Action - one a round. In a fight, at the start of each round in which yours is free:"));
    ++count;
  }
  for (const Option& o : kOptions) {
    if (o.kind != Kind::kBonus || !Available(creature, o)) continue;
    add(OptionRow(o));
    ++count;
  }
  const bool counter = CounterspellKnown(creature);  // #39 level 3 build 1b
  if (ActionEconomyOn() || counter) {  // #54
    add(Header("Reactions - one a round, taken when its moment comes (one switched off leaves it for the others):"));
    ++count;
  }
  for (const Option& o : kOptions) {
    if (o.kind != Kind::kReaction || !Available(creature, o)) continue;
    add(OptionRow(o));
    ++count;
  }
  if (counter) {
    add(nui::Row(nui::List({nui::Sized(nui::Button(kCounterLevelButton, nui::Bind(kCounterLevelText)), kCheckWidth,
                                       kRowHeight),
                            nui::Sized(nui::Label(nui::Str(PlayerText("combat_options.counter_level_text"))), 0.0f,
                                       kRowHeight)})));
    add(nui::Row(nui::List({nui::Sized(nui::Check(kCounterAimedBind, PlayerText("combat_options.counter_aimed"),
                                                  kCounterAimedBind),
                                       kCheckWidth, kRowHeight),
                            nui::Sized(nui::Label(nui::Str(PlayerText("combat_options.counter_aimed_text"))), 0.0f,
                                       kRowHeight)})));
    count += 2;
  }
  bool automatic = false;  // #53
  for (const Option& o : kOptions) automatic = automatic || (o.kind == Kind::kAutomatic && Available(creature, o));
  if (automatic) {
    add(Header("Automatic actions - taken for you when their moment comes:"));
    ++count;
  }
  for (const Option& o : kOptions) {
    if (o.kind != Kind::kAutomatic || !Available(creature, o)) continue;
    add(OptionRow(o));
    ++count;
  }
  add(Header("Display:"));  // #127
  ++count;
  for (const Option& o : kOptions) {
    if (o.kind != Kind::kDisplay || !Available(creature, o)) continue;
    add(OptionRow(o));
    ++count;
  }
  const int barbarian = BrutalStrikeBarbarianLevel(creature);
  if (rules::HasRecklessAttack(barbarian)) {
    add(Header("Barbarian " + std::to_string(barbarian)));
    ++count;
  }
  for (const Option& o : kOptions) {
    if (o.kind != Kind::kReckless || !Available(creature, o)) continue;
    add(OptionRow(o));
    ++count;
  }
  if (rules::HasBrutalStrike(barbarian)) {
    add(Header(std::string("Brutal Strike - reckless, your first Strength attack each round with Advantage gives it "
                           "up for +") +
               std::to_string(rules::BrutalStrikeDice(barbarian)) + "d10 and " +
               (rules::BrutalStrikeEffectCount(barbarian) > 1 ? "two effects:" : "one effect:")));
    ++count;
  }
  for (const Option& o : kOptions) {
    if (o.kind != Kind::kBrutal || !Available(creature, o)) continue;
    add(OptionRow(o));
    ++count;
  }
  const int rogue = CunningStrikeRogueLevel(creature);
  if (rules::HasCunningStrike(rogue)) {
    add(Header("Cunning Strike (Rogue " + std::to_string(rogue) + ") - a Sneak Attack gives up dice for " +
               (rules::CunningStrikeEffectCount(rogue) > 1 ? "up to two effects" : "one effect") + "; save DC " +
               std::to_string(CunningStrikeDcOf(creature)) + ":"));
    ++count;
  }
  for (const Option& o : kOptions) {
    if (o.kind != Kind::kCunning || !Available(creature, o)) continue;
    add(OptionRow(o));
    ++count;
  }
  const int monk = OpenHandMonkLevel(creature);
  if (rules::HasOpenHandTechnique(monk)) {
    add(Header("Open Hand Technique (Monk " + std::to_string(monk) + ") - each Flurry of Blows hit, one of these; "
               "save DC " + std::to_string(MonkFocusDc(creature)) + ":"));
    ++count;
  }
  for (const Option& o : kOptions) {
    if (o.kind != Kind::kOpenHand || !Available(creature, o)) continue;
    add(OptionRow(o));
    ++count;
  }
  const int ranger = HuntersMarkRangerLevel(creature);  // 0.99.22
  if (ranger > 0) {
    add(Header("Ranger " + std::to_string(ranger) + " - Hunter's Mark:"));
    ++count;
  }
  for (const Option& o : kOptions) {
    if (o.kind != Kind::kRanger || !Available(creature, o)) continue;
    add(OptionRow(o));
    ++count;
  }
  const bool guardians = SpiritGuardiansCaster(creature);  // #39 level 3 build 2
  if (RitualCaster(creature) || guardians) {  // build 4a
    add(Header("Spellcasting:"));
    ++count;
  }
  for (const Option& o : kOptions) {
    if (o.kind != Kind::kRitual || !Available(creature, o)) continue;
    add(OptionRow(o));
    ++count;
  }
  if (guardians) {
    add(nui::Row(nui::List({nui::Sized(nui::Check(kGuardianPickBind, PlayerText("combat_options.guardian_pick"),
                                                  kGuardianPickBind),
                                       kCheckWidth, kRowHeight),
                            nui::Sized(nui::Label(nui::Str(PlayerText("combat_options.guardian_pick_text"))), 0.0f,
                                       kRowHeight)})));
    ++count;
  }
  add(nui::Sized(nui::Label(nui::Bind(kStatus)), 0.0f, 48.0f));
  add(nui::Row(nui::List({nui::Spacer(), nui::Button("o_close", nui::Str("Close"), 100.0f)})));
  if (rows) *rows = count;
  return nui::Col(children);
}

void Sync(uint32_t player, void* creature) {
  std::vector<std::pair<std::string, bool>> values;
  for (const Option& o : kOptions) {
    if (Available(creature, o)) values.emplace_back(o.bind, Checked(creature, o));
  }
  const bool counter = CounterspellKnown(creature);
  if (counter) values.emplace_back(kCounterAimedBind, CounterAimedOnly(creature));
  if (SpiritGuardiansCaster(creature)) values.emplace_back(kGuardianPickBind, SpiritGuardiansPickOn(creature));
  g_syncing = true;
  NuiSetBools(player, kWindow, values);
  NuiSetText(player, kWindow, kStatus, Status(creature));
  if (counter) {
    const int level = CounterFromLevel(creature);
    NuiSetText(player, kWindow, kCounterLevelText,
               level == 0 ? PlayerText("combat_options.counter_level_off")
                          : PlayerText("combat_options.counter_level", {{"level", std::to_string(level)}}));
  }
  g_syncing = false;
}

bool HasAnyOption(void* creature) {
  for (const Option& o : kOptions) {
    if (Available(creature, o)) return true;
  }
  return CounterspellKnown(creature) || SpiritGuardiansCaster(creature);
}

void Open(uint32_t player) {
  void* creature = CreatureById(player);
  if (!creature) return;
  if (!Faithful() || !HasAnyOption(creature)) {
    TellPlayer(player, PlayerText("combat_options.no_combat_configuration_yet_the"));
    return;
  }
  int rows = 0;
  const std::string root = Layout(creature, &rows);
  const float height = 90.0f + rows * (kRowHeight + 6.0f) + 60.0f;
  if (!NuiOpen(player, kWindow, nui::Window(root, nui::Str("Combat configuration"), 120.0f, 120.0f, 720.0f, height))) {
    return;
  }
  Sync(player, creature);
  std::vector<std::string> binds;
  for (const Option& o : kOptions) {
    if (Available(creature, o)) binds.push_back(o.bind);
  }
  if (CounterspellKnown(creature)) binds.push_back(kCounterAimedBind);
  if (SpiritGuardiansCaster(creature)) binds.push_back(kGuardianPickBind);
  NuiWatch(player, kWindow, binds);
}

void OnEvent(const NuiEvent& event) {
  if (event.type == "click" && event.element == "o_close") {
    NuiClose(event.player, kWindow);
    return;
  }
  if (event.type == "click" && event.element == kCounterLevelButton) {  // #39 level 3 build 1b: the next level
    void* creature = CreatureById(event.player);
    if (!creature || !CounterspellKnown(creature)) return;
    CycleCounterFromLevel(creature);
    Sync(event.player, creature);
    return;
  }
  if (event.type != "watch" || g_syncing) return;
  void* creature = CreatureById(event.player);
  if (!creature) return;
  if (event.element == kGuardianPickBind) {  // #39 level 3 build 2
    const bool want = NuiGetBool(event.player, kWindow, kGuardianPickBind);
    if (!SpiritGuardiansCaster(creature) || want == SpiritGuardiansPickOn(creature)) return;
    SetSpiritGuardiansPick(creature, want);
    TellPlayer(event.player, PlayerText(want ? "combat_options.guardian_pick_on" : "combat_options.guardian_pick_off"));
    Sync(event.player, creature);
    return;
  }
  if (event.element == kCounterAimedBind) {
    const bool want = NuiGetBool(event.player, kWindow, kCounterAimedBind);
    if (!CounterspellKnown(creature) || want == CounterAimedOnly(creature)) return;
    SetCounterAimedOnly(creature, want);
    Sync(event.player, creature);
    return;
  }
  for (const Option& o : kOptions) {
    if (event.element != o.bind) continue;
    const bool want = NuiGetBool(event.player, kWindow, o.bind);
    // Only a change the player made: the window's own updates match the state.
    if (!Available(creature, o) || want == Checked(creature, o)) return;
    Toggle(creature, o, want);
    Sync(event.player, creature);  // a second effect past the limit drops the older one
    return;
  }
}

void OpenScript(uint32_t self) { Open(self); }

std::vector<std::string> OptionsCommand(void* creature, const std::string&) {
  Open(Field<uint32_t>(creature, ee::kObjectId));
  return {};
}

}  // namespace

void RefreshCombatOptions(uint32_t player) {
  if (g_syncing || !NuiToken(player, kWindow)) return;
  if (void* creature = CreatureById(player)) Sync(player, creature);
}

void InstallCombatOptions() {
  if (!Faithful()) return;
  const bool window = AddNuiWindow(kWindow, &OnEvent);
  AddScriptHandler("n5_cmbopts", &OpenScript);
  AddChatCommand("!options", &OptionsCommand);
  Log("combat options: !options%s (Combat configuration: the Bonus Action, Reckless Attack, Brutal Strike, Cunning "
      "Strike, Open Hand Technique)",
      window ? "" : " NOT on (no NUI event hook)");
}
