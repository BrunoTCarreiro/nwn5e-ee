#include "check.h"
#include "rules/class_features.h"
#include "rules/spell_slots.h"
#include "rules/spells2024.h"
#include "rules/wizard.h"

#include <algorithm>
#include <string>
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

// #47 Part 1 build 1c: the Wizard's `!features` rows, SRD 5.2.1 pp. 77-79 and the Evoker (p. 82).
TEST(WizardFeatureList) {
  CHECK_EQ(HasFeatureList(CharacterClass::kWizard), true);
  CHECK_EQ(ClassFeatures2024(CharacterClass::kWizard, 1).size(), 3u);   // Spellcasting, Ritual Adept, Arcane Recovery
  CHECK_EQ(ClassFeatures2024(CharacterClass::kWizard, 2).size(), 4u);   // Scholar
  CHECK_EQ(ClassFeatures2024(CharacterClass::kWizard, 3).size(), 7u);   // the Evoker, Savant, Potent Cantrip
  CHECK_EQ(ClassFeatures2024(CharacterClass::kWizard, 6).size(), 10u);  // ASI, Memorize Spell, Sculpt Spells
  CHECK_EQ(ClassFeatures2024(CharacterClass::kWizard, 20).size(), 18u);
  int subclass = 0;
  bool savant = false, sculpt = false, evoker = false;
  for (const ClassFeature& f : ClassFeatures2024(CharacterClass::kWizard, 20)) {
    if (f.subclass) ++subclass;
    savant = savant || (std::string(f.name) == "Evocation Savant" && f.level == 3 && f.subclass);
    sculpt = sculpt || (std::string(f.name) == "Sculpt Spells" && f.level == 6 && f.subclass);
    evoker = evoker || (std::string(f.name) == "Evoker" && f.level == 3 && !f.subclass);
  }
  CHECK_EQ(subclass, 5);  // Evocation Savant, Potent Cantrip, Sculpt Spells, Empowered Evocation, Overchannel
  CHECK_EQ(savant, true);
  CHECK_EQ(sculpt, true);
  CHECK_EQ(evoker, true);
  CHECK_EQ(std::string(Subclass2024(CharacterClass::kWizard)) == "Evoker", true);
}

// #47 1c (Q4 A): Scribe Scroll and Summon Familiar are NWN-only for a Wizard; Summon Familiar stays with Sorcerer
// levels (NWN's Sorcerer, #46). Neither is on the every-class list (other casters may have picked Scribe Scroll).
TEST(WizardNwnOnlyFeats) {
  auto has = [](const std::vector<int>& list, int feat) {
    return std::find(list.begin(), list.end(), feat) != list.end();
  };
  CHECK_EQ(has(NwnOnlyWizardFeats(false), 945), true);
  CHECK_EQ(has(NwnOnlyWizardFeats(false), 303), true);
  CHECK_EQ(has(NwnOnlyWizardFeats(true), 945), true);
  CHECK_EQ(has(NwnOnlyWizardFeats(true), 303), false);
  CHECK_EQ(has(NwnOnlyClassFeats(), 945), false);
  CHECK_EQ(has(NwnOnlyClassFeats(), 303), false);
  CHECK_EQ(std::string(NwnOnlyClassFeatName(945)) == "Scribe Scroll", true);
  CHECK_EQ(std::string(NwnOnlyClassFeatName(303)) == "Summon Familiar", true);
}

