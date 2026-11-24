#include "check.h"
#include "rules/grapple.h"
#include "rules/guardian_picks.h"

#include <vector>

using namespace rules;

// #39 level 3 build 2 (owner, 2026-11-24: "Spirit guardians: A by default, B should be toggleable in the options"):
// the picker's rows and the picks the cast keeps.
TEST(GuardianPickerRows) {
  const uint32_t me = 0x10;
  const float reach = FeetToMetres(kGuardianPickFeet) + 0.5f;
  std::vector<GuardianCandidate> c = {
      {0x21, 9.0f, true, true},     // an enemy
      {0x22, 3.0f, false, true},    // an ally or a neutral creature, nearer
      {0x23, 5.0f, true, false},    // not seen
      {0x24, 25.0f, true, true},    // beyond 60 feet
      {me, 0.0f, false, true},      // the caster
      {0x25, 9.0f, false, true},    // as near as 0x21: the lower id first
  };
  std::vector<GuardianRow> rows = GuardianPickRows(me, c, reach);
  CHECK_EQ(rows.size(), 3u);
  if (rows.size() == 3u) {
    CHECK_EQ(rows[0].id, 0x22u);
    CHECK_EQ(rows[0].affected, false);  // A's pick: not an enemy, unaffected
    CHECK_EQ(rows[1].id, 0x21u);
    CHECK_EQ(rows[1].affected, true);   // an enemy, affected
    CHECK_EQ(rows[2].id, 0x25u);
  }
  // At most ten, the nearest.
  c.clear();
  for (uint32_t i = 0; i < 14; ++i) c.push_back({0x40 + i, 15.0f - static_cast<float>(i), true, true});
  rows = GuardianPickRows(me, c, reach);
  CHECK_EQ(static_cast<int>(rows.size()), kGuardianPickRows);
  if (!rows.empty()) {
    CHECK_EQ(rows.front().id, 0x4Du);
    CHECK_EQ(rows.back().id, 0x44u);
  }
  // Switching, and a creature added from the world (switched from its default).
  rows = GuardianPickRows(me, {{0x21, 9.0f, true, true}, {0x22, 3.0f, false, true}}, reach);
  CHECK_EQ(ToggleGuardianRow(&rows, 0x21), true);
  CHECK_EQ(ToggleGuardianRow(&rows, 0x22), true);
  CHECK_EQ(ToggleGuardianRow(&rows, 0x99), false);
  CHECK_EQ(AddGuardianRow(&rows, me, 0x30, false), true);  // a neutral one clicked: included
  CHECK_EQ(AddGuardianRow(&rows, me, 0x31, true), true);   // an enemy clicked: spared
  CHECK_EQ(AddGuardianRow(&rows, me, 0x30, false), false);  // listed already
  CHECK_EQ(AddGuardianRow(&rows, me, me, false), false);    // never the caster
  const GuardianPicks picks = GuardianPicksOf(rows);
  CHECK_EQ(GuardianPickOf(picks, 0x21) == GuardianPick::kUnaffected, true);  // an enemy spared
  CHECK_EQ(GuardianPickOf(picks, 0x22) == GuardianPick::kAffected, true);    // a neutral one included
  CHECK_EQ(GuardianPickOf(picks, 0x30) == GuardianPick::kAffected, true);
  CHECK_EQ(GuardianPickOf(picks, 0x31) == GuardianPick::kUnaffected, true);
  CHECK_EQ(GuardianPickOf(picks, 0x77) == GuardianPick::kNone, true);
  CHECK_EQ(picks.affected.size() + picks.unaffected.size(), rows.size());
  std::vector<GuardianRow> full;
  for (uint32_t i = 0; i < 10; ++i) full.push_back({0x50 + i, true, true});
  CHECK_EQ(AddGuardianRow(&full, me, 0x70, true), false);  // the rows full
}

TEST(GuardianPickerAffects) {
  // Picked at the cast: as picked, whatever it is.
  CHECK_EQ(SpiritGuardiansAffectsPicked(false, true, GuardianPick::kUnaffected), false);
  CHECK_EQ(SpiritGuardiansAffectsPicked(false, false, GuardianPick::kAffected), true);
  // Not picked (unseen, farther, come later; or no picker): A's default.
  CHECK_EQ(SpiritGuardiansAffectsPicked(false, true, GuardianPick::kNone), true);
  CHECK_EQ(SpiritGuardiansAffectsPicked(false, false, GuardianPick::kNone), false);
  // Never the caster.
  CHECK_EQ(SpiritGuardiansAffectsPicked(true, true, GuardianPick::kAffected), false);
  CHECK_EQ(SpiritGuardiansAffectsPicked(true, true, GuardianPick::kNone), false);
}
