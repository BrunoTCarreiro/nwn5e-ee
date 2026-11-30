#include "check.h"
#include "rules/spell_slots.h"
#include "rules/spells2024.h"
#include "rules/wizard.h"

#include <vector>

using namespace rules;

namespace {
SlotUses Uses(std::vector<int> per_level) {
  SlotUses uses{};
  for (size_t i = 0; i < per_level.size() && i < uses.size(); ++i) uses[i] = per_level[i];
  return uses;
}
}  // namespace

// #47 (owner, 2026-11-29: "Wizard first, A on all"): Arcane Recovery, SRD 5.2.1 p. 78.
TEST(WizardArcaneRecoveryBudget) {
  CHECK_EQ(ArcaneRecoveryBudget(0), 0);
  CHECK_EQ(ArcaneRecoveryBudget(1), 1);
  CHECK_EQ(ArcaneRecoveryBudget(2), 1);
  CHECK_EQ(ArcaneRecoveryBudget(3), 2);
  CHECK_EQ(ArcaneRecoveryBudget(4), 2);  // the SRD's example: a level 4 Wizard, two levels' worth
  CHECK_EQ(ArcaneRecoveryBudget(5), 3);
  CHECK_EQ(ArcaneRecoveryBudget(20), 10);
  CHECK_EQ(kArcaneRecoveryTopLevel, 5);
}

TEST(WizardArcaneRecoveryRows) {
  // A level 4 Wizard (4 / 3 slots), one level 1 and two level 2 spent: highest first.
  const SlotUses total = Uses({0, 4, 3});
  CHECK_EQ(ArcaneRecoveryRows(total, Uses({0, 3, 1}), 4) == std::vector<int>({2, 2, 1}), true);
  // Nothing spent: nothing to recover.
  CHECK_EQ(ArcaneRecoveryRows(total, total, 4).empty(), true);
  // Above the budget never shows: a level 3 Wizard can't take a level 3 slot (budget 2).
  CHECK_EQ(ArcaneRecoveryRows(Uses({0, 4, 3, 2}), Uses({0, 4, 3, 0}), 3).empty(), true);
  // Level 6+ never, even with the budget for it (level 20: 10).
  const SlotUses high = Uses({0, 4, 3, 3, 3, 3, 2, 2, 1, 1});
  CHECK_EQ(ArcaneRecoveryRows(high, Uses({0, 4, 3, 3, 3, 2, 0, 0, 0, 0}), 20) == std::vector<int>({5}), true);
  CHECK_EQ(ArcaneRecoveryRows(high, Uses({0, 4, 3, 3, 3, 3, 2, 2, 1, 1}), 20).empty(), true);
}

TEST(WizardArcaneRecoveryPicks) {
  // Level 4 (budget 2): one level 2 slot, or two level 1 slots.
  CHECK_EQ(ArcaneRecoveryFits({}, 2, 4), true);
  CHECK_EQ(!ArcaneRecoveryFits({2}, 1, 4), true);
  CHECK_EQ(ArcaneRecoveryFits({1}, 1, 4), true);
  CHECK_EQ(!ArcaneRecoveryFits({1, 1}, 1, 4), true);
  CHECK_EQ(!ArcaneRecoveryFits({}, 3, 4), true);
  CHECK_EQ(!ArcaneRecoveryFits({}, 6, 20), true);
  CHECK_EQ(!ArcaneRecoveryFits({}, 0, 20), true);
  CHECK_EQ(ArcaneRecoveryFits({5, 4}, 1, 20), true);
  CHECK_EQ(!ArcaneRecoveryFits({5, 4, 1}, 1, 20), true);
  CHECK_EQ(SlotLevelsPicked({2, 1, 1}), 4);
  // A henchman's: the highest that fit, in turn.
  CHECK_EQ(ArcaneRecoveryAuto({2, 2, 1}, 4) == std::vector<int>({2}), true);
  CHECK_EQ(ArcaneRecoveryAuto({1, 2, 1}, 5) == std::vector<int>({2, 1}), true);
  CHECK_EQ(ArcaneRecoveryAuto({1, 1, 1, 1}, 5) == std::vector<int>({1, 1, 1}), true);
  CHECK_EQ(ArcaneRecoveryAuto({}, 5).empty(), true);
  // The most levels, not the highest first: budget 4 (Wizard 7), spent 3 / 2 / 2 - 2 + 2.
  CHECK_EQ(ArcaneRecoveryAuto({3, 2, 2}, 7) == std::vector<int>({2, 2}), true);
  // A tie on levels: the fewer slots (budget 2: one level 2, not two level 1s).
  CHECK_EQ(ArcaneRecoveryAuto({1, 2, 1}, 4) == std::vector<int>({2}), true);
  // Then the higher: budget 5 (Wizard 9), spent 4 / 3 / 1 / 1 - 4 + 1 (two slots), not 3 + 1 + 1.
  CHECK_EQ(ArcaneRecoveryAuto({1, 4, 1, 3}, 9) == std::vector<int>({4, 1}), true);
  // Same levels and slots: the higher (budget 5, spent 4 / 3 / 2 / 1 - 4 + 1, not 3 + 2).
  CHECK_EQ(ArcaneRecoveryAuto({2, 4, 1, 3}, 9) == std::vector<int>({4, 1}), true);
  // Level 6+ never (Wizard 20, budget 10).
  CHECK_EQ(ArcaneRecoveryAuto({6, 6, 5}, 20) == std::vector<int>({5}), true);
}