// #47 1c (Q4 A): a specialist is a generalist in faithful, its school kept for NWN mode.
TEST(WizardSchoolSync) {
  SchoolSync s = WizardSchoolSync(true, 7, 0);  // a Necromancer loaded in faithful
  CHECK_EQ(s.school, 0);
  CHECK_EQ(s.record, 8);
  s = WizardSchoolSync(true, 0, 8);  // already a generalist: the record kept
  CHECK_EQ(s.school, 0);
  CHECK_EQ(s.record, 8);
  s = WizardSchoolSync(true, 0, 0);  // a generalist all along
  CHECK_EQ(s.school, 0);
  CHECK_EQ(s.record, 0);
  s = WizardSchoolSync(true, 1, 8);  // a level-up wrote a school back: zero again, the newest kept
  CHECK_EQ(s.school, 0);
  CHECK_EQ(s.record, 2);
  s = WizardSchoolSync(false, 0, 8);  // NWN mode: the Necromancer back
  CHECK_EQ(s.school, 7);
  CHECK_EQ(s.record, 0);
  s = WizardSchoolSync(false, 5, 8);  // NWN mode, a school of its own since: kept, the record dropped
  CHECK_EQ(s.school, 5);
  CHECK_EQ(s.record, 0);
  s = WizardSchoolSync(false, 3, 0);  // NWN mode, nothing recorded: unchanged
  CHECK_EQ(s.school, 3);
  CHECK_EQ(s.record, 0);
}

// #47 build 1d (Q6 A): Evocation Savant, SRD 5.2.1 p. 82 - two free Evocation spells at Wizard 3 (level 2 or lower),
// then one at each new slot level.
TEST(WizardEvocationSavantPicks) {
  CHECK_EQ(EvocationSavantPicks(0), 0);
  CHECK_EQ(EvocationSavantPicks(1), 0);
  CHECK_EQ(EvocationSavantPicks(2), 0);
  CHECK_EQ(EvocationSavantPicks(3), 2);
  CHECK_EQ(EvocationSavantPicks(4), 2);
  CHECK_EQ(EvocationSavantPicks(5), 3);
  CHECK_EQ(EvocationSavantPicks(6), 3);
  CHECK_EQ(EvocationSavantPicks(7), 4);
  CHECK_EQ(EvocationSavantPicks(9), 5);
  CHECK_EQ(EvocationSavantPicks(16), 8);
  CHECK_EQ(EvocationSavantPicks(17), 9);
  CHECK_EQ(EvocationSavantPicks(20), 9);
  CHECK_EQ(EvocationSavantOwed(3, 0), 2);
  CHECK_EQ(EvocationSavantOwed(3, 1), 1);
  CHECK_EQ(EvocationSavantOwed(5, 2), 1);
  CHECK_EQ(EvocationSavantOwed(6, 0), 3);  // levelled past 3 before the build: all owed
  CHECK_EQ(EvocationSavantOwed(3, 5), 0);  // never below 0
  CHECK_EQ(EvocationSavantOwed(2, 0), 0);
  CHECK_EQ(kSchoolEvocation, 5);  // spellschools.2da: 0 General, 1 Abjuration ... 5 Evocation (spells.2da "V")
}

TEST(WizardEvocationSavantTopLevel) {
  CHECK_EQ(EvocationSavantTopLevel(0, 3), 2);
  CHECK_EQ(EvocationSavantTopLevel(1, 3), 2);
  CHECK_EQ(EvocationSavantTopLevel(0, 9), 2);  // the first two: level 2 or lower, whatever the Wizard's level
  CHECK_EQ(EvocationSavantTopLevel(1, 9), 2);
  CHECK_EQ(EvocationSavantTopLevel(2, 5), 3);  // then a level with slots
  CHECK_EQ(EvocationSavantTopLevel(2, 9), 5);
  CHECK_EQ(EvocationSavantTopLevel(8, 17), 9);
  CHECK_EQ(EvocationSavantTopLevel(0, 1), 1);  // never above the Wizard's slots
}

