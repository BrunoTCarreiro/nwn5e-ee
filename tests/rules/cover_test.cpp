#include "check.h"
#include "rules/cantrips.h"
#include "rules/cover.h"
#include "rules/spells2024.h"

using namespace rules;

// #166 part 1: 2024 Cover. Breaks caught: a degree's bonus wrong, the less protective degree kept, a creature
// behind the attacker or the target counted, one inside their own space counted, one to the side counted, a Large
// one's reach ignored, a Tiny one giving cover.
TEST(CoverDegrees) {
  CHECK_EQ(CoverArmorClassBonus(Cover::kNone), 0);
  CHECK_EQ(CoverArmorClassBonus(Cover::kHalf), 2);
  CHECK_EQ(CoverArmorClassBonus(Cover::kThreeQuarters), 5);
  CHECK_EQ(CoverArmorClassBonus(Cover::kTotal), 0);
  CHECK_EQ(MoreCover(Cover::kHalf, Cover::kThreeQuarters) == Cover::kThreeQuarters, true);
  CHECK_EQ(MoreCover(Cover::kThreeQuarters, Cover::kHalf) == Cover::kThreeQuarters, true);
  CHECK_EQ(MoreCover(Cover::kHalf, Cover::kNone) == Cover::kHalf, true);
}

TEST(CoverCreatureInTheWay) {
  // An attack from (0, 0) at a target at (10, 0); Medium bodies (0.4 m).
  CHECK_EQ(CreatureInTheWay(0, 0, 10, 0, 5, 0, 0.4f, 0.4f, 0.4f), true);       // on the line, halfway
  CHECK_EQ(CreatureInTheWay(0, 0, 10, 0, 5, 0.35f, 0.4f, 0.4f, 0.4f), true);   // its body reaches the line
  CHECK_EQ(CreatureInTheWay(0, 0, 10, 0, 5, -0.35f, 0.4f, 0.4f, 0.4f), true);  // either side
  CHECK_EQ(CreatureInTheWay(0, 0, 10, 0, 5, 0.5f, 0.4f, 0.4f, 0.4f), false);   // off to the side
  CHECK_EQ(CreatureInTheWay(0, 0, 10, 0, -2, 0, 0.4f, 0.4f, 0.4f), false);     // behind the attacker
  CHECK_EQ(CreatureInTheWay(0, 0, 10, 0, 12, 0, 0.4f, 0.4f, 0.4f), false);     // behind the target
  CHECK_EQ(CreatureInTheWay(0, 0, 10, 0, 9.8f, 0, 0.4f, 0.4f, 0.4f), false);   // inside the target's own space
  CHECK_EQ(CreatureInTheWay(0, 0, 10, 0, 0.3f, 0, 0.4f, 0.4f, 0.4f), false);   // inside the attacker's own space
  CHECK_EQ(CreatureInTheWay(0, 0, 0, 0, 0, 0, 0.4f, 0.4f, 0.4f), false);       // no line
  CHECK_EQ(CreatureInTheWay(0, 0, 10, 0, 5, 0.7f, CreatureBodyRadius(4), 0.4f, 0.4f), true);  // a Large body reaches
  CHECK_EQ(CreatureInTheWay(0, 0, 0, 10, 0.3f, 5, 0.4f, 0.4f, 0.4f), true);    // any direction
  CHECK_EQ(CreatureInTheWay(3, 4, -3, -4, 0, 0, 0.4f, 0.4f, 0.4f), true);      // a diagonal, through the middle
}

TEST(CoverSizes) {
  CHECK_EQ(SizeGivesCover(1), false);  // Tiny
  CHECK_EQ(SizeGivesCover(2), true);   // Small
  CHECK_EQ(SizeGivesCover(5), true);   // Huge
  CHECK_EQ(CreatureBodyRadius(3) == 0.4f, true);
  CHECK_EQ(CreatureBodyRadius(1) < CreatureBodyRadius(3), true);
  CHECK_EQ(CreatureBodyRadius(3) < CreatureBodyRadius(4), true);
  CHECK_EQ(CreatureBodyRadius(4) < CreatureBodyRadius(5), true);
}