// Memorize Spell, SRD 5.2.1 p. 79: a Wizard 5+ swaps one prepared spell at a Short Rest's end.
TEST(WizardMemorizeSpell) {
  CHECK_EQ(ShortRestChange(10, 4) == ListChange::kNone, true);
  CHECK_EQ(ShortRestChange(10, 5) == ListChange::kOne, true);
  CHECK_EQ(ShortRestChange(10, 20) == ListChange::kOne, true);
  CHECK_EQ(ShortRestChange(2, 5) == ListChange::kNone, true);  // a Cleric: no
  CHECK_EQ(ShortRestChange(9, 20) == ListChange::kNone, true);  // a Sorcerer: no
  CHECK_EQ(kMemorizeSpellLevel, 5);
}

// #47 build 1b (Q3 A): Ritual Adept, SRD 5.2.1 p. 78 - the book's unprepared Ritual spells.
TEST(WizardRitualAdeptSpells) {
  const std::vector<BookSpell> book = {{kMageArmor, 1}, {kDetectMagic, 1}, {kAlarm, 1},    {kIdentify, 1},
                                       {kDetectMagic, 1}, {kUnseenServant, 1}, {kFindFamiliar, 1}};
  // Mage Armor has no Ritual tag; Identify is prepared; Detect Magic once.
  const std::vector<int> shown = RitualAdeptSpells(book, {kIdentify}, 2);
  CHECK_EQ(shown == std::vector<int>({kDetectMagic, kAlarm, kUnseenServant, kFindFamiliar}), true);
  // A level with no Wizard slots isn't shown; none below level 1.
  CHECK_EQ(RitualAdeptSpells({{kDetectMagic, 2}}, {}, 1).empty(), true);
  CHECK_EQ(RitualAdeptSpells({{kDetectMagic, 2}}, {}, 2) == std::vector<int>({kDetectMagic}), true);
  CHECK_EQ(RitualAdeptSpells({{kDetectMagic, 0}}, {}, 9).empty(), true);
  CHECK_EQ(RitualAdeptSpells({{kDetectMagic, 1}}, {}, 0).empty(), true);
  // Alarm's kinds and Find Familiar's forms are cast as their spell.
  CHECK_EQ(RitualMasterRow(kAlarmAudible), kAlarm);
  CHECK_EQ(RitualMasterRow(kAlarmMental), kAlarm);
  CHECK_EQ(RitualMasterRow(kFamiliarBat), kFindFamiliar);
  CHECK_EQ(RitualMasterRow(kDetectMagic), kDetectMagic);
}

// #47 build 1b (Q5 A): copying a spell into the book - 2 hours and 50 GP a level, SRD 5.2.1 p. 78.
TEST(WizardCopyFromScroll) {
  CHECK_EQ(CopyGold(1), 50);
  CHECK_EQ(CopyGold(3), 150);
  CHECK_EQ(CopyHours(2), 4);
  CHECK_EQ(CopyGold(0), 0);
  CHECK_EQ(CopyHours(0), 0);
  CHECK_EQ(CopyFromScroll(2, 2, 100, false) == CopyCheck::kOk, true);
  CHECK_EQ(CopyFromScroll(2, 2, 99, false) == CopyCheck::kNoGold, true);
  CHECK_EQ(CopyFromScroll(3, 2, 1000, false) == CopyCheck::kTooHigh, true);
  CHECK_EQ(CopyFromScroll(0, 2, 1000, false) == CopyCheck::kCantrip, true);
  CHECK_EQ(CopyFromScroll(1, 2, 1000, true) == CopyCheck::kInFight, true);
  CHECK_EQ(CopyFromScroll(1, 2, 0, true) == CopyCheck::kInFight, true);  // the fight said first
  CHECK_EQ(WizardHighestSlotLevel(0), 0);
  CHECK_EQ(WizardHighestSlotLevel(1), 1);
  CHECK_EQ(WizardHighestSlotLevel(3), 2);
  CHECK_EQ(WizardHighestSlotLevel(5), 3);
  CHECK_EQ(WizardHighestSlotLevel(20), 9);
}

// #202 (owner, 2026-11-30: "A for #202"): after a Short Rest, only the tabs that can change.
TEST(WizardShortRestTabs) {
  // Wizard 4, Arcane Recovery unused, every list full: Arcane Recovery alone.
  ShortRestTabs t = ShortRestTabsShown(true, false, false, false, false);
  CHECK_EQ(t.recovery, true);
  CHECK_EQ(t.prepared, false);
  CHECK_EQ(t.cantrips, false);
  CHECK_EQ(t.book, false);
  // Wizard 5: Memorize Spell adds the Prepared tab.
  t = ShortRestTabsShown(true, true, false, false, false);
  CHECK_EQ(t.recovery, true);
  CHECK_EQ(t.prepared, true);
  CHECK_EQ(t.cantrips, false);
  // Arcane Recovery used, Wizard 5: the Prepared tab alone.
  t = ShortRestTabsShown(false, true, false, false, false);
  CHECK_EQ(t.recovery, false);
  CHECK_EQ(t.prepared, true);
  // A list with empty places stays fillable.
  t = ShortRestTabsShown(true, false, true, true, false);
  CHECK_EQ(t.book, true);
  CHECK_EQ(t.cantrips, true);
  CHECK_EQ(t.prepared, false);
  t = ShortRestTabsShown(true, false, false, false, true);
  CHECK_EQ(t.prepared, true);
  // Nothing at all: the Prepared tab, never an empty window.
  t = ShortRestTabsShown(false, false, false, false, false);
  CHECK_EQ(t.prepared, true);
  CHECK_EQ(t.recovery, false);
  CHECK_EQ(t.book, false);
}
