#include "check.h"
#include "rules/counterspell.h"
#include "rules/grapple.h"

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
