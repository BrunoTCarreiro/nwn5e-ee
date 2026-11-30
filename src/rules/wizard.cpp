#include "rules/wizard.h"

#include "rules/spells2024.h"

#include <algorithm>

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

SchoolSync WizardSchoolSync(bool faithful, int school, int record) {
  if (faithful) return school != 0 ? SchoolSync{0, school + 1} : SchoolSync{0, record};
  if (record > 0 && school == 0) return {record - 1, 0};  // NWN mode: the school back
  return {school, record > 0 ? 0 : record};               // a school of its own since: the record dropped
}

}  // namespace rules
