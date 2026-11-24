#include "rules/counterspell.h"

#include <ctype.h>

#include <algorithm>

#include "rules/grapple.h"

namespace rules {

int CounterLevelFromRecord(int record) {
  if (record == kCounterLevelRecordOff) return 0;
  if (record >= 1 && record <= 9) return record;
  return kCounterDefaultLevel;
}

int CounterLevelRecord(int from_level) {
  if (from_level <= 0) return kCounterLevelRecordOff;
  if (from_level == kCounterDefaultLevel || from_level > 9) return 0;
  return from_level;
}

int NextCounterLevel(int from_level) {
  if (from_level <= 0) return 1;
  if (from_level >= 9) return 0;
  return from_level + 1;
}

CounterPick CounterPickFromRecord(int record) {
  if (record == 1) return CounterPick::kAlways;
  if (record == 2) return CounterPick::kNever;
  return CounterPick::kByLevel;
}

bool CounterspellWanted(const CounterSettings& settings, CounterPick pick, int cast_level, bool aimed_at_us) {
  if (pick == CounterPick::kNever) return false;
  if (settings.aimed_only && !aimed_at_us) return false;
  if (pick == CounterPick::kAlways) return true;
  return settings.from_level > 0 && cast_level >= settings.from_level;
}

bool CounterspellReaches(float metres, float slack) { return metres <= FeetToMetres(kCounterspellFeet) + slack; }

bool CounterableComponents(const std::string& vs, bool material) {
  for (char c : vs) {
    const char l = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    if (l == 'v' || l == 's') return true;
  }
  return material;
}

CounterSkip FirstCounterSkip(const CounterFacts& facts) {
  if (!facts.enemy) return CounterSkip::kNotEnemy;
  if (!facts.in_range) return CounterSkip::kOutOfRange;
  if (!facts.sees) return CounterSkip::kCantSee;
  if (facts.incapacitated) return CounterSkip::kIncapacitated;
  if (!facts.wanted) return CounterSkip::kSettings;
  if (!facts.has_source) return CounterSkip::kNoSlot;
  if (!facts.reaction_ready) return CounterSkip::kNoReaction;
  return CounterSkip::kNone;
}

const char* CounterSkipText(CounterSkip skip) {
  switch (skip) {
    case CounterSkip::kNone: return "nothing in the way";
    case CounterSkip::kNotEnemy: return "not its enemy";
    case CounterSkip::kOutOfRange: return "past its 60 feet";
    case CounterSkip::kCantSee: return "it can't see the caster";
    case CounterSkip::kIncapacitated: return "it's Incapacitated";
    case CounterSkip::kSettings: return "its settings";
    case CounterSkip::kNoSlot: return "no level 3+ spell slot or use of it left";
    case CounterSkip::kNoReaction: return "no Reaction left this round";
  }
  return "";
}

bool TellNoSlotNow(CounterSkip skip, bool has_source, bool* told) {
  if (!told) return false;
  if (has_source) {
    *told = false;  // a slot or use again: the next time it runs out, told again
    return false;
  }
  if (skip != CounterSkip::kNoSlot || *told) return false;
  *told = true;
  return true;
}

void NoteSpellSeen(std::vector<int>* seen, int spell, size_t keep) {
  if (!seen || spell < 0) return;
  seen->erase(std::remove(seen->begin(), seen->end(), spell), seen->end());
  seen->insert(seen->begin(), spell);
  if (seen->size() > keep) seen->resize(keep);
}

}  // namespace rules
