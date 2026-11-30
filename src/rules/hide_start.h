#pragma once

// When the 2024 Hide can start, and its DC 15 (#195; owner, 2026-11-30: "yes, faithful only, open the follow-up";
// then the DC 15 mix - "No enemies nearby: the hide action automatically rolls as many times as necessary to hit a 15
// or higher without time penalties. Enemies nearby: one roll one attempt to hit 15 or higher. On fail it can be
// retried with no penalties. The time that it takes to do the roll is enough. In combat: once per turn, also costs an
// action" - and "build 195 with the 1,2 and 4 picks"). SRD 5.2.1, Hide: "With the Hide action, you try to conceal
// yourself. To do so, you must succeed on a DC 15 Dexterity (Stealth) check while you're Heavily Obscured or behind
// Three-Quarters Cover or Total Cover, and you must be out of any enemy's line of sight; if you can see a creature,
// you can discern whether it can see you." Read here as: the enemies that could see you now are the ones that matter -
// from each of them you are out of its sight (its vision cone as drawn: range, facing, walls), Heavily Obscured to it
// (a dark spot, unless it has darkvision; a Fog Cloud or Darkness) or behind Three-Quarters or Total Cover from it.
// With no enemy nearby (the engine's own rest check) the conditions count as met. Naturally Stealthy (the Halfling's,
// SRD 5.2.1): "You can take the Hide action even when you are obscured only by a creature that is at least one size
// larger than you." NWN's Hide in Plain Sight: no exception. This file only decides.

#include <functional>

namespace rules {

constexpr int kHideDc = 15;
// "Nearby": the engine's own enemy check before a rest (CNWSCreature::Rest 0x39F360 -> GetNearestEnemy with ruleset
// REST_ENEMY_CHECK_DISTANCE, 30 m by default, seen or not).
constexpr float kHideNearbyMetres = 30.0f;
// How many d20s "as many times as necessary" rolls at most before it takes the lowest die that reaches the DC.
constexpr int kHideRollCap = 200;

// Which of the owner's three cases a Hide falls in: in combat (the engine's in-combat flag, or an enemy the hider
// sees - Ritual Adept's test), else an enemy nearby, else none.
enum class HideCase { kNoEnemyNearby, kEnemyNearby, kInCombat };
HideCase HideCaseOf(bool enemy_nearby, bool in_combat);

// One enemy that could see the hider, as the hide starts.
struct HideWatcher {
  bool sees = true;              // the engine has the hider in its sight (range, walls)
  bool in_cone = true;           // inside its vision cone as drawn (facing; all round without cones)
  bool dark_spot = false;        // the hider stands in darkness (the light reading)
  bool darkvision = false;       // its darkvision reaches the hider (it sees the dark as dim)
  bool obscuring_area = false;   // a Fog Cloud or Darkness: the hider, or it, inside one
  bool cover = false;            // the hider behind Three-Quarters or Total Cover from it
  bool larger_between = false;   // a creature at least one size larger than the hider between them
};
// Why a watcher doesn't see the hider (the first reason that holds), or kSeen.
enum class HiddenFrom { kOutOfSight, kHeavilyObscured, kCover, kNaturallyStealthy, kSeen };
HiddenFrom HiddenFromWatcher(const HideWatcher& watcher, bool naturally_stealthy);
// #197, seen clearly (owner, 2026-11-30: "I fall with camp 2"; the 2014 rule, SRD 5.1: "You can't hide from a
// creature that can see you clearly"): the start conditions held to while hidden, and in bright light - a watcher
// that sees the hider (kSeen: in its sight and cone, not Heavily Obscured, no Three-Quarters Cover, no larger creature
// for Naturally Stealthy) with the hider in bright light finds it whatever its Stealth total. Dim light (Lightly
// Obscured), and the dark its darkvision sees as dim, stay a contest. `light`: 0 dark, 1 dim, 2 bright.
constexpr int kLightBright = 2;
bool SeenClearly(const HideWatcher& watcher, int light, bool naturally_stealthy);
// The first watcher that sees the hider (its index), -1 when none does.
int FirstSeeingWatcher(const HideWatcher* watchers, int count, bool naturally_stealthy);
// The start conditions: met with no enemy nearby, else when no watcher sees the hider.
bool HideStartMet(bool enemy_nearby, int first_seeing);

// Naturally Stealthy's creature: at least one size larger than the hider (creaturesize.2da's steps).
bool LargerForNaturallyStealthy(int hider_size, int other_size);
// Whether (cx, cy) stands between a and b: within `radius` of the line a-b, its foot strictly between them.
bool StandsBetween(float ax, float ay, float bx, float by, float cx, float cy, float radius);

// Refused before any roll (no Stealth check): kAttacked - in combat, it attacked this round, so its action went on
// the Attack (owner, 2026-11-30: "go with your recs on all, build it" - B); kActionUsed - in combat, the round's action
// already spent on a Hide; (a Bonus Action's Hide - Cunning Action - is held to neither); kSeen - the start conditions
// not met; kCannotReach15 - no enemy nearby and the best total (a 20 + the Stealth bonus) is under 15. kCastSpell
// (#196; owner, 2026-11-30: "should a spell cast this round also block a Hide in combat, like a swing?" - "1. yes"):
// in combat, it cast a spell with its action this round (the Magic action), checked after kAttacked.
enum class HideRefusal { kNone, kAttacked, kCastSpell, kActionUsed, kSeen, kCannotReach15 };
HideRefusal HideRefusedBeforeRoll(HideCase which, bool start_met, int stealth_bonus, bool action_free,
                                  bool bonus_action, bool attacked_this_round, bool cast_this_round);

// #196: a spell going off took the round's action (the Magic action; a scroll's or a wand's spell too - an item's
// Magic action): a spell (spells.2da UserType 1 - not a feat's, a creature's or an item's own power), not one cast
// through a Bonus Action's feat (rules::TakesBonusAction: Healing Word's, Produce Flame's, Spiritual Weapon: Strike's
// ...), not a potion (drinking one is a Bonus Action, rules::IsPotionBaseItem), not a grenade (thrown: the attack's).
bool CastTakesAction(bool spell, bool bonus_action_feat, bool potion, bool grenade);

// No enemy nearby: d20s rolled until the total (d20 + bonus) is 15 or more - the d20 kept; `rolls` how many it took.
// Past kHideRollCap rolls, the lowest d20 that reaches 15. Only for a bonus whose best total reaches 15.
int HideRollUntilDc(int stealth_bonus, const std::function<int()>& d20, int* rolls);
// One roll: hidden on a total of 15 or more.
bool HideRollHides(int total);
// Whether the Hide takes the round's action: in combat, unless it is a Bonus Action's (Cunning Action).
bool HideCostsAction(HideCase which, bool bonus_action);
// The round's action spent on a Hide is free again when it wasn't spent, when a round of the creature's own ended
// since, or when a round's time (6 s) went by - the Bonus Action's rule (rules::BonusActionFree).
bool HideActionFree(bool spent, bool round_ended_since, long long ms_since_spent);

}  // namespace rules
