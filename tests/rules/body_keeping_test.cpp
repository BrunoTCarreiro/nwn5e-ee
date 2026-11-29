#include "check.h"
#include "rules/body_keeping.h"
#include "rules/spells2024.h"

#include <set>
#include <vector>

using namespace rules;

// #39 level 3 (owner, 2026-11-24: "Revivify: B"; "C2: always, 40 max for now / go with your recs for the rest"): the
// corpse investigation's body-keeping.
TEST(BodyKeepingWhichDeaths) {
  DyingBody npc;
  npc.in_area = true;
  CHECK_EQ(TakesOverDeath(npc), true);  // an ordinary NPC (C2: every one)
  DyingBody body = npc;
  body.player = true;
  CHECK_EQ(TakesOverDeath(body), false);  // a player character: the module's death
  body = npc;
  body.associate = true;
  CHECK_EQ(TakesOverDeath(body), false);  // associates: their own death scripts
  body = npc;
  body.destroyable = false;
  CHECK_EQ(TakesOverDeath(body), false);  // a module keeps it already
  body = npc;
  body.lootable = true;
  CHECK_EQ(TakesOverDeath(body), false);  // the engine keeps a Lootable one itself
  body = npc;
  body.spectacular = true;
  CHECK_EQ(TakesOverDeath(body), false);  // a gory death leaves no body
  body = npc;
  body.engine_decays = false;
  CHECK_EQ(TakesOverDeath(body), false);  // a decay time of a game day or more: the engine never decays it
  body = npc;
  body.load_game = true;
  CHECK_EQ(TakesOverDeath(body), false);  // a saved game's dead, loading
  body = npc;
  body.in_area = false;
  CHECK_EQ(TakesOverDeath(body), false);
}

// 0.99.155 (KB-1: "Body disappears. Loot is correct"): a weapon's kill reaches the death at 0 HP, dead already, and is
// kept like any other. A second death on a kept body is taken again (its decay put off), whatever its flags say now.
TEST(BodyKeepingSecondDeath) {
  DyingBody kept;
  kept.in_area = true;
  kept.kept = true;
  CHECK_EQ(TakesOverDeath(kept), true);
  DyingBody body = kept;
  body.destroyable = false;
  CHECK_EQ(TakesOverDeath(body), true);  // the engine's decay put off again; after it, the module's
  body = kept;
  body.lootable = true;
  CHECK_EQ(TakesOverDeath(body), true);
  body = kept;
  body.engine_decays = false;
  CHECK_EQ(TakesOverDeath(body), true);
  body = kept;
  body.spectacular = true;
  CHECK_EQ(TakesOverDeath(body), false);  // gory: no body left to keep
  body = kept;
  body.associate = true;
  CHECK_EQ(TakesOverDeath(body), false);
  body = kept;
  body.player = true;
  CHECK_EQ(TakesOverDeath(body), false);
  body = kept;
  body.load_game = true;
  CHECK_EQ(TakesOverDeath(body), false);
  body = kept;
  body.in_area = false;
  CHECK_EQ(TakesOverDeath(body), false);
  // An earlier death went to its module (its OnDeath, a script changed its flags): the module's still, kept or not.
  body = kept;
  body.modules = true;
  CHECK_EQ(TakesOverDeath(body), false);
  body.kept = false;
  CHECK_EQ(TakesOverDeath(body), false);
  body.modules = false;
  CHECK_EQ(TakesOverDeath(body), true);

  DeadBody dead;
  dead.dead = true;
  dead.kept = true;
  CHECK_EQ(AfterTheDeath(dead) == AfterDeath::kStillKept, true);  // as it was: no new record, no second bag
  dead.flags_changed = true;
  CHECK_EQ(AfterTheDeath(dead) == AfterDeath::kEnginesDecay, true);
  dead.flags_changed = false;
  dead.destroyable = false;
  CHECK_EQ(AfterTheDeath(dead) == AfterDeath::kEnginesDecay, true);
  dead.destroyable = true;
  dead.lootable = true;
  CHECK_EQ(AfterTheDeath(dead) == AfterDeath::kNothing, true);
  dead.lootable = false;
  dead.dead = false;
  CHECK_EQ(AfterTheDeath(dead) == AfterDeath::kNothing, true);
  dead.dead = true;
  dead.kept = false;
  CHECK_EQ(AfterTheDeath(dead) == AfterDeath::kKeep, true);
}

TEST(BodyKeepingAfterTheDeath) {
  DeadBody body;
  body.dead = true;
  CHECK_EQ(AfterTheDeath(body) == AfterDeath::kKeep, true);
  body.flags_changed = true;  // its OnDeath: SetIsDestroyable(TRUE, TRUE, TRUE), a module's choice
  CHECK_EQ(AfterTheDeath(body) == AfterDeath::kEnginesDecay, true);
  body.flags_changed = false;
  body.destroyable = false;  // its OnDeath kept it for its story
  CHECK_EQ(AfterTheDeath(body) == AfterDeath::kEnginesDecay, true);
  body.destroyable = true;
  body.lootable = true;  // made Lootable in its OnDeath: the engine's bag at once, no decay
  CHECK_EQ(AfterTheDeath(body) == AfterDeath::kNothing, true);
  body.lootable = false;
  body.dead = false;  // an immortal creature at 1 HP
  CHECK_EQ(AfterTheDeath(body) == AfterDeath::kNothing, true);
}

