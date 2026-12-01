#include "rules/wizard.h"

#include "rules/spells2024.h"

#include <algorithm>
#include <functional>

namespace rules {

namespace {
constexpr int kWizardRow = 10;  // classes.2da
}

int ArcaneRecoveryBudget(int wizard_level) { return wizard_level < 1 ? 0 : (wizard_level + 1) / 2; }

std::vector<int> ArcaneRecoveryRows(const SlotUses& total, const SlotUses& left, int wizard_level) {
  std::vector<int> rows;
  const int top = std::min(kArcaneRecoveryTopLevel, ArcaneRecoveryBudget(wizard_level));
  for (int level = top; level >= 1; --level) {
    const int spent = total[level] - left[level];
    for (int i = 0; i < spent; ++i) rows.push_back(level);
  }
  return rows;
}

int SlotLevelsPicked(const std::vector<int>& picked_levels) {
  int sum = 0;
  for (int level : picked_levels) sum += level;
  return sum;
}

bool ArcaneRecoveryFits(const std::vector<int>& picked_levels, int level, int wizard_level) {
  if (level < 1 || level > kArcaneRecoveryTopLevel) return false;
  return SlotLevelsPicked(picked_levels) + level <= ArcaneRecoveryBudget(wizard_level);
}

std::vector<int> ArcaneRecoveryAuto(const std::vector<int>& rows, int wizard_level) {
  // The spent slots per level (1-5), then every count of each within the budget: at most 5^5 tries.
  int spent[kArcaneRecoveryTopLevel + 1] = {};
  for (int level : rows) {
    if (level >= 1 && level <= kArcaneRecoveryTopLevel) ++spent[level];
  }
  const int budget = ArcaneRecoveryBudget(wizard_level);
  std::vector<int> best;
  int best_levels = 0;
  int take[kArcaneRecoveryTopLevel + 1] = {};
  // An odometer over take[1..5], each 0..spent[level].
  while (true) {
    int levels = 0, slots = 0;
    for (int level = 1; level <= kArcaneRecoveryTopLevel; ++level) levels += level * take[level], slots += take[level];
    if (levels <= budget && levels > 0) {
      std::vector<int> picked;
      for (int level = kArcaneRecoveryTopLevel; level >= 1; --level) picked.insert(picked.end(), take[level], level);
      // More levels; then fewer slots; then the higher slots (vectors compare highest first).
      const bool better = levels > best_levels ||
                          (levels == best_levels && (picked.size() < best.size() ||
                                                     (picked.size() == best.size() && picked > best)));
      if (better) best = picked, best_levels = levels;
    }
    int level = 1;
    while (level <= kArcaneRecoveryTopLevel && take[level] == spent[level]) take[level++] = 0;
    if (level > kArcaneRecoveryTopLevel) break;
    ++take[level];
  }
  return best;
}

ListChange ShortRestChange(int class_row, int class_level) {
  return class_row == kWizardRow && class_level >= kMemorizeSpellLevel ? ListChange::kOne : ListChange::kNone;
}

ShortRestTabs ShortRestTabsShown(bool recovery, bool memorize, bool book_room, bool cantrip_room,
                                 bool prepared_room) {
  ShortRestTabs tabs;
  tabs.recovery = recovery;
  tabs.prepared = memorize || prepared_room;
  tabs.cantrips = cantrip_room;
  tabs.book = book_room;
  if (!tabs.recovery && !tabs.prepared && !tabs.cantrips && !tabs.book) tabs.prepared = true;
  return tabs;
}

int RitualMasterRow(int row) {
  if (AlarmModeOf(row) != AlarmMode::kNone) return kAlarm;
  if (IsFamiliarCastRow(row)) return kFindFamiliar;
  return row;
}

std::vector<int> RitualAdeptSpells(const std::vector<BookSpell>& book, const std::vector<int>& prepared,
                                   int highest_slot_level) {
  std::vector<int> out;
  for (const BookSpell& spell : book) {
    if (spell.level < 1 || spell.level > highest_slot_level || !IsRitualSpell(spell.row)) continue;
    if (std::find(prepared.begin(), prepared.end(), spell.row) != prepared.end()) continue;
    if (std::find(out.begin(), out.end(), spell.row) != out.end()) continue;
    out.push_back(spell.row);
  }
  return out;
}

int CopyGold(int spell_level) { return spell_level > 0 ? spell_level * kCopyGoldPerLevel : 0; }
int CopyHours(int spell_level) { return spell_level > 0 ? spell_level * kCopyHoursPerLevel : 0; }

CopyCheck CopyFromScroll(int spell_level, int highest_slot_level, int gold, bool in_fight) {
  if (spell_level < 1) return CopyCheck::kCantrip;
  if (spell_level > highest_slot_level) return CopyCheck::kTooHigh;
  if (in_fight) return CopyCheck::kInFight;
  if (gold < CopyGold(spell_level)) return CopyCheck::kNoGold;
  return CopyCheck::kOk;
}

int WizardHighestSlotLevel(int wizard_level) {
  int highest = 0;
  for (int level = 1; level <= 9; ++level) {
    if (SpellGain2024(kWizardRow, wizard_level, level) > 0) highest = level;
  }
  return highest;
}

int EvocationSavantPicks(int wizard_level) {
  return wizard_level < kEvocationSavantLevel ? 0 : WizardHighestSlotLevel(wizard_level);
}

int EvocationSavantOwed(int wizard_level, int taken) {
  return std::max(0, EvocationSavantPicks(wizard_level) - taken);
}

int EvocationSavantTopLevel(int index, int wizard_level) {
  const int highest = WizardHighestSlotLevel(wizard_level);
  return index < kEvocationSavantFirstPicks ? std::min(kEvocationSavantFirstTopLevel, highest) : highest;
}

std::vector<int> EvocationSavantTopsLeft(int taken, int wizard_level, int taken_high) {
  const int picks = EvocationSavantPicks(wizard_level);
  const int highest = WizardHighestSlotLevel(wizard_level);
  int low = std::min(kEvocationSavantFirstPicks, picks);  // the two of level 2 or lower
  int open = picks - low;                                 // a level the Wizard has slots for
  const int high = std::max(0, std::min(taken_high, taken));
  const int taken_low = std::max(0, taken - high);
  open -= high;  // above level 2: only an open pick held it
  const int low_used = std::min(taken_low, low);
  low -= low_used;  // the others: the low picks first
  open -= taken_low - low_used;
  std::vector<int> tops(static_cast<size_t>(std::max(0, open)), highest);
  tops.insert(tops.end(), static_cast<size_t>(std::max(0, low)), std::min(kEvocationSavantFirstTopLevel, highest));
  return tops;
}

bool EvocationSavantFits(const std::vector<NewBookSpell>& spells, int taken, int wizard_level, int taken_high) {
  if (static_cast<int>(spells.size()) > EvocationSavantOwed(wizard_level, taken)) return false;
  std::vector<int> levels;
  for (const NewBookSpell& spell : spells) {
    if (!spell.evocation || spell.level < 1) return false;
    levels.push_back(spell.level);
  }
  // 0.100.2 (owner, 2026-12-01, ES-3b: "why would fireball only become available after magic missile and shatter?",
  // then "go with your picks"): any order - the highest spells take the picks that allow the highest level, so the
  // picks left are the lowest-capped ones (a Wizard 5 owed all three: Fireball first, then two of level 2 or lower).
  // Its review: the picks left follow the ones taken above level 2 (the record's second count), not their number
  // alone - Fireball taken first leaves two of level 2 or lower.
  const std::vector<int> tops = EvocationSavantTopsLeft(taken, wizard_level, taken_high);
  if (levels.size() > tops.size()) return false;
  std::sort(levels.begin(), levels.end(), std::greater<int>());
  for (size_t i = 0; i < levels.size(); ++i) {
    if (levels[i] > tops[i]) return false;
  }
  return true;
}

int EvocationSavantHigh(const std::vector<NewBookSpell>& spells, const std::vector<int>& rows) {
  int high = 0;
  for (const NewBookSpell& spell : spells) {
    if (spell.level > kEvocationSavantFirstTopLevel && std::find(rows.begin(), rows.end(), spell.row) != rows.end()) {
      ++high;
    }
  }
  return high;
}

int RegularBookRoom(int wizard_level, int taken, int book_size) {
  return std::max(0, SpellbookSpells2024(wizard_level) + taken - book_size);
}

SavantSplit SplitBookPicks(const std::vector<NewBookSpell>& picks, int regular_room, int taken, int wizard_level,
                           int taken_high) {
  // The Evocation ones, lowest level first: the longest run of them that fits is the Savant's.
  std::vector<NewBookSpell> evocation;
  for (const NewBookSpell& spell : picks) {
    if (spell.evocation) evocation.push_back(spell);
  }
  std::stable_sort(evocation.begin(), evocation.end(),
                   [](const NewBookSpell& a, const NewBookSpell& b) { return a.level < b.level; });
  std::vector<NewBookSpell> savant;
  for (const NewBookSpell& spell : evocation) {
    savant.push_back(spell);
    if (!EvocationSavantFits(savant, taken, wizard_level, taken_high)) {
      savant.pop_back();
      break;
    }
  }
  SavantSplit split;
  for (const NewBookSpell& spell : picks) {
    const bool is_savant = std::any_of(savant.begin(), savant.end(),
                                       [&](const NewBookSpell& s) { return s.row == spell.row; });
    (is_savant ? split.savant : split.regular).push_back(spell.row);
  }
  split.over = std::max(0, static_cast<int>(split.regular.size()) - regular_room);
  return split;
}

bool BookPickFits(const std::vector<NewBookSpell>& picks, const NewBookSpell& candidate, int regular_room, int taken,
                  int wizard_level, int taken_high) {
  std::vector<NewBookSpell> all = picks;
  all.push_back(candidate);
  return SplitBookPicks(all, regular_room, taken, wizard_level, taken_high).over == 0;
}

int ProfileSavantRoom(int savant, int wizard_level) {
  const int picks = EvocationSavantPicks(wizard_level);
  return savant < 0 ? picks : std::min(savant, picks);
}

int ProfileSavantTaken(int savant, int wizard_level, int book_size) {
  if (savant >= 0) return ProfileSavantRoom(savant, wizard_level);
  return std::min(EvocationSavantPicks(wizard_level), std::max(0, book_size - SpellbookSpells2024(wizard_level)));
}

SchoolSync WizardSchoolSync(bool faithful, int school, int record) {
  if (faithful) return school != 0 ? SchoolSync{0, school + 1} : SchoolSync{0, record};
  if (record > 0 && school == 0) return {record - 1, 0};  // NWN mode: the school back
  return {school, record > 0 ? 0 : record};               // a school of its own since: the record dropped
}

}  // namespace rules
