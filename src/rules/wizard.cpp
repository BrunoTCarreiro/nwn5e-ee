#include "rules/wizard.h"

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
  std::vector<int> picked;
  std::vector<int> sorted = rows;
  std::sort(sorted.begin(), sorted.end(), [](int a, int b) { return a > b; });
  for (int level : sorted) {
    if (ArcaneRecoveryFits(picked, level, wizard_level)) picked.push_back(level);
  }
  return picked;
}

ListChange ShortRestChange(int class_row, int class_level) {
  return class_row == kWizardRow && class_level >= kMemorizeSpellLevel ? ListChange::kOne : ListChange::kNone;
}

}  // namespace rules
