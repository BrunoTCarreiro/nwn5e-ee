#pragma once

#include <vector>

#include "rules/spell_lists.h"
#include "rules/spell_slots.h"

// #47 (owner, 2026-11-29: "Wizard first, A on all"; docs/PLAN.md "The 2024 Wizard (#47)"): the 2024 Wizard's
// features, SRD 5.2.1 pp. 77-79, and the Evoker (p. 82). core/rules_wizard.cpp; the window is core/prepare_spells.cpp.
namespace rules {

// --- Arcane Recovery (Wizard 1) ------------------------------------------------------------------------------------
// "When you finish a Short Rest, you can choose expended spell slots to recover. The spell slots can have a combined
// level equal to no more than half your Wizard level (round up), and none of the slots can be level 6 or higher."
// Once per Long Rest. Q2 A: picked in the Prepare spells window at the Short Rest's end; closing it unpicked keeps
// the use.
constexpr int kArcaneRecoveryTopLevel = 5;

// The combined slot levels it may recover: half the Wizard level, rounded up (0 below level 1).
int ArcaneRecoveryBudget(int wizard_level);

// The spent slots it can give back: one entry per spent slot (its spell level), highest level first - levels 1 to 5,
// none above the budget (it could never fit). `total` the slots per spell level (the class's table, or the shared
// multiclass pool), `left` the uses left.
std::vector<int> ArcaneRecoveryRows(const SlotUses& total, const SlotUses& left, int wizard_level);

// The combined level of the picked slots.
int SlotLevelsPicked(const std::vector<int>& picked_levels);

// Whether one more slot of `level` fits with the picked ones (the budget, level 1-5).
bool ArcaneRecoveryFits(const std::vector<int>& picked_levels, int level, int wizard_level);

// A creature with no window (a henchman): the rows giving back the most slot levels within the budget (#47's
// review: budget 4, spent 3 / 2 / 2 takes 2 + 2), the fewer slots and then the higher ones on a tie; highest first.
std::vector<int> ArcaneRecoveryAuto(const std::vector<int>& rows, int wizard_level);

// --- Memorize Spell (Wizard 5) -------------------------------------------------------------------------------------
// "Whenever you finish a Short Rest, you can study your spellbook and replace one of the level 1+ Wizard spells you
// have prepared for your Spellcasting feature with another level 1+ spell from the book." Q2 A: in the same window.
constexpr int kMemorizeSpellLevel = 5;

// What a Short Rest lets a class change in its prepared list (1+): a Wizard 5+ one spell, else none. Cantrips never.
ListChange ShortRestChange(int class_row, int class_level);

// #202 (owner, 2026-11-30: "A for #202"): the Prepare spells window after a Short Rest shows only what can change -
// Arcane Recovery's tab, the Prepared tab for Memorize Spell, and a list with empty places (filled at any opening).
// With nothing else, the Prepared tab.
struct ShortRestTabs {
  bool book = false;
  bool cantrips = false;
  bool prepared = false;
  bool recovery = false;
};
ShortRestTabs ShortRestTabsShown(bool recovery, bool memorize, bool book_room, bool cantrip_room,
                                 bool prepared_room);

// --- Ritual Adept (Wizard 1) ---------------------------------------------------------------------------------------
// "You can cast any spell as a Ritual if that spell has the Ritual tag and the spell is in your spellbook. You needn't
// have the spell prepared, but you must read from the book to cast a spell in this way." Q3 A: the book's unprepared
// Ritual spells among the Wizard's spells out of combat (the Spellbook item carried), cast only as a Ritual.
struct BookSpell {
  int row = 0;    // spells.2da
  int level = 0;  // its Wizard level
};

// The spell a cast row belongs to: Alarm's kinds Alarm, Find Familiar's forms Find Familiar, else the row itself.
int RitualMasterRow(int row);

// The book's Ritual spells to show unprepared: level 1+, of a level with Wizard slots (`highest_slot_level`), not
// among the `prepared` ones - in book order, each once.
std::vector<int> RitualAdeptSpells(const std::vector<BookSpell>& book, const std::vector<int>& prepared,
                                   int highest_slot_level);

// --- Copying a spell into the book ----------------------------------------------------------------------------------
// "When you find a level 1+ Wizard spell, you can copy it into your spellbook if it's of a level you can prepare and if
// you have time to copy it. For each level of the spell, the transcription takes 2 hours and costs 50 GP." Q5 A: a
// scroll learned (NWN's Learn) costs them, out of combat, refused without the gold (the scroll kept).
constexpr int kCopyGoldPerLevel = 50;
constexpr int kCopyHoursPerLevel = 2;
int CopyGold(int spell_level);
int CopyHours(int spell_level);

enum class CopyCheck { kOk, kCantrip, kTooHigh, kInFight, kNoGold };
// In that order: a cantrip, a level above `highest_slot_level`, a fight, not the gold.
CopyCheck CopyFromScroll(int spell_level, int highest_slot_level, int gold, bool in_fight);

// The highest spell level a Wizard of `wizard_level` has slots for (its own table; 0 below level 1).
int WizardHighestSlotLevel(int wizard_level);

// --- NWN's specialist schools (#47 1c, Q4 A) ------------------------------------------------------------------------
// In faithful a specialist Wizard (a character saved before nwn5e) is a generalist - school 0, no opposition school,
// no extra slot - its school kept in a record (school + 1; 0 none) so NWN mode gives it back. `school` the class
// slot's school now (spellschools.2da: 0 General, 1-8), `record` the record now; the result is what both should be.
struct SchoolSync {
  int school = 0;
  int record = 0;
};
SchoolSync WizardSchoolSync(bool faithful, int school, int record);

}  // namespace rules
