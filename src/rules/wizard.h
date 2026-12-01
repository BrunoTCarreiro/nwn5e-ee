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

// --- Evocation Savant (the Evoker, Wizard 3; #47 build 1d) ----------------------------------------------------------
// "Choose two Wizard spells from the Evocation school, each of which must be no higher than level 2, and add them to
// your spellbook for free. In addition, whenever you gain access to a new level of spell slots in this class, you can
// add one Wizard spell from the Evocation school to your spellbook for free. The chosen spell must be of a level for
// which you have spell slots." Q6 A (owner, 2026-11-29): extra picks, Evocation only (spells.2da School "V"), on the
// level-up Spells page - and in the Prepare spells window's Spellbook tab for picks still owed. Faithful only. A
// record counts the picks taken (core/prepare_spells.cpp); the book's size doesn't (copied scrolls grow it too).
constexpr int kEvocationSavantLevel = 3;
constexpr int kEvocationSavantFirstPicks = 2;    // the two at level 3
constexpr int kEvocationSavantFirstTopLevel = 2;  // "no higher than level 2"
constexpr int kSchoolEvocation = 5;               // spellschools.2da row (CNWSpell's school)

// The free spells a Wizard of `wizard_level` has had: 0 below 3, two at 3, then one at each new slot level (5, 7, 9,
// ... 17) - its highest slot level: 9 at 17+.
int EvocationSavantPicks(int wizard_level);
// The picks still owed: those minus the `taken` ones, never below 0.
int EvocationSavantOwed(int wizard_level, int taken);
// The highest spell level Savant pick number `index` (0 the first ever) may be: the first two level 2 or lower, then
// a level the Wizard has slots for.
int EvocationSavantTopLevel(int index, int wizard_level);

// A spell new to the book (a pick of the level-up page or the window): its row, Wizard level and school.
struct NewBookSpell {
  int row = 0;
  int level = 0;
  bool evocation = false;
};

// Whether `spells` can all be Savant picks after `taken` ones (`taken_high` of them above level 2): Evocation, level
// 1+, no more than the picks owed, each under a pick's top level - in any order (0.100.2): the highest spells take the
// picks allowing the highest level. The picks left: the ones taken above level 2 used open picks (a level with slots);
// the others the two of level 2 or lower first.
bool EvocationSavantFits(const std::vector<NewBookSpell>& spells, int taken, int wizard_level, int taken_high = 0);
// The top levels of the picks left after `taken` (`taken_high` above level 2), highest first.
std::vector<int> EvocationSavantTopsLeft(int taken, int wizard_level, int taken_high = 0);
// How many of `rows` (Savant picks just made, from `spells`) are above level 2 - the record's second count.
int EvocationSavantHigh(const std::vector<NewBookSpell>& spells, const std::vector<int>& rows);

// A Wizard's regular places in its book left (its 2024 count, SpellbookSpells2024, plus the Savant picks taken - they
// are in the book too - minus the book's size); never below 0. Copied scrolls fill them, as before.
int RegularBookRoom(int wizard_level, int taken, int book_size);

// New book spells (in pick order) split: as many Evocation ones as fit as Savant picks (the lowest levels), the rest
// regular, in pick order; `over` the regular ones past `regular_room` (a pick that fits no place).
struct SavantSplit {
  std::vector<int> regular;
  std::vector<int> savant;
  int over = 0;
};
SavantSplit SplitBookPicks(const std::vector<NewBookSpell>& picks, int regular_room, int taken, int wizard_level,
                           int taken_high = 0);

// Whether `candidate` may join the new book spells `picks`: all of them still fit a place (a regular one, or a Savant
// pick for an Evocation spell). Once the regular places are used, only Evocation spells that fit a Savant pick.
bool BookPickFits(const std::vector<NewBookSpell>& picks, const NewBookSpell& candidate, int regular_room, int taken,
                  int wizard_level, int taken_high = 0);

// A `!test` profile's Savant picks (`savant` its `savant =`, -1 unsaid): the room its book gets past the regular
// count - the picks said, or all of them - and the picks taken once its book holds `book_size`: the ones said, or
// unsaid, the book's spells past its regular count (the profile's `spellbook` lists the Savant's) - never more than
// the Wizard has had.
int ProfileSavantRoom(int savant, int wizard_level);
int ProfileSavantTaken(int savant, int wizard_level, int book_size);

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
