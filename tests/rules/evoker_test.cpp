#include "check.h"
#include "rules/evoker.h"

#include <vector>

using namespace rules;

// #47 1d: Potent Cantrip (Wizard 3), SRD 5.2.1 p. 82 - half the damage on a miss or a successful save.
TEST(EvokerPotentCantrip) {
  CHECK_EQ(HasPotentCantrip(2), false);
  CHECK_EQ(HasPotentCantrip(3), true);
  CHECK_EQ(PotentCantripDamage(9, 3), 4);  // rounded down
  CHECK_EQ(PotentCantripDamage(10, 3), 5);
  CHECK_EQ(PotentCantripDamage(1, 3), 0);
  CHECK_EQ(PotentCantripDamage(9, 2), 0);  // not yet an Evoker
  CHECK_EQ(PotentCantripDamage(0, 5), 0);
}

namespace {
SculptCandidate Candidate(uint32_t id, bool party, bool friendly, float distance, bool seen = true,
                          bool caster = false) {
  SculptCandidate c;
  c.id = id;
  c.party = party;
  c.friendly = friendly;
  c.distance = distance;
  c.seen = seen;
  c.caster = caster;
  return c;
}
}  // namespace

// #47 1d: Sculpt Spells (Wizard 6) - 1 + the spell's level, the party then friendly creatures seen, nearest first.
TEST(EvokerSculptSpells) {
  CHECK_EQ(HasSculptSpells(5), false);
  CHECK_EQ(HasSculptSpells(6), true);
  CHECK_EQ(SculptSpellsCount(3), 4);
  CHECK_EQ(SculptSpellsCount(1), 2);
  const std::vector<SculptCandidate> area = {
      Candidate(1, false, false, 1.0f),                // an enemy
      Candidate(2, false, true, 2.0f),                 // a friendly creature
      Candidate(3, true, false, 6.0f),                 // a henchman, far
      Candidate(4, true, false, 3.0f),                 // a henchman, near
      Candidate(5, true, false, 1.0f, false),          // a henchman the caster doesn't see
      Candidate(6, true, false, 0.0f, true, true),     // the caster
      Candidate(7, false, true, 1.5f),                 // a friendly creature, nearer
  };
  // Fireball from a level 3 slot: four - the two henchmen (near first), then the friendly ones (near first).
  std::vector<uint32_t> chosen = SculptedCreatures(area, 3, 6, true);
  CHECK_EQ(chosen.size(), 4u);
  CHECK_EQ(chosen[0], 4u);
  CHECK_EQ(chosen[1], 3u);
  CHECK_EQ(chosen[2], 7u);
  CHECK_EQ(chosen[3], 2u);
  // Burning Hands from a level 1 slot: two.
  chosen = SculptedCreatures(area, 1, 6, true);
  CHECK_EQ(chosen.size(), 2u);
  CHECK_EQ(chosen[1], 3u);
  // A level 2 slot: three - the nearer friendly one last.
  chosen = SculptedCreatures(area, 2, 6, true);
  CHECK_EQ(chosen.size(), 3u);
  CHECK_EQ(chosen[2], 7u);
  CHECK_EQ(SculptedCreatures(area, 3, 5, true).empty(), true);   // Wizard 5
  CHECK_EQ(SculptedCreatures(area, 3, 6, false).empty(), true);  // not an Evocation spell
}
