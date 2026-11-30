#include <vector>

#include "check.h"
#include "rules/hide_start.h"

using namespace rules;

namespace {
HideWatcher Seeing() {
  HideWatcher w;  // in its sight and cone, lit, no cover, nothing between
  return w;
}
// A d20 that gives the listed dice in turn (the last one again once they run out).
struct Dice {
  std::vector<int> dice;
  size_t next = 0;
  int operator()() { return dice[next < dice.size() ? next++ : dice.size() - 1]; }
};
}  // namespace

// #195 (owner, 2026-11-30): the three cases. Breaks caught: combat not first, nearby ignored.
TEST(HideCaseFromNearbyAndCombat) {
  CHECK_EQ(HideCaseOf(false, false) == HideCase::kNoEnemyNearby, true);
  CHECK_EQ(HideCaseOf(true, false) == HideCase::kEnemyNearby, true);
  CHECK_EQ(HideCaseOf(true, true) == HideCase::kInCombat, true);
  CHECK_EQ(HideCaseOf(false, true) == HideCase::kInCombat, true);  // a fight farther off than 30 m
}

// #195: one watcher - out of its sight or cone, Heavily Obscured (dark without darkvision, a fog), behind cover,
// Naturally Stealthy's larger creature; else seen. Breaks caught: any reason dropped or taken for another, darkvision
// not seeing the dark, darkvision seeing through a fog, the larger creature counted for anyone.
TEST(HideStartPerWatcher) {
  HideWatcher w = Seeing();
  CHECK_EQ(HiddenFromWatcher(w, false) == HiddenFrom::kSeen, true);
  w.sees = false;
  CHECK_EQ(HiddenFromWatcher(w, false) == HiddenFrom::kOutOfSight, true);  // past its range, a wall
  w = Seeing();
  w.in_cone = false;
  CHECK_EQ(HiddenFromWatcher(w, false) == HiddenFrom::kOutOfSight, true);  // behind it, outside its cone
  w = Seeing();
  w.dark_spot = true;
  CHECK_EQ(HiddenFromWatcher(w, false) == HiddenFrom::kHeavilyObscured, true);
  w.darkvision = true;
  CHECK_EQ(HiddenFromWatcher(w, false) == HiddenFrom::kSeen, true);  // darkvision sees the dark
  w.obscuring_area = true;
  CHECK_EQ(HiddenFromWatcher(w, false) == HiddenFrom::kHeavilyObscured, true);  // not a fog
  w = Seeing();
  w.obscuring_area = true;
  CHECK_EQ(HiddenFromWatcher(w, false) == HiddenFrom::kHeavilyObscured, true);
  w = Seeing();
  w.cover = true;
  CHECK_EQ(HiddenFromWatcher(w, false) == HiddenFrom::kCover, true);
  w = Seeing();
  w.larger_between = true;
  CHECK_EQ(HiddenFromWatcher(w, false) == HiddenFrom::kSeen, true);  // not Naturally Stealthy
  CHECK_EQ(HiddenFromWatcher(w, true) == HiddenFrom::kNaturallyStealthy, true);
  CHECK_EQ(HiddenFromWatcher(Seeing(), true) == HiddenFrom::kSeen, true);  // nothing between
}

// #197 (owner, 2026-11-30: "I fall with camp 2"): seen clearly - seen as #195 reads it, and in bright light - finds
// whatever the Stealth total; dim light, the dark (darkvision's dim too), out of its sight or cone, a fog, cover and
// Naturally Stealthy's larger creature stay a contest. Breaks caught: dim counted as bright, the light ignored, the
// #195 reasons ignored (any one of them).
TEST(HideSeenClearly) {
  const int dark = 0, dim = 1, bright = kLightBright;
  CHECK_EQ(SeenClearly(Seeing(), bright, false), true);
  CHECK_EQ(SeenClearly(Seeing(), dim, false), false);  // Lightly Obscured: still a contest
  CHECK_EQ(SeenClearly(Seeing(), dark, false), false);
  HideWatcher w = Seeing();
  w.dark_spot = true;
  w.darkvision = true;
  CHECK_EQ(SeenClearly(w, dark, false), false);  // darkvision sees the dark as dim: a contest
  w = Seeing();
  w.sees = false;
  CHECK_EQ(SeenClearly(w, bright, false), false);
  w = Seeing();
  w.in_cone = false;
  CHECK_EQ(SeenClearly(w, bright, false), false);  // out of its cone
  w = Seeing();
  w.obscuring_area = true;
  CHECK_EQ(SeenClearly(w, bright, false), false);  // a Fog Cloud or Darkness
  w = Seeing();
  w.cover = true;
  CHECK_EQ(SeenClearly(w, bright, false), false);  // Three-Quarters Cover or more
  w = Seeing();
  w.larger_between = true;
  CHECK_EQ(SeenClearly(w, bright, false), true);   // not Naturally Stealthy
  CHECK_EQ(SeenClearly(w, bright, true), false);   // Naturally Stealthy: a larger creature between
}

