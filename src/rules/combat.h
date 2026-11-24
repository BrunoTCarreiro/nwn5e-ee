#pragma once

// Attack rolls, damage and attacks per Attack action (SRD 5.2).

#include <vector>

#include "rules/dice.h"

namespace rules {

// Which ability a weapon attack uses: Strength (melee), Dexterity (ranged),
// or the better of the two (Finesse).
enum class AttackAbility { kStrength, kDexterity, kFinesse };
int AttackAbilityModifier(AttackAbility ability, int strength_modifier, int dexterity_modifier);

// Ability modifier + proficiency bonus (if proficient) + other bonuses (magic weapon, etc.).
int AttackBonus(int ability_modifier, int proficiency_bonus, bool proficient, int other_bonus);

enum class AttackOutcome { kMiss, kHit, kCritical };

// Resolves an attack roll. A natural 1 misses and a natural 20 is a Critical
// Hit regardless of AC. `critical_floor` is the lowest natural roll that can
// be critical (20 normally, 19 with Improved Critical); a value above 20
// (the engine's "cannot crit") still lets a natural 20 be critical.
// Ruling (docs/PLAN.md, decision 8): an expanded range only upgrades a
// hit — a natural 19 that does not reach the AC still misses.
AttackOutcome ResolveAttackRoll(int natural_roll, int attack_bonus, int armor_class, int critical_floor);

struct DamageDice {
  int count;
  int sides;
};

// Rolls every damage die group (weapon dice, Sneak Attack, smite...) and adds
// `modifier` once. On a Critical Hit each group's dice are rolled twice;
// the modifier is not doubled. The total never drops below 0.
int RollDamage(const std::vector<DamageDice>& dice, int modifier, bool critical, Dice& roller);

enum class CharacterClass {
  kBarbarian, kBard, kCleric, kDruid, kFighter, kMonk,
  kPaladin, kRanger, kRogue, kSorcerer, kWarlock, kWizard,
};

struct ClassLevels {
  CharacterClass character_class;
  int levels;
};

// Attacks made with one Attack action. Extra Attack (Barbarian, Fighter, Monk,
// Paladin, Ranger at 5) gives 2; a Fighter gets 3 at 11 and 4 at 20. Extra
// Attack from several classes does not add up.
int AttacksPerAttackAction(const std::vector<ClassLevels>& classes);

// D2's one reaction a round, spent: whether it's back with no round of the
// creature's own to refill it (the engine refills it only as one starts).
// - While a round of its own runs: no - that round's start refilled it, so a
//   second would be two in one round.
// - No round running, a rule took it (TakeReaction): back once a round's time
//   (6 s of game time) went by since - 0.60.7 (the owner's M8-1), and, the
//   owner's CS tests (2026-11-24), whether or not rounds of its own ran in
//   between: one taken in a fight's last round came back only when a new round
//   started (before, "a round ended since" kept it spent).
// - No round running, spent otherwise (an opportunity attack, or none of its
//   rounds ran yet): back - #54 (0.63.1; the owner's RE-7).
constexpr long long kReactionRoundMs = 6000;
bool ReactionBackWithoutRounds(bool taken_by_rule, long long ms_since, bool round_running);

}  // namespace rules
