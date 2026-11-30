#include "rules/cover.h"

#include <cmath>

#include "rules/cantrips.h"
#include "rules/spells2024.h"

namespace rules {

int CoverArmorClassBonus(Cover cover) {
  switch (cover) {
    case Cover::kHalf:
      return 2;
    case Cover::kThreeQuarters:
      return 5;
    default:
      return 0;
  }
}

Cover MoreCover(Cover a, Cover b) { return static_cast<int>(a) >= static_cast<int>(b) ? a : b; }

SpellAttackCover CoverOnSpellAttack(Cover cover) {
  SpellAttackCover result;
  result.refused = cover == Cover::kTotal;
  result.bonus = result.refused ? 0 : CoverArmorClassBonus(cover);
  return result;
}

bool SpellAttackFromCaster(int spell) {
  return spell != kSpiritualWeapon && spell != kSpiritualWeaponBonus && spell != kSpiritualWeaponStrike;
}

bool IsSpellAttackOrder(int spell, bool* melee) {
  *melee = false;
  if (spell == kProduceFlameHurl) return true;
  if (spell == kVampiricTouchAgain) {
    *melee = true;
    return true;
  }
  int base = spell;
  if (const ChoiceCantrip* menu = ChoiceCantripOf(spell)) {
    if (menu->master == kSorcerousBurst) return true;
    base = menu->master;
  }
  if (!SpellAttackFromCaster(base) || base == kFlameBlade || base == kScorchingRay) return false;
  if (const Cantrip* cantrip = CantripOf(base)) {
    *melee = cantrip->roll == CantripRoll::kMeleeSpellAttack;
    return *melee || cantrip->roll == CantripRoll::kRangedSpellAttack;
  }
  const Spell2024* own = Spell2024Of(base);
  if (!own || own->effect != SpellEffect2024::kSpellAttack) return false;
  *melee = own->melee;
  return true;
}

float CreatureBodyRadius(int nwn_size) {
  if (nwn_size <= 1) return 0.2f;
  if (nwn_size <= 3) return 0.4f;
  if (nwn_size == 4) return 0.8f;
  return 1.2f;
}

bool SizeGivesCover(int nwn_size) { return nwn_size >= 2; }

bool CreatureInTheWay(float ax, float ay, float tx, float ty, float bx, float by, float radius, float attacker_radius,
                      float target_radius) {
  const float dx = tx - ax;
  const float dy = ty - ay;
  const float length = std::sqrt(dx * dx + dy * dy);
  if (length < 0.01f) return false;
  const float along = ((bx - ax) * dx + (by - ay) * dy) / length;  // metres from the attacker, along the line
  if (along <= attacker_radius || along >= length - target_radius) return false;
  const float across = std::fabs((bx - ax) * dy - (by - ay) * dx) / length;  // metres off the line
  return across <= radius;
}

}  // namespace rules
