#pragma once

// Spell looks (docs/superpowers/specs/2026-11-10-spell-attack-bench-design.md): how a spell looks, sounds and is
// timed - the cast clip, the caster's effect, the missile, the hit, the leap and the sounds. The Spell & Attack Bench
// (nwn5e-tools/spell_bench) saves one .look file per spell; src/core/anim_look_player.cpp plays it in game. A look
// never touches a rule: the rule asks it when its hit lands and lands the damage then.
//
// The file is line-based, `key = value`, `#` comments:
//   name, rows (the spells.2da rows it dresses), rule_at (where the rule runs, seconds from the cast's start - the
//   bench's assumption, ConjTime), clip / clip_base / clip_seconds (RequestCastClip's swap), conj_clip /
//   conj_clip_base (the conjure's own swap: conjure1 for hand, conjure2 for head), release (the missile
//   leaves the hand), leap_after (how long after a hit Chromatic Orb's leap leaves the creature hit), then the parts:
//   cast_vfx / cast_vfx_at / cast_vfx_for, missile, hit (visualeffects rows; 0 = none), the flight's keys, beam /
//   beam_for / beam_from / beam_stagger (a beam instead of the missile, #186),
//   `sound = <cast|release|hit> <at> <resref>` (repeatable; `sound = none` for none), `table.<Column> = <value>`
//   (spells.2da presentation columns, served by the game session's row server).
// A `[<row>]` line starts that row's variant: it copies the parts so far, and every later line belongs to it (parts
// keys only). Its first `sound` line clears the copied sounds. The JS twin (spell_bench/public/look.js) reads and
// writes the same text; tests/data/fixtures/chromatic_orb.look is the canonical form both must write back.
// Retired keys, read (and checked) and dropped, so older drafts still open: leap_beam (a parts key) and leap_for - the
// leap's beam and its hold, before the leap became another orb (owner, 2026-11-28: "the leat should be another orb, not
// a beam").

#include <stdint.h>

#include <map>
#include <string>
#include <vector>

#include "data/anim_flight.h"