// #195: every watcher counts; with no enemy nearby the conditions are met anywhere. Breaks caught: only the first
// watcher checked, the last one skipped, nearby ignored, met with a watcher seeing.
TEST(HideStartAllWatchers) {
  HideWatcher hidden = Seeing();
  hidden.in_cone = false;
  const HideWatcher one[] = {hidden, hidden, Seeing()};
  CHECK_EQ(FirstSeeingWatcher(one, 3, false), 2);
  CHECK_EQ(FirstSeeingWatcher(one, 2, false), -1);
  const HideWatcher two[] = {Seeing(), hidden};
  CHECK_EQ(FirstSeeingWatcher(two, 2, false), 0);
  CHECK_EQ(FirstSeeingWatcher(nullptr, 0, false), -1);
  CHECK_EQ(HideStartMet(true, -1), true);
  CHECK_EQ(HideStartMet(true, 0), false);
  CHECK_EQ(HideStartMet(true, 2), false);
  CHECK_EQ(HideStartMet(false, 0), true);  // no enemy nearby: hide anywhere
}

// #195, Naturally Stealthy: one size larger or more, standing between the two. Breaks caught: the same size counted,
// two sizes not, a creature behind the hider or behind the enemy counted, one off the line counted.
TEST(HideNaturallyStealthyCreature) {
  CHECK_EQ(LargerForNaturallyStealthy(2, 3), true);  // Small hider, Medium creature
  CHECK_EQ(LargerForNaturallyStealthy(2, 4), true);
  CHECK_EQ(LargerForNaturallyStealthy(2, 2), false);
  CHECK_EQ(LargerForNaturallyStealthy(3, 2), false);
  CHECK_EQ(StandsBetween(0, 0, 10, 0, 5, 0.5f, 0.8f), true);
  CHECK_EQ(StandsBetween(0, 0, 10, 0, 5, 0.9f, 0.8f), false);   // off the line
  CHECK_EQ(StandsBetween(0, 0, 10, 0, -1, 0, 0.8f), false);     // behind the hider
  CHECK_EQ(StandsBetween(0, 0, 10, 0, 11, 0, 0.8f), false);     // behind the enemy
  CHECK_EQ(StandsBetween(0, 0, 0, 0, 0, 0, 0.8f), false);       // no line
}

// #195: refused before a roll. Breaks caught: the action check out of combat or for a Cunning Action, the start
// conditions ignored, 20 + bonus 14 / 15 off by one, the best-total check with an enemy nearby; (owner, 2026-11-30:
// "go with your recs on all, build it") an attack this round not refusing in combat, refusing a Cunning Action or out
// of combat, or coming after the action check.
TEST(HideRefusedBeforeTheRoll) {
  using R = HideRefusal;
  const HideCase combat = HideCase::kInCombat, nearby = HideCase::kEnemyNearby, none = HideCase::kNoEnemyNearby;
  // (case, start met, bonus, action free, Cunning Action, attacked this round)
  CHECK_EQ(HideRefusedBeforeRoll(combat, true, 5, false, false, false, false) == R::kActionUsed, true);
  CHECK_EQ(HideRefusedBeforeRoll(combat, true, 5, false, true, false, false) == R::kNone, true);  // Cunning Action
  CHECK_EQ(HideRefusedBeforeRoll(combat, true, 5, true, false, false, false) == R::kNone, true);
  CHECK_EQ(HideRefusedBeforeRoll(nearby, true, 5, false, false, false, false) == R::kNone, true);
  CHECK_EQ(HideRefusedBeforeRoll(combat, false, 5, true, false, false, false) == R::kSeen, true);
  CHECK_EQ(HideRefusedBeforeRoll(nearby, false, 5, true, false, false, false) == R::kSeen, true);
  CHECK_EQ(HideRefusedBeforeRoll(none, true, -6, true, false, false, false) == R::kCannotReach15, true);
  CHECK_EQ(HideRefusedBeforeRoll(none, true, -5, true, false, false, false) == R::kNone, true);
  CHECK_EQ(HideRefusedBeforeRoll(nearby, true, -6, true, false, false, false) == R::kNone, true);
  // It attacked this round.
  CHECK_EQ(HideRefusedBeforeRoll(combat, true, 5, true, false, true, false) == R::kAttacked, true);
  CHECK_EQ(HideRefusedBeforeRoll(combat, true, 5, false, false, true, false) == R::kAttacked, true);  // before the action
  CHECK_EQ(HideRefusedBeforeRoll(combat, true, 5, true, true, true, false) == R::kNone, true);       // Cunning Action
  CHECK_EQ(HideRefusedBeforeRoll(nearby, true, 5, true, false, true, false) == R::kNone, true);
  CHECK_EQ(HideRefusedBeforeRoll(none, true, 5, true, false, true, false) == R::kNone, true);
}

