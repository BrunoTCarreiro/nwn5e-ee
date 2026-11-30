// #47 (owner, 2026-11-29: "Wizard first, A on all"; docs/PLAN.md "The 2024 Wizard (#47)"): the 2024 Wizard, SRD
// 5.2.1 pp. 77-79, class_features and spellcasting faithful. rules/wizard.{h,cpp} hold the numbers.
// - Build 1a: Arcane Recovery (Wizard 1) - at a Short Rest's end (rules_rest.cpp's listeners), spent slots whose
//   levels add up to half the Wizard level (rounded up), none of level 6+, once per Long Rest (record
//   nwn5e_arcane_recovery_used, cleared as a rest ends: ResetFeatRemainingUses). A player character picks them in the
//   Prepare spells window's Arcane Recovery tab (Q2 A; prepare_spells.cpp) - closing it unpicked keeps the use; a
//   henchman (no window) takes the slots giving back the most levels. A slot back is given to the shared multiclass pool's every class
//   (rules_spell_slots.cpp's RestoreSpellSlot). Memorize Spell (Wizard 5): the same window's one prepared swap.
//   Its use on the resource panel.
// - Build 1b: Ritual Adept (the book's unprepared Rituals in the radial out of combat, cast only as a Ritual) and
//   copying a scroll's cost (50 GP and 2 hours a level) live with the known lists: prepare_spells.cpp (rules/wizard.h
//   for the rules; the cast in rules_spells2024.cpp's RitualOrder, the slots in rules_spell_slots.cpp).

#include <stdint.h>

#include <string>
#include <vector>

#include "config.h"
#include "creature.h"
#include "ee_layout.h"
#include "engine.h"
#include "log.h"
#include "player_text.h"
#include "prepare_spells.h"
#include "records.h"
#include "resource_panel.h"
#include "rest.h"
#include "rules/hud_layout.h"
#include "rules/spell_slots.h"
#include "rules/wizard.h"

// rules_spell_slots.cpp (#47 build 1a).
bool CasterSlotUses(void* stats, int class_slot, rules::SlotUses* total, rules::SlotUses* left);
bool RestoreSpellSlot(void* stats, int class_slot, int spell_level);
// Below (prepare_spells.cpp uses them too).
std::vector<int> ArcaneRecoveryRowsOf(void* creature, int class_slot);
std::vector<int> ApplyArcaneRecovery(void* creature, int class_slot, const std::vector<int>& levels);

namespace {

constexpr int kNwnClassWizard = 10;
constexpr const char* kVarRecoveryUsed = "nwn5e_arcane_recovery_used";  // 1 once used since the last Long Rest
constexpr int kLogMax = 200;
int g_logged = 0;

bool LogLine() { return g_logged < kLogMax && ++g_logged; }

bool Faithful() {
  return g_config.class_features == rules::RuleVariant::kFaithful &&
         g_config.spellcasting == rules::RuleVariant::kFaithful;
}

uint32_t IdOf(const void* object) { return object ? Field<uint32_t>(object, ee::kObjectId) : 0; }

// A creature's Wizard class slot (-1: none).
int WizardSlot(void* stats) {
  if (!stats) return -1;
  const std::vector<rules::NwnClassSlot> slots = ReadClassSlots(stats);
  for (size_t i = 0; i < slots.size(); ++i) {
    if (slots[i].nwn_class_id == kNwnClassWizard) return static_cast<int>(i);
  }
  return -1;
}

// Its Wizard levels in faithful, a character's (a player character or a henchman); 0 otherwise.
int WizardLevel(void* stats) {
  if (!stats || !Faithful()) return 0;
  const CreatureFacts facts = ReadCreatureFacts(stats);
  if (!facts.character) return 0;
  return ClassLevel2024(stats, rules::CharacterClass::kWizard);
}

bool RecoveryUsed(void* creature) {
  EnsureRecords(creature);
  return engine::GetLocalInt(creature, kVarRecoveryUsed) != 0;
}

std::string SlotsText(const std::vector<int>& levels) {
  std::string text;
  for (int level : levels) text += (text.empty() ? "" : ", ") + std::to_string(level);
  return text;
}

// A Short Rest's end: the player character's window (Arcane Recovery, Memorize Spell), a henchman's slots back.
std::string WizardShortRest(void* creature) {
  void* stats = creature ? StatsOf(creature) : nullptr;
  const int level = WizardLevel(stats);
  const int slot = WizardSlot(stats);
  if (level < 1 || slot < 0) return "";
  const std::vector<int> rows = ArcaneRecoveryRowsOf(creature, slot);
  if (ReadCreatureFacts(stats).is_player) {
    const bool memorize = rules::ShortRestChange(kNwnClassWizard, level) != rules::ListChange::kNone;
    if (rows.empty() && !memorize) return "";
    if (!PrepareSpellsOpenShortRest(creature, slot)) return "";
    return " " + PlayerText(rows.empty() ? "wizard.short_rest_window_memorize" : "wizard.short_rest_window");
  }
  const std::vector<int> picked = rules::ArcaneRecoveryAuto(rows, level);
  const std::vector<int> taken = picked.empty() ? std::vector<int>() : ApplyArcaneRecovery(creature, slot, picked);
  if (taken.empty()) return "";
  return " " + PlayerText("wizard.recovered_henchman", {{"slots", SlotsText(taken)}});
}

// The end of a Long Rest (the engine's ResetFeatRemainingUses): Arcane Recovery's use back.
void WizardLongRest(void* stats) {
  void* creature = CreatureOf(stats);
  if (!creature || !Faithful() || WizardSlot(stats) < 0) return;
  EnsureRecords(creature);
  if (engine::GetLocalInt(creature, kVarRecoveryUsed) == 0) return;
  SetRecord(creature, kVarRecoveryUsed, 0);
  if (LogLine()) Log("wizard: 0x%08X rested - Arcane Recovery's use back", IdOf(creature));
}

bool RecoveryHudPool(void* creature, rules::HudPool* pool) {
  void* stats = creature ? StatsOf(creature) : nullptr;
  const int level = WizardLevel(stats);
  if (level < 1) return false;
  const bool used = engine::GetLocalInt(creature, kVarRecoveryUsed) != 0;
  pool->name = PlayerText("wizard.hud_name");
  pool->left = used ? 0 : 1;
  pool->total = 1;
  pool->tooltip = PlayerText(used ? "wizard.hud_tooltip_used" : "wizard.hud_tooltip",
                             {{"budget", std::to_string(rules::ArcaneRecoveryBudget(level))}});
  return true;
}

}  // namespace