namespace data {

enum class LookAnchor { kCast, kRelease, kHit };  // a sound's time counts from the cast's start, the release, or each hit

struct LookSound {
  LookAnchor anchor = LookAnchor::kCast;
  float at = 0.0f;
  std::string resref;
  // Its effects (owner, 2026-11-10: "a way to add the effects we looked at earlier to each of the effects"; #154's
  // proof): pitch 0.5-2 (faster and higher), shift -12-12 semitones (higher or lower, same speed), muffle 0-1 (a
  // low-pass), echo 0-0.9 (feedback), reverb 0-1, volume 0-2. Written only when not the default.
  float pitch = 1.0f, shift = 0.0f, muffle = 0.0f, echo = 0.0f, reverb = 0.0f, volume = 1.0f;
  std::string voice;  // "" for every caster, "male" / "female": a chant moved from the spell row plays for its own voice
};

struct LookParts {  // what a [row] section may change
  int cast_vfx = 0;  // a visualeffects row on the caster (0 = none)
  float cast_vfx_at = 0.0f, cast_vfx_for = 0.0f;
  int missile = 0, hit = 0;  // visualeffects rows (0 = none; missile 0 = "on the target")
  std::vector<LookSound> sounds;
  std::map<std::string, std::string> table;  // spells.2da presentation columns
  // Its flight (piece 2a): the kind and its settings, the darts' fan and stagger (anim_flight.h), and where the missile
  // leaves from: hand, head or ground. Keys flight, flight_speed, flight_height, flight_rise, flight_fall,
  // flight_speedup, darts_fan, darts_stagger, launch - written after hit in that order, only when not the default.
  FlightSettings flight;
  std::string launch = "hand";
  // A beam instead of a missile (#186 part b; owner, 2026-11-24: "a hold time on the look", several beams staggered,
  // each its own hit or miss): a visualeffects row of type B from the caster's hand or chest to the target for beam_for
  // seconds (0.1-5; 0 reads as the default). Nothing flies: the hit lands as the beam appears. Several attacks of one
  // cast: a beam each, beam_stagger seconds apart (0-0.5). A look has a missile or a beam, never both. Keys beam,
  // beam_for, beam_from (hand | chest), beam_stagger - written after the flight's, only when not the default.
  int beam = 0;
  float beam_for = 1.0f, beam_stagger = 0.25f;
  std::string beam_from = "hand";
};

struct SpellLook {
  std::string name, clip, clip_base = "castout";
  // A conjure of one's own (owner, 2026-11-10: "can I create other conjure setups?"): a recipe swapped for the conjure
  // animation (conjure1: hand, conjure2: head) as `clip` is for the cast; written only when set.
  std::string conj_clip, conj_clip_base = "conjure1";
  std::vector<int> rows;
  float rule_at = 0.0f, clip_seconds = 0.0f, release = 0.0f, leap_after = 0.3f;
  LookParts parts;                    // the defaults
  std::map<int, LookParts> variants;  // a [row] section: the defaults with its own keys over them
};

// Reads a .look file. On a bad line: false, and *error (when given) = "line N: <why>"; *look is written only on success.
// Refused: unknown keys, a resref that isn't 1-16 of [a-z0-9_] (it becomes script text), a time outside 0-10 s, a table
// column that isn't presentation, a release before the rule runs, a section for a row the look doesn't list, and
// shared settings or a section with both a missile and a beam.
bool ReadSpellLook(const std::string& text, SpellLook* look, std::string* error);
// The canonical text (the fixture's form): numbers with at most 3 decimals, trailing zeros trimmed.
std::string WriteSpellLook(const SpellLook& look);
// The row's parts: its section, else the defaults.
const LookParts& LookPartsFor(const SpellLook& look, int row);
// Whether the row's look sends something of its own to the target: a missile (its flight, or the game's MIRV for one
// without a twin) or a beam - what makes a rule hand its missiles to the look. With neither, the hit lands on the target
// at the release.
bool LookFlies(const SpellLook& look, int row);
// The look played on its caster (#162 1A: an armed smite; the bench's Personal rows, Range P): nothing flies to oneself -
// the missile and the beam are 0 in the defaults and every [row] section, so the hit lands on the caster at the
// release. The rest as is.
SpellLook LookOnCaster(const SpellLook& look);
// When shot `shot` (0-based) of several leaves, in seconds after the first: a beam's beam_stagger apart, else the
// flight's darts stagger (data::FlightStart).
float LookShotStart(const LookParts& parts, int shot);

// "No animation" (the Animation card's None; owner, 2026-11-13, AS-11: "there should be an option for no animation"):
// clip = (none) - not a resref, so no recipe is ever taken for it (a recipe named none stays a recipe), and only the
// cast's clip can be it. On its caster (a Personal row: the smites) no gesture plays, and LookOnCaster drops the clips;
// cast at a target, the caster stands through the conjure and the cast - each swapped for the game's own idle.
constexpr const char* kNoClip = "(none)";
constexpr const char* kStillAnimation = "pause1";
bool LookStill(const SpellLook& look);
// The animation swaps a look's cast asks for, (base, clip) in order: its conjure's recipe (conj_clip_base, conj_clip),
// then its cast's (clip_base, clip); a still look: conjure1, conjure2 and clip_base, each to kStillAnimation (its
// conjure recipe ignored). None without clips.
std::vector<std::pair<std::string, std::string>> LookClipSwaps(const SpellLook& look);

// How long the game flies a MIRV-type missile (visualeffects Type_FD P, progfx Type 10 'log' - Magic Missile, the
// orbs) over `metres`: d / max(1, 3 ln d + 2), the curve the game's own nw_s0_magmiss uses. The max keeps it positive
// and continuous under a metre, where the divisor crosses zero. 0 for d <= 0.
float MirvFlightSeconds(float metres);

// When a look's missile leaves and its hit lands, in seconds from now, when the rule runs `since_cast` seconds after
// the cast began: the release waits for its mark (never negative - `late` when the rule ran after it), the hit one
// flight later (at once with no missile).
struct LookTiming {
  float release_in = 0.0f, hit_in = 0.0f;
  bool late = false;
};
LookTiming LookHitTiming(const SpellLook& look, const LookParts& parts, float since_cast, float metres);
// The same for a missile that flies its flight (piece 2a): the same release, the hit `flight_seconds` after it.
LookTiming LookFlightTiming(const SpellLook& look, float since_cast, float flight_seconds);
// Where a look's missile leaves: the caster's position plus dir * 0.3 + up * 1.3 for "hand", up * 1.8 for "head",
// dir * 0.3 + up * 0.1 for "ground" - dir the unit ground-plane direction to the target, (1, 0) when straight above.
FlightPoint LaunchPoint(FlightPoint caster, FlightPoint target, const std::string& launch);

// The script chunks that play a look (RunScriptChunk; ids as StringToObject("<hex>"), times %.2f). Every effect plays
// through DelayCommand, so a chunk returns at once.
std::string LookCastScript(const LookParts& parts);  // run as the caster, at the cast's start: its VFX, `cast` sounds
// The hit and miss scripts fire the game's MIRV for whatever missile they're given. The look player decides who carries
// it (the final review, 2026-11-11): when its flight ran, it hands them LookFlown(parts) - no MIRV on top, one orb; when
// the flight couldn't (no twin, a place it couldn't read), the parts as they are - never no missile.
LookParts LookFlown(const LookParts& parts);
std::string LookHitScript(const LookParts& parts, uint32_t target, const LookTiming& timing);  // run as the caster
// A miss (owner, 2026-11-10: "A"): the missile and the `release` sounds as for a hit, then it fizzles at the target - no
// hit effect, no `hit` sounds. Run as the caster.
std::string LookMissScript(const LookParts& parts, uint32_t target, const LookTiming& timing);
// Chromatic Orb's leap is another orb (owner, 2026-11-28: "the leat should be another orb, not a beam"): the look
// player plays the row's own missile and flight (or beam) from the creature hit to the next, as a dart - the hit and
// miss scripts above, run as the creature hit. LookLeapParts are the parts it plays: the release sounds dropped (the
// caster's hand's, not the creature's), leaving from about the creature's chest (launch hand, a beam from the chest).
LookParts LookLeapParts(const LookParts& parts);
// The `since_cast` that makes LookHitTiming / LookFlightTiming leave a leap leap_after seconds after the hit it follows -
// `after` seconds from now (never before now) - and never late.
float LookLeapSince(const SpellLook& look, float after);
std::string LookDistanceScript(uint32_t target);  // run as the caster: local string "n5look_d" = the metres to target
// Run as the caster: local string "n5look_p" = where it and `target` stand, "x y z x y z" (any object, as the distance:
// the look player's flight needs both). ReadPlaces parses it: false unless it holds six numbers.
std::string LookPlacesScript(uint32_t target);
// Run as anyone: local string "n5look_pfx" = visualeffects `row`'s ProgFX_Impact (a missile's projectile row - a bench
// copy's flight twin is found by it, data::FlightTwinForProgfx).
std::string LookProgfxScript(int row);
bool ReadPlaces(const std::string& text, FlightPoint* caster, FlightPoint* target);
// Run as anyone: local string "n5look_row" = visualeffects.2da's Type_FD for `row` - empty when the game doesn't serve
// the row (the orb rows before the game session's looks row server is in the install).
std::string LookRowCheckScript(int row);

}  // namespace data