TEST(WizardEvocationSavantFits) {
  const NewBookSpell missile{107, 1, true}, shatter{115, 2, true}, fireball{58, 3, true}, shield{1, 1, false};
  CHECK_EQ(EvocationSavantFits({}, 0, 3), true);
  CHECK_EQ(EvocationSavantFits({missile, shatter}, 0, 3), true);
  CHECK_EQ(EvocationSavantFits({missile, shatter, missile}, 0, 3), false);  // more than owed
  CHECK_EQ(EvocationSavantFits({shield}, 0, 3), false);                     // not Evocation
  CHECK_EQ(EvocationSavantFits({NewBookSpell{9, 0, true}}, 0, 3), false);  // a cantrip
  CHECK_EQ(EvocationSavantFits({fireball}, 0, 5), true);   // 0.100.2: any order - Fireball takes the third pick
  CHECK_EQ(EvocationSavantFits({fireball}, 0, 3), false);  // a Wizard 3's two picks: level 2 or lower
  CHECK_EQ(EvocationSavantFits({fireball}, 2, 5), true);   // the third: a level with slots
  CHECK_EQ(EvocationSavantFits({fireball}, 2, 4), false);  // none owed at Wizard 4
  // A Wizard 5 owed all three: one of level 3 at most, whatever the order.
  CHECK_EQ(EvocationSavantFits({fireball, missile, shatter}, 0, 5), true);
  CHECK_EQ(EvocationSavantFits({fireball, fireball, missile}, 0, 5), false);
  CHECK_EQ(EvocationSavantFits({fireball, fireball}, 0, 5), false);
  CHECK_EQ(EvocationSavantFits({shatter, fireball}, 0, 5), true);
  CHECK_EQ(EvocationSavantFits({shatter, shatter}, 1, 5), true);  // picks 2 and 3: level 2, then up to 3
  CHECK_EQ(EvocationSavantFits({fireball, shatter}, 1, 5), true);
  // A Wizard 9 owed all five (top levels 2, 2, then 5 - a level it has slots for): three of level 3+ fit, four don't.
  const NewBookSpell storm{200, 4, true}, cone{201, 5, true};
  CHECK_EQ(EvocationSavantFits({cone, storm, fireball}, 0, 9), true);
  CHECK_EQ(EvocationSavantFits({cone, storm, fireball, missile, shatter}, 0, 9), true);
  CHECK_EQ(EvocationSavantFits({cone, storm, fireball, fireball}, 0, 9), false);
  CHECK_EQ(EvocationSavantFits({cone, storm, fireball, missile}, 0, 9), true);
}

// 0.100.2's review: the picks left follow the ones taken above level 2 - Fireball taken alone first leaves two of
// level 2 or lower, not one of them and one up to level 3.
TEST(WizardEvocationSavantTopsLeft) {
  const NewBookSpell missile{107, 1, true}, shatter{115, 2, true}, fireball{58, 3, true}, bolt{20, 3, true};
  CHECK_EQ(EvocationSavantTopsLeft(0, 5) == std::vector<int>({3, 2, 2}), true);
  CHECK_EQ(EvocationSavantTopsLeft(1, 5) == std::vector<int>({3, 2}), true);     // a low one taken
  CHECK_EQ(EvocationSavantTopsLeft(1, 5, 1) == std::vector<int>({2, 2}), true);  // Fireball taken
  CHECK_EQ(EvocationSavantTopsLeft(2, 5, 1) == std::vector<int>({2}), true);
  CHECK_EQ(EvocationSavantTopsLeft(2, 5) == std::vector<int>({3}), true);
  CHECK_EQ(EvocationSavantTopsLeft(3, 5, 1).empty(), true);
  CHECK_EQ(EvocationSavantTopsLeft(0, 3) == std::vector<int>({2, 2}), true);
  CHECK_EQ(EvocationSavantTopsLeft(3, 9) == std::vector<int>({5, 5}), true);     // three low: one low pick used open
  CHECK_EQ(EvocationSavantTopsLeft(3, 9, 2) == std::vector<int>({5, 2}), true);
  CHECK_EQ(EvocationSavantTopsLeft(0, 2).empty(), true);
  CHECK_EQ(EvocationSavantTopsLeft(0, 5, 1) == std::vector<int>({3, 2, 2}), true);  // a stray high count: capped
  // The reviewer's case: Fireball taken alone, then a second level 3 spell - refused; Shatter fits.
  CHECK_EQ(EvocationSavantFits({bolt}, 1, 5, 1), false);
  CHECK_EQ(EvocationSavantFits({shatter}, 1, 5, 1), true);
  CHECK_EQ(EvocationSavantFits({shatter, missile}, 1, 5, 1), true);
  CHECK_EQ(EvocationSavantFits({bolt}, 1, 5), true);  // a low one taken: the level 3 pick still open
  CHECK_EQ(BookPickFits({}, bolt, 0, 1, 5, 1), false);
  CHECK_EQ(BookPickFits({}, missile, 0, 1, 5, 1), true);
  CHECK_EQ(SplitBookPicks({bolt, missile}, 0, 1, 5, 1).savant == std::vector<int>({107}), true);
  // The record's second count: the Savant picks above level 2.
  CHECK_EQ(EvocationSavantHigh({fireball, missile, shatter}, {58, 107}), 1);
  CHECK_EQ(EvocationSavantHigh({fireball, bolt, missile}, {107}), 0);
  CHECK_EQ(EvocationSavantHigh({fireball, bolt}, {58, 20}), 2);
  CHECK_EQ(EvocationSavantHigh({shatter}, {115}), 0);
}

