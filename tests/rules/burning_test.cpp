#include "check.h"
#include "rules/breaking.h"
#include "rules/burning.h"
#include "rules/cantrips.h"
#include "rules/grapple.h"
#include "rules/spells2024.h"

using namespace rules;

// #39 level 3 build 1a, Q3 (owner, 2026-11-24): a spell's fire on objects - what burns, what's lit, when a fire goes out.
TEST(BurningObjects) {
  // Wood and cloth burn (#172's materials: placeableobjsnds.2da's wood and leather rows); stone, metal, glass, none don't.
  CHECK_EQ(MaterialBurns(DebrisMaterialFor("wood", false)), true);
  CHECK_EQ(MaterialBurns(DebrisMaterialFor("leather", false)), true);
  CHECK_EQ(MaterialBurns(DebrisMaterialFor("stone", false)), false);
  CHECK_EQ(MaterialBurns(DebrisMaterialFor("plate", false)), false);
  CHECK_EQ(MaterialBurns(DebrisMaterialFor("wood", true)), false);  // a glass one, whatever its sound row says
  CHECK_EQ(MaterialBurns(DebrisMaterialFor("****", false)), false);
  CHECK_EQ(MaterialBurns(-1), false);
  // A light lit now keeps its own flame; one lit already, nothing; any other flammable object burns.
  CHECK_EQ(SpellFireOn(1, true) == SpellFire::kLit, true);
  CHECK_EQ(SpellFireOn(1, false) == SpellFire::kLit, true);  // a stone brazier lit
  CHECK_EQ(SpellFireOn(0, true) == SpellFire::kNothing, true);
  CHECK_EQ(SpellFireOn(-1, true) == SpellFire::kBurning, true);
  CHECK_EQ(SpellFireOn(-1, false) == SpellFire::kNothing, true);
  // The hazard: 1d4 a round of 6 s; a plot one's fire out after 10 rounds, a breakable one's only when doused.
  CHECK_EQ(kBurningDie, 4);
  CHECK_EQ(kBurningRoundMs, 6000);
  CHECK_EQ(FireGoesOut(true, 9, false), false);
  CHECK_EQ(FireGoesOut(true, 10, false), true);
  CHECK_EQ(FireGoesOut(false, 50, false), false);
  CHECK_EQ(FireGoesOut(false, 1, true), true);
  CHECK_EQ(FireGoesOut(true, 0, true), true);
}

// #39 level 3 build 1a: Fireball and Lightning Bolt (SRD 5.2.1), the Line's shape and its stop (Q2 A).
TEST(Level3Build1a) {
  const Spell2024* fireball = Spell2024Of(kFireball);
  CHECK_EQ(fireball != nullptr, true);
  CHECK_EQ(fireball->level, 3);
  CHECK_EQ(fireball->dice, 8);
  CHECK_EQ(fireball->die, 6);
  CHECK_EQ(fireball->upcast_dice, 1);
  CHECK_EQ(fireball->damage_type, kDamageTypeFire);
  CHECK_EQ(fireball->save == Ability::kDexterity && fireball->half_on_save, true);
  CHECK_EQ(fireball->shape == SpellShape2024::kSphere, true);
  CHECK_EQ(fireball->feet, 20);
  CHECK_EQ(SpellDiceAt(*fireball, 3), 8);
  CHECK_EQ(SpellDiceAt(*fireball, 5), 10);
  const Spell2024* bolt = Spell2024Of(kLightningBolt);
  CHECK_EQ(bolt != nullptr, true);
  CHECK_EQ(bolt->level, 3);
  CHECK_EQ(bolt->dice, 8);
  CHECK_EQ(bolt->die, 6);
  CHECK_EQ(bolt->damage_type, kDamageTypeLightning);
  CHECK_EQ(bolt->save == Ability::kDexterity && bolt->half_on_save, true);
  CHECK_EQ(bolt->shape == SpellShape2024::kLine, true);
  CHECK_EQ(bolt->feet, 100);
  CHECK_EQ(SpellDiceAt(*bolt, 4), 9);
  // The Line: 5 feet wide (1.52 m), ahead of the caster only, as long as it reaches.
  const float width = FeetToMetres(kLightningBoltWidthFeet);
  CHECK_EQ(InLine(10.0f, 0.7f, 30.0f, width, 0.0f), true);
  CHECK_EQ(InLine(10.0f, 0.8f, 30.0f, width, 0.0f), false);
  CHECK_EQ(InLine(10.0f, 0.8f, 30.0f, width, 0.3f), true);  // its own half-width
  CHECK_EQ(InLine(-1.0f, 0.0f, 30.0f, width, 0.3f), false);  // behind the caster
  CHECK_EQ(InLine(31.0f, 0.0f, 30.0f, width, 0.3f), false);
  CHECK_EQ(InLine(30.2f, 0.0f, 30.0f, width, 0.3f), true);
  // Its length: stopped at the first Total Cover, else whole.
  CHECK_EQ(LineLength(30.48f, 0.0f), 30.48f);
  CHECK_EQ(LineLength(30.48f, -1.0f), 30.48f);
  CHECK_EQ(LineLength(30.48f, 12.5f), 12.5f);
  CHECK_EQ(LineLength(30.48f, 40.0f), 30.48f);
}