// #201: a spell attack against Total Cover is refused. Breaks caught: Total Cover not refusing, a lesser degree
// refusing, a refused attack keeping a bonus, a degree's bonus wrong; Spiritual Weapon's strikes measured from the
// caster; an order's spell attack missed (a cantrip, a spell, a choice's option, Hurl, the drain's attack again) or
// its melee / ranged kind wrong; a spell that is no spell attack (a save, darts, Fireball, Spiritual Weapon, Flame
// Blade, Scorching Ray's rays, Produce Flame's Flame) taken for one.
TEST(CoverSpellAttack) {
  CHECK_EQ(CoverOnSpellAttack(Cover::kTotal).refused, true);
  CHECK_EQ(CoverOnSpellAttack(Cover::kTotal).bonus, 0);
  CHECK_EQ(CoverOnSpellAttack(Cover::kThreeQuarters).refused, false);
  CHECK_EQ(CoverOnSpellAttack(Cover::kThreeQuarters).bonus, 5);
  CHECK_EQ(CoverOnSpellAttack(Cover::kHalf).refused, false);
  CHECK_EQ(CoverOnSpellAttack(Cover::kHalf).bonus, 2);
  CHECK_EQ(CoverOnSpellAttack(Cover::kNone).refused, false);
  CHECK_EQ(CoverOnSpellAttack(Cover::kNone).bonus, 0);
  CHECK_EQ(SpellAttackFromCaster(kGuidingBolt), true);
  CHECK_EQ(SpellAttackFromCaster(kVampiricTouch), true);
  CHECK_EQ(SpellAttackFromCaster(kSpiritualWeapon), false);
  CHECK_EQ(SpellAttackFromCaster(kSpiritualWeaponBonus), false);
  CHECK_EQ(SpellAttackFromCaster(kSpiritualWeaponStrike), false);
}

TEST(CoverSpellAttackOrder) {
  bool melee = true;
  CHECK_EQ(IsSpellAttackOrder(1050, &melee), true);  // Fire Bolt
  CHECK_EQ(melee, false);
  CHECK_EQ(IsSpellAttackOrder(1052, &melee), true);  // Shocking Grasp
  CHECK_EQ(melee, true);
  CHECK_EQ(IsSpellAttackOrder(kGuidingBolt, &melee), true);
  CHECK_EQ(melee, false);
  CHECK_EQ(IsSpellAttackOrder(kIceKnife, &melee), true);
  CHECK_EQ(IsSpellAttackOrder(kAcidArrow, &melee), true);
  CHECK_EQ(IsSpellAttackOrder(kVampiricTouch, &melee), true);
  CHECK_EQ(melee, true);
  melee = false;
  CHECK_EQ(IsSpellAttackOrder(kVampiricTouchAgain, &melee), true);
  CHECK_EQ(melee, true);
  CHECK_EQ(IsSpellAttackOrder(kChromaticOrbFire, &melee), true);  // a choice's option: its master's
  CHECK_EQ(melee, false);
  CHECK_EQ(IsSpellAttackOrder(kChromaticOrb, &melee), true);
  melee = true;
  CHECK_EQ(IsSpellAttackOrder(ChoiceCantripOf(kSorcerousBurst)->options[0].spell, &melee), true);
  CHECK_EQ(melee, false);
  melee = true;
  CHECK_EQ(IsSpellAttackOrder(kProduceFlameHurl, &melee), true);
  CHECK_EQ(melee, false);
  CHECK_EQ(IsSpellAttackOrder(kProduceFlameFlame, &melee), false);
  CHECK_EQ(IsSpellAttackOrder(1054, &melee), false);  // Sacred Flame: a save
  CHECK_EQ(IsSpellAttackOrder(kMagicMissile, &melee), false);
  CHECK_EQ(IsSpellAttackOrder(kHealingWord, &melee), false);
  CHECK_EQ(IsSpellAttackOrder(58, &melee), false);  // Fireball
  CHECK_EQ(IsSpellAttackOrder(-1, &melee), false);
  CHECK_EQ(IsSpellAttackOrder(kSpiritualWeapon, &melee), false);
  CHECK_EQ(IsSpellAttackOrder(kSpiritualWeaponStrike, &melee), false);
  CHECK_EQ(IsSpellAttackOrder(kFlameBlade, &melee), false);
  CHECK_EQ(IsSpellAttackOrder(kScorchingRay, &melee), false);
}