TEST(WizardRegularBookRoom) {
  CHECK_EQ(RegularBookRoom(3, 0, 8), 2);   // Wizard 2 -> 3: two regular picks
  CHECK_EQ(RegularBookRoom(3, 2, 12), 0);  // 10 regular and the two Savant picks
  CHECK_EQ(RegularBookRoom(3, 2, 11), 1);
  CHECK_EQ(RegularBookRoom(5, 0, 16), 0);  // copied scrolls past the count: none, never below 0
  CHECK_EQ(RegularBookRoom(1, 0, 0), 6);
}

TEST(WizardSplitBookPicks) {
  const NewBookSpell missile{107, 1, true}, shatter{115, 2, true}, fireball{58, 3, true}, burning{10, 1, true};
  const NewBookSpell shield{1, 1, false}, armor{2, 1, false}, web{3, 2, false};
  // Wizard 2 -> 3: two regular picks, two Evocation ones for the Savant.
  SavantSplit s = SplitBookPicks({shield, missile, armor, shatter}, 2, 0, 3);
  CHECK_EQ(s.regular == std::vector<int>({1, 2}), true);
  CHECK_EQ(s.savant == std::vector<int>({107, 115}), true);
  CHECK_EQ(s.over, 0);
  // Evocation picks go to the Savant first (the regular places take anything).
  s = SplitBookPicks({missile, shatter}, 2, 0, 3);
  CHECK_EQ(s.savant.size(), 2u);
  CHECK_EQ(s.regular.empty(), true);
  // Three Evocation, one regular: the lowest two the Savant's, the third regular.
  s = SplitBookPicks({shatter, burning, missile, shield}, 2, 0, 3);
  CHECK_EQ(s.savant == std::vector<int>({10, 107}), true);
  CHECK_EQ(s.regular == std::vector<int>({115, 1}), true);
  CHECK_EQ(s.over, 0);
  // Too many that aren't Evocation: one past the regular places.
  s = SplitBookPicks({shield, armor, web, missile}, 2, 0, 3);
  CHECK_EQ(s.regular.size(), 3u);
  CHECK_EQ(s.savant.size(), 1u);
  CHECK_EQ(s.over, 1);
  // Nothing owed: all regular.
  s = SplitBookPicks({missile, shatter}, 2, 2, 4);
  CHECK_EQ(s.savant.empty(), true);
  CHECK_EQ(s.regular.size(), 2u);
  CHECK_EQ(s.over, 0);
  // A Wizard 5 owed all three, Fireball first: it takes the third pick.
  s = SplitBookPicks({fireball, missile, shatter}, 0, 0, 5);
  CHECK_EQ(s.savant == std::vector<int>({58, 107, 115}), true);
  CHECK_EQ(s.over, 0);
  // One taken: picks 2 (level 2 or lower) and 3 (up to 3) - one level 3 spell fits, the other is regular.
  s = SplitBookPicks({fireball, NewBookSpell{20, 3, true}}, 0, 1, 5);
  CHECK_EQ(s.savant == std::vector<int>({58}), true);
  CHECK_EQ(s.regular == std::vector<int>({20}), true);
  CHECK_EQ(s.over, 1);
  s = SplitBookPicks({fireball, NewBookSpell{20, 3, true}, missile}, 1, 1, 5);
  CHECK_EQ(s.savant == std::vector<int>({58, 107}), true);  // Magic Missile pick 2, Fireball pick 3
  CHECK_EQ(s.regular == std::vector<int>({20}), true);
  CHECK_EQ(s.over, 0);
}