// #196 (owner, 2026-11-30: "should a spell cast this round also block a Hide in combat, like a swing?" - "1. yes"): a
// spell cast with its action this round refuses a Hide in combat. Breaks caught: the cast ignored, refusing a Cunning
// Action or out of combat, coming before the attack or after the action check.
TEST(HideRefusedAfterASpellThisRound) {
  using R = HideRefusal;
  const HideCase combat = HideCase::kInCombat, nearby = HideCase::kEnemyNearby, none = HideCase::kNoEnemyNearby;
  // (case, start met, bonus, action free, Cunning Action, attacked this round, cast this round)
  CHECK_EQ(HideRefusedBeforeRoll(combat, true, 5, true, false, false, true) == R::kCastSpell, true);
  CHECK_EQ(HideRefusedBeforeRoll(combat, false, 5, true, false, false, true) == R::kCastSpell, true);  // before seen
  CHECK_EQ(HideRefusedBeforeRoll(combat, true, 5, false, false, false, true) == R::kCastSpell, true);  // before the action
  CHECK_EQ(HideRefusedBeforeRoll(combat, true, 5, true, false, true, true) == R::kAttacked, true);     // the attack first
  CHECK_EQ(HideRefusedBeforeRoll(combat, true, 5, true, true, false, true) == R::kNone, true);         // Cunning Action
  CHECK_EQ(HideRefusedBeforeRoll(combat, true, 5, false, true, true, true) == R::kNone, true);         // Cunning Action
  CHECK_EQ(HideRefusedBeforeRoll(nearby, true, 5, true, false, false, true) == R::kNone, true);
  CHECK_EQ(HideRefusedBeforeRoll(none, true, 5, true, false, false, true) == R::kNone, true);
}

// #196: what a spell going off counts as - the round's action unless a Bonus Action's feat cast it, a potion was drunk
// or a grenade thrown; not a spell (a feat's or a creature's power): no cast. Breaks caught: each exception ignored,
// a power counted.
TEST(ASpellGoingOffTakesTheAction) {
  CHECK_EQ(CastTakesAction(true, false, false, false), true);   // Fireball; a scroll's, a wand's
  CHECK_EQ(CastTakesAction(true, true, false, false), false);   // Healing Word through its feat
  CHECK_EQ(CastTakesAction(true, false, true, false), false);   // a potion
  CHECK_EQ(CastTakesAction(true, false, false, true), false);   // a grenade
  CHECK_EQ(CastTakesAction(false, false, false, false), false); // Rage, Turn Undead: not a spell
}

// #195: the rolls. No enemy nearby: until the total is 15 or more (the die kept, the count); one roll otherwise, 15
// hides and 14 doesn't. Breaks caught: the first die kept, 14 taken as 15, the count off, the cap's die wrong.
TEST(HideRollsAndTheDc) {
  Dice dice{{3, 9, 10, 18}};
  int rolls = 0;
  CHECK_EQ(HideRollUntilDc(5, std::ref(dice), &rolls), 10);  // 3 + 5, 9 + 5 = 14 fall short; 10 + 5 = 15
  CHECK_EQ(rolls, 3);
  Dice first{{15}};
  CHECK_EQ(HideRollUntilDc(0, std::ref(first), &rolls), 15);
  CHECK_EQ(rolls, 1);
  Dice never{{1}};
  CHECK_EQ(HideRollUntilDc(2, std::ref(never), &rolls), 13);  // the cap: the lowest die reaching 15
  CHECK_EQ(rolls, kHideRollCap);
  CHECK_EQ(HideRollHides(15), true);
  CHECK_EQ(HideRollHides(14), false);
}

// #195: in combat the Hide takes the round's action, free again after a round of its own ended or 6 s. Breaks
// caught: the cost out of combat, for a Cunning Action, the action never freed or freed at once.
TEST(HideTakesTheRoundsAction) {
  CHECK_EQ(HideCostsAction(HideCase::kInCombat, false), true);
  CHECK_EQ(HideCostsAction(HideCase::kInCombat, true), false);
  CHECK_EQ(HideCostsAction(HideCase::kEnemyNearby, false), false);
  CHECK_EQ(HideCostsAction(HideCase::kNoEnemyNearby, false), false);
  CHECK_EQ(HideActionFree(false, false, 0), true);
  CHECK_EQ(HideActionFree(true, false, 1000), false);  // the same round: a second Hide refused
  CHECK_EQ(HideActionFree(true, true, 1000), true);
  CHECK_EQ(HideActionFree(true, false, 6000), true);
  CHECK_EQ(HideActionFree(true, false, 5999), false);
}
