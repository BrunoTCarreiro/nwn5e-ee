#pragma once

#include <stdint.h>

// Burning objects (#39 level 3 build 1a, Q3; rules/burning.h decides). A spell's fire - Fire Bolt's hit, Burning
// Hands' Cone, Fireball's Sphere (each SRD 5.2.1 text: flammable objects "start burning") - on a placeable that isn't
// worn or carried:
// - a light that can be lit is lit (light_sources.cpp FirePlayAt) and keeps its own flame;
// - any other wooden or cloth one (#172's material: placeables.2da SoundAppType -> placeableobjsnds.2da ArmorType)
//   starts burning: SRD 5.2.1's Burning hazard, 1d4 Fire once a round (6 s of game time) from when it caught, until
//   it's destroyed (its 0 HP: #172's debris, and cover and the spells' masks drop it - CoverPlaceableBroken) or put
//   out (doused: Create Water's rain). A plot one takes no damage; its fire goes out after a minute.
// - The look while it burns: the game's own flame placeable (plc_flamesmall, plc_flamemedium for a large object) where
//   it stands, with an orange light (VFX_DUR_LIGHT_ORANGE_10: a light nwn5e's hiding rule counts) - loaded as a normal
//   placeable (CreatingFireLight: not static, not useable, plot), gone with the fire.
// - Its NWN hardness (5 on stock dressing) is set to 0 while each 1d4 lands, so the hazard's damage is the SRD's.
// Logged: each fire caught, each round's damage, how it ended.

// The tick and the game start's sweep (InstallSpells2024 calls it).
void InstallBurningObjects();
// `caster`'s spell (`what`, for the log) sets the placeable `object` alight. Returns 0 nothing, 1 a light lit, 2
// burning (rules::SpellFire's order).
int SpellFireAt(uint32_t caster, uint32_t object, const char* what);
// Create Water's rain on `self`'s spell target location: the burning objects in its square (`half` metres each way)
// put out. Returns how many.
int DouseBurningObjects(uint32_t self, float half);