TEST(WizardBookPickFits) {
  const NewBookSpell missile{107, 1, true}, shatter{115, 2, true}, fireball{58, 3, true}, burning{10, 1, true};
  const NewBookSpell shield{1, 1, false}, armor{2, 1, false}, web{3, 2, false};
  // Wizard 3: two regular places and two Savant picks.
  CHECK_EQ(BookPickFits({}, shield, 2, 0, 3), true);
  CHECK_EQ(BookPickFits({shield}, armor, 2, 0, 3), true);
  CHECK_EQ(BookPickFits({shield, armor}, web, 2, 0, 3), false);  // the regular places used: Evocation only
  CHECK_EQ(BookPickFits({shield, armor}, missile, 2, 0, 3), true);
  CHECK_EQ(BookPickFits({shield, armor, missile}, shatter, 2, 0, 3), true);
  CHECK_EQ(BookPickFits({shield, armor, missile, shatter}, burning, 2, 0, 3), false);  // full
  // Evocation picks first leave the regular places for anything.
  CHECK_EQ(BookPickFits({missile, shatter}, web, 2, 0, 3), true);
  // A Wizard 5 owed all three, no regular place: Fireball at any point (0.100.2), one level 3 spell at most.
  CHECK_EQ(BookPickFits({}, fireball, 0, 0, 5), true);
  CHECK_EQ(BookPickFits({missile}, fireball, 0, 0, 5), true);
  CHECK_EQ(BookPickFits({missile, shatter}, fireball, 0, 0, 5), true);
  CHECK_EQ(BookPickFits({fireball}, NewBookSpell{20, 3, true}, 0, 0, 5), false);
  CHECK_EQ(BookPickFits({fireball}, shatter, 0, 0, 5), true);
  CHECK_EQ(BookPickFits({fireball, shatter}, burning, 0, 0, 5), true);
  CHECK_EQ(BookPickFits({fireball, shatter, burning}, missile, 0, 0, 5), false);  // full
  CHECK_EQ(BookPickFits({}, shield, 0, 0, 5), false);
  CHECK_EQ(BookPickFits({}, missile, 0, 0, 5), true);
}

// #47 build 1d's review: a !test profile's Savant picks taken - said, or what its book holds past the regular count.
TEST(WizardProfileSavant) {
  CHECK_EQ(ProfileSavantRoom(-1, 3), 2);
  CHECK_EQ(ProfileSavantRoom(-1, 6), 3);
  CHECK_EQ(ProfileSavantRoom(0, 6), 0);
  CHECK_EQ(ProfileSavantRoom(1, 6), 1);
  CHECK_EQ(ProfileSavantRoom(5, 3), 2);   // never more than it has had
  CHECK_EQ(ProfileSavantRoom(-1, 2), 0);
  CHECK_EQ(ProfileSavantTaken(-1, 3, 12), 2);  // ritualwizard: 10 regular and the two
  CHECK_EQ(ProfileSavantTaken(-1, 3, 11), 1);
  CHECK_EQ(ProfileSavantTaken(-1, 3, 8), 0);   // listwizard: a book short of its count - none taken
  CHECK_EQ(ProfileSavantTaken(-1, 6, 10), 0);  // only `spells =`: none taken, all owed
  CHECK_EQ(ProfileSavantTaken(-1, 5, 17), 3);
  CHECK_EQ(ProfileSavantTaken(-1, 5, 20), 3);  // never more than it has had
  CHECK_EQ(ProfileSavantTaken(0, 6, 19), 0);   // said: the book doesn't decide
  CHECK_EQ(ProfileSavantTaken(2, 6, 10), 2);
  CHECK_EQ(ProfileSavantTaken(7, 6, 10), 3);
}
