#pragma once

// #166 (owner, 2026-11-15: "what about half-cover?" - "go with your recommendations"): 2024 Cover (SRD 5.2) -
// Half Cover +2 to AC and Dexterity saves, Three-Quarters Cover +5, Total Cover: no attack or spell targets it
// directly; only the most protective degree applies. Part 1: a creature in the way gives Half Cover against an
// attack (faithful). Walls and objects, Three-Quarters Cover and Dexterity saves: part 2, with #9's sight lines.

namespace rules {

enum class Cover { kNone, kHalf, kThreeQuarters, kTotal };

// A degree of cover's AC bonus: 0, +2, +5; Total Cover 0 (no attack reaches it to roll against).
int CoverArmorClassBonus(Cover cover);
// The more protective of two degrees.
Cover MoreCover(Cover a, Cover b);

// #201 (owner, 2026-11-30: "go with your recommendations"): a spell attack - melee or ranged - against a target with
// Total Cover is refused, as a melee attack is: no roll and no effect on that target (no damage, no rider, nothing
// healed by a drain; a miss's splash or burst doesn't come either). Half and Three-Quarters Cover add +2 and +5 to its
// AC, as for any attack. Faithful only.
struct SpellAttackCover {
  bool refused = false;
  int bonus = 0;  // the target's AC bonus, when not refused
};
SpellAttackCover CoverOnSpellAttack(Cover cover);
// Whether a spell attack's cover is measured from its caster's eyes: not Spiritual Weapon's (its rows - the cast, its
// Bonus Action, its Strike - whose force strikes from where it is).
bool SpellAttackFromCaster(int spell);
// Whether casting a spells.2da row at a creature is one of nwn5e's spell attacks at it - the order refused early when
// Total Cover already holds (#201): an attack cantrip, a spell whose effect is a spell attack, a choice's option of
// either (Chromatic Orb's types, Sorcerous Burst's), Produce Flame's Hurl, Vampiric Touch's attack again. `melee`: a
// touch's (refused only within reach, as a melee attack is). Not Spiritual Weapon's (its force strikes), Flame Blade's
// (cast on yourself; the blade's attacks are weapon attacks) or Scorching Ray (its rays may go to several creatures:
// each refused as it's rolled).
bool IsSpellAttackOrder(int spell, bool* melee);

// How far a creature's body reaches from its centre, in metres, by NWN size (1 Tiny .. 5 Huge): Tiny 0.2, Small
// and Medium 0.4, Large 0.8, Huge 1.2 - nwn5e's estimate (NWN has no grid), to tune in play.
float CreatureBodyRadius(int nwn_size);
// A Tiny creature gives no cover: it blocks less than half of anything bigger.
bool SizeGivesCover(int nwn_size);

// A creature at (bx, by) whose body reaches `radius` stands in the way of an attack from (ax, ay) at (tx, ty): its
// body touches the line between them, and it stands between them - past the attacker's own body
// (`attacker_radius`) and short of the target's (`target_radius`).
bool CreatureInTheWay(float ax, float ay, float tx, float ty, float bx, float by, float radius, float attacker_radius,
                      float target_radius);

}  // namespace rules
