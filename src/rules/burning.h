#pragma once

// Burning objects (#39 level 3 build 1a, Q3; owner, 2026-11-24: "All flamable objects start burning, if they can be lit
// they are also lit. Being on fire should also make an object a source of light if it doesn't yet."). A spell whose
// SRD 5.2.1 text sets flammable objects burning (Fire Bolt's hit, Burning Hands' Cone, Fireball's Sphere) on an object
// that isn't worn or carried. SRD 5.2.1's Burning hazard: "A burning creature or object takes 1d4 Fire damage at the
// start of each of its turns ... The fire also goes out if it is doused, submerged, or suffocated." This file only
// decides; core/burning_objects.cpp burns.

namespace rules {

// Flammable by its material - rules::DebrisMaterialFor's codes (#172's destruction debris: placeables.2da SoundAppType
// -> placeableobjsnds.2da ArmorType): wood (0) and cloth (3, the leather rows - cloth, paper, a corpse) burn; stone (1),
// metal (2), glass (4) and none (-1) don't.
bool MaterialBurns(int debris_material);

// What a spell's fire does to an object, from what it did to it as a light (core/light_sources.cpp FirePlayAt: 1 lit
// now, 0 lit already, -1 not a light) and whether it's flammable: a light keeps its own flame - lit if it wasn't (a
// torch, a brazier, a candle doesn't burn down as it burns); any other flammable object starts burning; the rest,
// nothing.
enum class SpellFire { kNothing, kLit, kBurning };
SpellFire SpellFireOn(int light_play, bool flammable);

// The hazard on an object: 1d4 Fire once a round - 6 s of game time from when it caught (an object has no turns).
constexpr int kBurningDie = 4;
constexpr int kBurningRoundMs = 6000;
// A plot object takes no damage, so it can't burn down: its fire goes out after a minute, 10 rounds (asked: the
// owner's call).
constexpr int kPlotFireRounds = 10;
// Whether a fire goes out after `rounds_burned` of its rounds: doused, or a plot object's minute up. A breakable one
// burns until it's destroyed.
bool FireGoesOut(bool plot, int rounds_burned, bool doused);

}  // namespace rules
