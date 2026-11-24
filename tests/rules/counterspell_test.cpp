#include "check.h"
#include "rules/counterspell.h"
#include "rules/grapple.h"

#include <string>
#include <vector>

using namespace rules;

// #39 level 3 build 1b (owner, 2026-11-24: "it's good"): when Counterspell is taken, and its settings' records.
TEST(CounterspellSettings) {
  // (1) the level: the record's 0 is the default 3+, 10 off; the button cycles 3+ ... 9+, off, 1+.
  CHECK_EQ(CounterLevelFromRecord(0), 3);
  CHECK_EQ(CounterLevelFromRecord(5), 5);
  CHECK_EQ(CounterLevelFromRecord(10), 0);
  CHECK_EQ(CounterLevelFromRecord(42), 3);
  CHECK_EQ(CounterLevelFromRecord(-1), 3);
  CHECK_EQ(CounterLevelRecord(3), 0);
  CHECK_EQ(CounterLevelRecord(1), 1);
  CHECK_EQ(CounterLevelRecord(0), 10);
  for (int level = 0; level <= 9; ++level) CHECK_EQ(CounterLevelFromRecord(CounterLevelRecord(level)), level);
  CHECK_EQ(NextCounterLevel(3), 4);
  CHECK_EQ(NextCounterLevel(9), 0);
  CHECK_EQ(NextCounterLevel(0), 1);
  // (2) the picks.
  CHECK_EQ(CounterPickFromRecord(0) == CounterPick::kByLevel, true);
  CHECK_EQ(CounterPickFromRecord(1) == CounterPick::kAlways, true);
  CHECK_EQ(CounterPickFromRecord(2) == CounterPick::kNever, true);
  CHECK_EQ(CounterPickFromRecord(7) == CounterPick::kByLevel, true);
  // When: by level from 3+ (a level 1 spell not, a level 3 or an upcast 4 yes); Always over the level, a cantrip too,
  // and with the level off; Never over everything; (3) aimed at us only.
  const CounterSettings defaults;
  CHECK_EQ(CounterspellWanted(defaults, CounterPick::kByLevel, 1, true), false);
  CHECK_EQ(CounterspellWanted(defaults, CounterPick::kByLevel, 3, true), true);
  CHECK_EQ(CounterspellWanted(defaults, CounterPick::kByLevel, 4, false), true);
  CHECK_EQ(CounterspellWanted(defaults, CounterPick::kAlways, 0, false), true);
  CHECK_EQ(CounterspellWanted(defaults, CounterPick::kNever, 9, true), false);
  CounterSettings off;
  off.from_level = 0;
  CHECK_EQ(CounterspellWanted(off, CounterPick::kByLevel, 9, true), false);
  CHECK_EQ(CounterspellWanted(off, CounterPick::kAlways, 1, true), true);
  CounterSettings aimed;
  aimed.aimed_only = true;
  CHECK_EQ(CounterspellWanted(aimed, CounterPick::kByLevel, 3, false), false);
  CHECK_EQ(CounterspellWanted(aimed, CounterPick::kByLevel, 3, true), true);
  CHECK_EQ(CounterspellWanted(aimed, CounterPick::kAlways, 3, false), false);
  CounterSettings one;
  one.from_level = 1;
  CHECK_EQ(CounterspellWanted(one, CounterPick::kByLevel, 1, false), true);
  CHECK_EQ(CounterspellWanted(one, CounterPick::kByLevel, 0, false), false);  // a cantrip: below 1+
}