TEST(BodyKeepingBagAndClick) {
  // The bag at the engine's time: death + its decay time (5 s for most).
  CHECK_EQ(BagDue(14999, 10000, 5000), false);
  CHECK_EQ(BagDue(15000, 10000, 5000), true);
  CHECK_EQ(BagDue(70000, 10000, 60000), true);
  CHECK_EQ(BagDue(69999, 10000, 60000), false);
  CHECK_EQ(BagDue(5000, 10000, 5000), false);  // a clock behind the death: not yet
  // Clickable for Revivify's minute.
  CHECK_EQ(kRevivifySeconds, 60);
  CHECK_EQ(ClickableNow(10000, 10000), true);
  CHECK_EQ(ClickableNow(70000, 10000), true);
  CHECK_EQ(ClickableNow(70001, 10000), false);
  CHECK_EQ(ClickableNow(5000, 10000), true);  // a clock behind the death: still its minute
}

TEST(BodyKeepingTheBodyIsTheContainer) {
  // #194: clickable while it holds its loot (a click opens it), and in Revivify's minute.
  CHECK_EQ(KeptBodyClickable(70000, 10000, true, false), true);    // the minute's last moment, nothing to loot
  CHECK_EQ(KeptBodyClickable(70001, 10000, true, false), false);   // after it, nothing to loot: not clickable
  CHECK_EQ(KeptBodyClickable(70001, 10000, true, true), true);     // after it, still holding its loot
  CHECK_EQ(KeptBodyClickable(900000, 10000, true, true), true);
  CHECK_EQ(KeptBodyClickable(10000, 10000, false, false), false);  // found again after a load: no minute
  CHECK_EQ(KeptBodyClickable(10000, 10000, false, true), true);    // ... but its loot
}

TEST(BodyKeepingCapLetsTheOldestGo) {
  CHECK_EQ(kKeptBodiesPerArea, 40);  // C2: "40 max for now"
  KeptBodies bodies;
  CHECK_EQ(bodies.Keep(100, 8, kKeptBodiesPerArea).empty(), true);  // another area's, the oldest of all
  for (uint32_t id = 1; id <= 40; ++id) CHECK_EQ(bodies.Keep(id, 7, kKeptBodiesPerArea).empty(), true);
  CHECK_EQ(bodies.CountIn(7), 40);
  std::vector<uint32_t> gone = bodies.Keep(41, 7, kKeptBodiesPerArea);  // the 41st: the area's oldest goes
  CHECK_EQ(gone.size(), 1u);
  CHECK_EQ(gone[0], 1u);
  CHECK_EQ(bodies.CountIn(7), 40);
  CHECK_EQ(bodies.Has(1), false);
  CHECK_EQ(bodies.Has(100), true);  // not the other area's, older as it is
  CHECK_EQ(bodies.CountIn(8), 1);
  gone = bodies.Keep(42, 7, kKeptBodiesPerArea);
  CHECK_EQ(gone.size(), 1u);
  CHECK_EQ(gone[0], 2u);
  // A lower cap (the test command's) lets go as many as it takes, oldest first.
  gone = bodies.Keep(43, 7, 3);
  CHECK_EQ(gone.size(), 38u);
  CHECK_EQ(gone[0], 3u);
  CHECK_EQ(gone[37], 40u);
  CHECK_EQ(bodies.CountIn(7), 3);
  const std::vector<uint32_t> ids = bodies.Ids();
  CHECK_EQ(ids.size(), 4u);
  CHECK_EQ(ids[0], 100u);
  CHECK_EQ(ids[1], 41u);
  CHECK_EQ(ids[3], 43u);
  CHECK_EQ(bodies.Keep(50, 9, 0).empty(), true);  // a cap under 1 is 1
  CHECK_EQ(bodies.Keep(51, 9, 0).size(), 1u);
}

TEST(BodyKeepingKeptAgainAndForgotten) {
  KeptBodies bodies;
  bodies.Keep(1, 7, 2);
  bodies.Keep(2, 7, 2);
  CHECK_EQ(bodies.Keep(1, 7, 2).empty(), true);  // dead a second time: the newest now, not a second entry
  CHECK_EQ(bodies.Size(), 2u);
  std::vector<uint32_t> gone = bodies.Keep(3, 7, 2);
  CHECK_EQ(gone.size(), 1u);
  CHECK_EQ(gone[0], 2u);
  CHECK_EQ(bodies.Forget(1), true);  // revived, or gone
  CHECK_EQ(bodies.Forget(1), false);
  CHECK_EQ(bodies.Has(3), true);
  CHECK_EQ(bodies.Size(), 1u);
  bodies.Clear();
  CHECK_EQ(bodies.Size(), 0u);
}

TEST(BodyKeepingLetGoWhereNoPlayer) {
  KeptBodies bodies;
  bodies.Keep(1, 7, kKeptBodiesPerArea);
  bodies.Keep(2, 8, kKeptBodiesPerArea);
  bodies.Keep(3, 7, kKeptBodiesPerArea);
  bodies.Keep(4, 9, kKeptBodiesPerArea);
  std::vector<uint32_t> gone = bodies.LetGoWhereNoPlayer({7, 9});  // the party left area 8
  CHECK_EQ(gone.size(), 1u);
  CHECK_EQ(gone[0], 2u);
  CHECK_EQ(bodies.Size(), 3u);
  bodies.MoveTo(3, 8);  // a script carried a body off
  gone = bodies.LetGoWhereNoPlayer({7, 9});
  CHECK_EQ(gone.size(), 1u);
  CHECK_EQ(gone[0], 3u);
  gone = bodies.LetGoWhereNoPlayer({});  // no player anywhere (between areas, a load): every body
  CHECK_EQ(gone.size(), 2u);
  CHECK_EQ(gone[0], 1u);
  CHECK_EQ(gone[1], 4u);
  CHECK_EQ(bodies.Size(), 0u);
}
