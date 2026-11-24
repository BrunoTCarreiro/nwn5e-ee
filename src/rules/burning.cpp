#include "rules/burning.h"

namespace rules {

bool MaterialBurns(int debris_material) { return debris_material == 0 || debris_material == 3; }

SpellFire SpellFireOn(int light_play, bool flammable) {
  if (light_play == 1) return SpellFire::kLit;
  if (light_play == 0) return SpellFire::kNothing;  // a light lit already: its own flame
  return flammable ? SpellFire::kBurning : SpellFire::kNothing;
}

bool FireGoesOut(bool plot, int rounds_burned, bool doused) {
  if (doused) return true;
  return plot && rounds_burned >= kPlotFireRounds;
}

}  // namespace rules
