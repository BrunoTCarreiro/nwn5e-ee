#pragma once

#include <stdint.h>

#include <vector>

// #47 Part 1 build 1d (owner, 2026-11-29: "Wizard first, A on all"; docs/PLAN.md "The 2024 Wizard (#47)"): the
// Evoker's Potent Cantrip (Wizard 3) and Sculpt Spells (Wizard 6), SRD 5.2.1 p. 82. Every faithful Wizard is the
// Evoker from 3. Evocation Savant is with the spellbook (rules/wizard.h). core: rules_cantrips.cpp (Potent Cantrip),
// rules_spells2024.cpp (Sculpt Spells).
namespace rules {

// --- Potent Cantrip (Wizard 3) -------------------------------------------------------------------------------------
// "When you cast a cantrip at a creature and you miss with the attack roll or the target succeeds on a saving throw
// against the cantrip, the target takes half the cantrip's damage (if any) but suffers no additional effect from the
// cantrip."
constexpr int kPotentCantripLevel = 3;
bool HasPotentCantrip(int wizard_level);

// The damage a creature that avoided the caster's damaging cantrip takes: half `rolled` (rounded down) with the
// feature, else 0.
int PotentCantripDamage(int rolled, int wizard_level);

// --- Sculpt Spells (Wizard 6) --------------------------------------------------------------------------------------
// "When you cast an Evocation spell that affects other creatures that you can see, you can choose a number of them
// equal to 1 plus the spell's level. The chosen creatures automatically succeed on their saving throws against the
// spell, and they take no damage if they would normally take half damage on a successful save." Q6 A: chosen
// automatically - the caster's party, then friendly creatures, that it sees in the area, nearest first.
constexpr int kSculptSpellsLevel = 6;
bool HasSculptSpells(int wizard_level);

// How many it may choose: 1 + the spell's level (the slot it was cast with).
int SculptSpellsCount(int spell_level);

struct SculptCandidate {
  uint32_t id = 0;
  bool caster = false;    // the caster itself ("other creatures")
  bool party = false;     // in the caster's party (its henchmen, its familiar ...)
  bool friendly = false;  // friendly to the caster, not in its party
  bool seen = false;      // the caster sees it
  float distance = 0.0f;  // from the caster, metres
};

// The creatures chosen among those the spell affects: none without the feature or for a spell of another school;
// else the party ones, then the friendly ones, each nearest first, that the caster sees (never the caster), at most
// SculptSpellsCount(spell_level).
std::vector<uint32_t> SculptedCreatures(const std::vector<SculptCandidate>& candidates, int spell_level,
                                        int wizard_level, bool evocation);

}  // namespace rules