// prepare_spells.cpp: Arcane Recovery's spent slots for the Wizard's class slot - empty when it was used since the
// last Long Rest, or nothing is spent within its budget.
std::vector<int> ArcaneRecoveryRowsOf(void* creature, int class_slot) {
  void* stats = creature ? StatsOf(creature) : nullptr;
  const int level = WizardLevel(stats);
  if (level < 1 || class_slot != WizardSlot(stats) || RecoveryUsed(creature)) return {};
  rules::SlotUses total{}, left{};
  if (!CasterSlotUses(stats, class_slot, &total, &left)) return {};
  return rules::ArcaneRecoveryRows(total, left, level);
}

// The picked slots given back - checked again (the budget, still spent, the use) - and the use spent: the levels
// given back (empty: none, the use kept).
std::vector<int> ApplyArcaneRecovery(void* creature, int class_slot, const std::vector<int>& levels) {
  void* stats = creature ? StatsOf(creature) : nullptr;
  const int level = WizardLevel(stats);
  if (level < 1 || class_slot != WizardSlot(stats) || RecoveryUsed(creature) || levels.empty()) return {};
  std::vector<int> taken;
  for (int slot_level : levels) {
    if (!rules::ArcaneRecoveryFits(taken, slot_level, level)) continue;
    if (RestoreSpellSlot(stats, class_slot, slot_level)) taken.push_back(slot_level);
  }
  if (taken.empty()) return {};
  SetRecord(creature, kVarRecoveryUsed, 1);
  if (LogLine()) {
    Log("wizard: 0x%08X Arcane Recovery - slots %s back (%d of %d levels), used until a Long Rest", IdOf(creature),
        SlotsText(taken).c_str(), rules::SlotLevelsPicked(taken), rules::ArcaneRecoveryBudget(level));
  }
  return taken;
}

// #47 1d: a creature's Wizard levels for the Evoker's features (rules_cantrips.cpp's Potent Cantrip,
// rules_spells2024.cpp's Sculpt Spells) - a character's in faithful, else 0.
int WizardLevelOf(void* creature) { return creature ? WizardLevel(StatsOf(creature)) : 0; }

void InstallWizardRules() {
  if (!Faithful()) return;
  RegisterRecords({kVarRecoveryUsed});
  AddShortRestListener(&WizardShortRest);
  const bool rest = AddRestListener(&WizardLongRest);
  AddHudPool(&RecoveryHudPool);
  Log("wizard: build 1a - Arcane Recovery (a Short Rest's end: the Prepare spells window's tab, a henchman's most "
      "levels; once per Long Rest) and Memorize Spell (Wizard 5: a prepared swap in that window) (#47)%s",
      rest ? "" : " - the Long Rest doesn't give its use back");
}
