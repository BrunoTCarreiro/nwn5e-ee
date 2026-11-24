#pragma once

// Counterspell (#39 level 3 build 1b; SRD 5.2.1: "Reaction, which you take when you see a creature within 60 feet of
// yourself casting a spell with Verbal, Somatic, or Material components ... The creature makes a Constitution saving
// throw. On a failed save, the spell dissipates with no effect, and the action, Bonus Action, or Reaction used to cast
// it is wasted. If that spell was cast with a spell slot, the slot isn't expended."). The owner, 2026-11-24 ("it's
// good"): taken automatically under four settings beside the other reaction switches - (1) counter from level: off,
// or 1+ to 9+, 3+ by default; (2) always or never, by spell name, over the level (the "Spells seen" radial page, or
// !counter); (3) only spells aimed at me or my party, off by default; (4) NPCs with Counterspell use the defaults. The
// spell's name and level are known as its cast begins. This file only decides; core/rules_spells2024.cpp counters.

#include <stddef.h>

#include <string>
#include <vector>

namespace rules {

constexpr int kCounterspellFeet = 60;
constexpr int kCounterspellLevel = 3;      // its slot: level 3 or higher
constexpr int kCounterDefaultLevel = 3;    // (1)'s default: 3+
constexpr int kCounterLevelRecordOff = 10;  // the record's "off"

// (1), as a character's record keeps it: 0 the default (3+), 1-9 that level, 10 off; from_level 0 is off.
int CounterLevelFromRecord(int record);
int CounterLevelRecord(int from_level);
// The Combat configuration's button: 3+, 4+ ... 9+, off, 1+, 2+, 3+.
int NextCounterLevel(int from_level);

// (2), by a spell's record: 0 by level, 1 always, 2 never.
enum class CounterPick { kByLevel = 0, kAlways = 1, kNever = 2 };
CounterPick CounterPickFromRecord(int record);

struct CounterSettings {
  int from_level = kCounterDefaultLevel;  // 0: off (only an Always spell is countered)
  bool aimed_only = false;               // (3)
};

// Whether a creature with these settings counters a cast of `cast_level` (0 a cantrip; the slot it's cast with):
// Never no; (3) on and not aimed at it or its party, no; Always yes; else from its level on (off: no).
bool CounterspellWanted(const CounterSettings& settings, CounterPick pick, int cast_level, bool aimed_at_us);

// Within 60 feet of the caster (`slack`: the caster's half-width).
bool CounterspellReaches(float metres, float slack);

// A spell it can stop: one with a Verbal, Somatic or Material component - spells.2da's VS ("v", "s", "vs") or a
// material (nwn5e's #38 list); one with none (a creature's power) can't be.
bool CounterableComponents(const std::string& vs, bool material);

// The "Spells seen" list: the last spells enemies cast near you, the newest first, each once, at most `keep`.
constexpr size_t kSpellsSeenKept = 7;
void NoteSpellSeen(std::vector<int>* seen, int spell, size_t keep);

// Why a creature with Counterspell doesn't counter a cast (the owner's CS tests, 2026-11-24: nothing logged when it
// had no slot): the first of these, in this order - the settings before the slot and the Reaction, so the reason
// given is the real one (a Haste on itself with "aimed at us" on is "not aimed", whatever else is missing).
enum class CounterSkip { kNone, kNotEnemy, kOutOfRange, kCantSee, kIncapacitated, kSettings, kNoSlot, kNoReaction };
struct CounterFacts {
  bool enemy = true;           // it counts the caster an enemy
  bool in_range = true;        // within 60 feet
  bool sees = true;            // it sees the caster
  bool incapacitated = false;
  bool wanted = true;          // its settings want this cast countered
  bool has_source = true;      // a level 3+ slot with it, or a use of its own
  bool reaction_ready = true;  // its Reaction left this round
};
CounterSkip FirstCounterSkip(const CounterFacts& facts);
const char* CounterSkipText(CounterSkip skip);  // the log's words ("not its enemy" ...)

// A player told once, in chat, when it would have countered an enemy's cast but had no slot or use left (`skip`
// kNoSlot), and again only once it has one again (`has_source`). `told` its flag, kept by the caller; true: tell it now.
bool TellNoSlotNow(CounterSkip skip, bool has_source, bool* told);

}  // namespace rules
