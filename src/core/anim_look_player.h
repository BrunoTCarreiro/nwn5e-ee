#pragma once

// The look player (docs/superpowers/specs/2026-11-10-spell-attack-bench-design.md): plays a spell look - the Spell &
// Attack Bench's .look file (data/anim_look.h) - in game, timed from the cast. Looks load at start from
// <dll>\data\looks\ (shipped), then <dll>\spellbench\looks\ (the bench's Save; it wins by name). A cast of a row with a
// look swaps the cast clip and plays the caster's parts (its own spell-cast listener); the rule's impact calls
// PlaySpellLook in one line and lands its damage when that says. Logs "look: ...".

#include <stdint.h>

#include <string>
#include <vector>

#include "data/anim_flight.h"  // FlightPoint

namespace data {
struct SpellLook;
}

// The game rule's one line, at the spell's impact: the look for spells.2da `row`, from `caster` to `target`. Returns the
// seconds until the hit lands (the damage waits that long; at least 0.01 when a look played); 0, and nothing played,
// when no look has that row. Safe inside a spell's impact handler (it runs script chunks); never blocks.
float PlaySpellLook(uint32_t caster, uint32_t target, int row);
// A leap from `from` to `to` after the hit `after` seconds from now: another orb (owner, 2026-11-28) - the row's missile
// and flight (or beam) from the creature hit, leaving the look's leap_after later, then its hit. Returns the seconds
// until it lands, from now; 0 and nothing played without a look for `row`.
float PlaySpellLookLeap(uint32_t from, uint32_t to, int row, float after);
// A miss (owner, 2026-11-10: "A"): the missile flies as for a hit and fizzles at `target` - no hit effect, no hit
// sounds. Returns the seconds until it arrives; 0 and nothing played without a look for `row` (the rule then shows its
// own). The rule's miss path calls it where a hit calls PlaySpellLook.
float PlaySpellLookMiss(uint32_t caster, uint32_t target, int row);
// A leap that misses: its orb from `from` to `to` fizzles there (a beam goes past), no hit. Returns the seconds until
// it would land, from now.
float PlaySpellLookLeapMiss(uint32_t from, uint32_t to, int row, float after);
// Darts (piece 2a; Magic Missile): one missile per entry of `targets` (a creature may repeat), dart i flying the look's
// flight fanned out with its neighbours and leaving FlightStart(i) after the first; each dart's hit and hit sounds land
// on its target. Returns each dart's arrival in seconds from now (its damage waits that long), in `targets`' order;
// empty, and nothing played, without a look for `row`.
std::vector<float> PlaySpellLookDarts(uint32_t caster, const std::vector<uint32_t>& targets, int row);
// Whether spells.2da `row` has a look that sends something of its own to the target (a missile: its flight, or the
// game's MIRV for one without a flight twin; or a beam). False with no look, or a look with neither (its hit lands on
// the target at the release): a rule that would replace the game's own missiles (Magic Missile's bolts) keeps them then.
bool SpellLookFlies(int row);
// Several attacks of one cast, each its own hit or miss (#186 part b; owner, 2026-11-24: "several beams staggered about
// 0.25 s apart, each with its own hit or miss"): shot i leaves data::LookShotStart(i) after the first - a beam, or the
// look's missile - and lands its hit on its target, or misses it (the beam past it; the missile fizzles) with no hit
// effect or sound. Returns each shot's arrival in seconds from now (a hit's damage waits that long), in order; empty,
// and nothing played, without a look for `row`. PlaySpellLookDarts is this with every shot a hit.
struct LookShot {
  uint32_t target = 0;
  bool hits = true;
};
std::vector<float> PlaySpellLookBeams(uint32_t caster, const std::vector<LookShot>& shots, int row);
// A flight to a point on the ground (x, y, z: world metres; a spell aimed at a location, e.g. Fireball): on arrival the
// hit effect at the location and the hit sounds there. Returns the seconds until it lands; 0 without a look for `row`.
float PlaySpellLookAt(uint32_t caster, float x, float y, float z, int row);

// The same with a look in hand - the bench's staged replay (nwn5e-tools/dev/spell_bench_link.cpp).
void StartLookCast(uint32_t caster, const data::SpellLook& look, int row);  // the clip and the caster's parts, now
float PlayLookHit(uint32_t caster, uint32_t target, const data::SpellLook& look, int row);
float PlayLookMiss(uint32_t caster, uint32_t target, const data::SpellLook& look, int row);
float PlayLookLeap(uint32_t from, uint32_t to, const data::SpellLook& look, int row, float after);
float PlayLookLeapMiss(uint32_t from, uint32_t to, const data::SpellLook& look, int row, float after);
std::vector<float> PlayLookDarts(uint32_t caster, const std::vector<uint32_t>& targets, const data::SpellLook& look,
                                 int row);
std::vector<float> PlayLookBeams(uint32_t caster, const std::vector<LookShot>& shots, const data::SpellLook& look, int row);
float PlayLookAt(uint32_t caster, data::FlightPoint at, const data::SpellLook& look, int row);

// The visualeffects rows `row`'s look plays that the game doesn't serve (Type_FD empty: the orb rows before the game
// session's looks row server is in the install), or - its beam's - serves as something other than a beam (Type_FD B),
// as "2100, 2101" - empty when all are there. Each row is asked once (a script chunk run as `self`) and logged when
// missing.
std::string LookRowsMissing(uint32_t self, const data::SpellLook& look, int row);

// #162 (owner, 2026-11-13: "go with G, B and D for #162"): an armed smite's look, called by the rules (ArmedLook in
// rules_spells2024.cpp) at each change of `creature`'s armed smite `spell_row` - `armed` true when it arms, false when it's
// delivered, disarmed, out of slot or replaced. Arming: a flash and its sound, and the weapon in the right hand glows
// (data/anim_look_armed: Divine Smite holy, Searing Smite fire, Ensnaring Strike acid) - the glow put on again every few
// seconds while armed (a save keeps it only briefly); false: the glow off the weapon kept. Any creature; any other row:
// nothing. Logs "look: ... armed / no longer armed".
// 1A (owner, 2026-11-13: "1. A"): when the row has a look (the Spell & Attack Bench's), the look plays on the caster
// instead of the flash - its cast (the clip swap, the caster's parts and sounds), the gesture (the row's conjure and cast
// faked at the caster, when it's idle: a player's arming cast is refused, so nothing else plays it) and its hit on the
// caster; only its hit when this caster's cast of the look already began (a cast that ran was broadcast and started it).
void PlaySpellLookArmed(void* creature, int spell_row, bool armed);

void InstallLookPlayer();  // from InstallAnimLayers
