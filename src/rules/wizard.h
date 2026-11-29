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

}  // namespace rules