// Who can and what: 60 feet; a spell with V, S or M; the "Spells seen" list.
TEST(CounterspellReachAndSeen) {
  const float sixty = FeetToMetres(60);
  CHECK_EQ(CounterspellReaches(sixty - 0.1f, 0.0f), true);
  CHECK_EQ(CounterspellReaches(sixty + 0.2f, 0.0f), false);
  CHECK_EQ(CounterspellReaches(sixty + 0.2f, 0.5f), true);
  CHECK_EQ(CounterableComponents("vs", false), true);
  CHECK_EQ(CounterableComponents("s", false), true);
  CHECK_EQ(CounterableComponents("V", false), true);
  CHECK_EQ(CounterableComponents("****", false), false);
  CHECK_EQ(CounterableComponents("", true), true);
  CHECK_EQ(CounterableComponents("", false), false);
  std::vector<int> seen;
  NoteSpellSeen(&seen, 58, 3);
  NoteSpellSeen(&seen, 107, 3);
  NoteSpellSeen(&seen, 58, 3);  // seen again: to the front, once
  CHECK_EQ(seen.size(), 2u);
  CHECK_EQ(seen[0], 58);
  CHECK_EQ(seen[1], 107);
  NoteSpellSeen(&seen, 10, 3);
  NoteSpellSeen(&seen, 101, 3);  // past the three kept: the oldest goes
  CHECK_EQ(seen.size(), 3u);
  CHECK_EQ(seen[0], 101);
  CHECK_EQ(seen[2], 58);
  NoteSpellSeen(&seen, -1, 3);  // no spell: nothing noted
  CHECK_EQ(seen.size(), 3u);
  CHECK_EQ(seen[0], 101);
  CHECK_EQ(kSpellsSeenKept, 7u);
}

// The owner's CS tests (2026-11-24): why a counter isn't taken - the first reason, the settings before the slot and the
// Reaction; a player told once when it has no slot left. Breaks caught: a reason out of order (CS-7's Haste on itself
// reported as "no Reaction"), a neutral's cast countered, the no-slot line every cast or never again after a rest.
TEST(CounterspellSkipsAndNoSlotTold) {
  CounterFacts all;
  CHECK_EQ(FirstCounterSkip(all) == CounterSkip::kNone, true);
  CounterFacts f;
  f.enemy = false;
  f.in_range = false;
  f.wanted = false;
  CHECK_EQ(FirstCounterSkip(f) == CounterSkip::kNotEnemy, true);  // a neutral caster: never countered
  f = CounterFacts();
  f.in_range = false;
  f.sees = false;
  CHECK_EQ(FirstCounterSkip(f) == CounterSkip::kOutOfRange, true);
  f = CounterFacts();
  f.sees = false;
  f.incapacitated = true;
  CHECK_EQ(FirstCounterSkip(f) == CounterSkip::kCantSee, true);
  f = CounterFacts();
  f.incapacitated = true;
  f.wanted = false;
  CHECK_EQ(FirstCounterSkip(f) == CounterSkip::kIncapacitated, true);
  f = CounterFacts();
  f.wanted = false;  // CS-7's Haste on itself with aimed at us on, and no Reaction: the settings are the reason
  f.has_source = false;
  f.reaction_ready = false;
  CHECK_EQ(FirstCounterSkip(f) == CounterSkip::kSettings, true);
  f = CounterFacts();
  f.has_source = false;
  f.reaction_ready = false;
  CHECK_EQ(FirstCounterSkip(f) == CounterSkip::kNoSlot, true);
  f = CounterFacts();
  f.reaction_ready = false;
  CHECK_EQ(FirstCounterSkip(f) == CounterSkip::kNoReaction, true);
  CHECK_EQ(std::string(CounterSkipText(CounterSkip::kNoReaction)) == "no Reaction left this round", true);
  CHECK_EQ(std::string(CounterSkipText(CounterSkip::kNotEnemy)) == "not its enemy", true);
  CHECK_EQ(std::string(CounterSkipText(CounterSkip::kOutOfRange)) == "past its 60 feet", true);
  // The no-slot line: once, then again only after a slot came back.
  bool told = false;
  CHECK_EQ(TellNoSlotNow(CounterSkip::kNoSlot, false, &told), true);
  CHECK_EQ(told, true);
  CHECK_EQ(TellNoSlotNow(CounterSkip::kNoSlot, false, &told), false);  // the next cast: not again
  CHECK_EQ(TellNoSlotNow(CounterSkip::kSettings, false, &told), false);
  CHECK_EQ(TellNoSlotNow(CounterSkip::kNone, true, &told), false);     // a rest: slots back
  CHECK_EQ(told, false);
  CHECK_EQ(TellNoSlotNow(CounterSkip::kNoSlot, false, &told), true);   // run out again: told again
  bool fresh = false;
  CHECK_EQ(TellNoSlotNow(CounterSkip::kSettings, false, &fresh), false);  // not wanted anyway: nothing to say
  CHECK_EQ(TellNoSlotNow(CounterSkip::kNotEnemy, false, &fresh), false);
  CHECK_EQ(fresh, false);
  CHECK_EQ(TellNoSlotNow(CounterSkip::kNoSlot, false, nullptr), false);
}
