#include "rules/guardian_picks.h"

#include <algorithm>

namespace rules {

std::vector<GuardianRow> GuardianPickRows(uint32_t caster, std::vector<GuardianCandidate> candidates, float reach) {
  candidates.erase(std::remove_if(candidates.begin(), candidates.end(),
                                  [caster, reach](const GuardianCandidate& c) {
                                    return c.id == 0 || c.id == caster || !c.seen || c.metres > reach;
                                  }),
                   candidates.end());
  std::sort(candidates.begin(), candidates.end(), [](const GuardianCandidate& a, const GuardianCandidate& b) {
    if (a.metres != b.metres) return a.metres < b.metres;
    return a.id < b.id;
  });
  std::vector<GuardianRow> rows;
  for (const GuardianCandidate& c : candidates) {
    if (static_cast<int>(rows.size()) >= kGuardianPickRows) break;
    bool listed = false;
    for (const GuardianRow& r : rows) listed = listed || r.id == c.id;
    if (!listed) rows.push_back(GuardianRow{c.id, c.enemy, c.enemy});
  }
  return rows;
}

bool ToggleGuardianRow(std::vector<GuardianRow>* rows, uint32_t id) {
  for (GuardianRow& row : *rows) {
    if (row.id != id) continue;
    row.affected = !row.affected;
    return true;
  }
  return false;
}

bool AddGuardianRow(std::vector<GuardianRow>* rows, uint32_t caster, uint32_t id, bool enemy) {
  if (id == 0 || id == caster || static_cast<int>(rows->size()) >= kGuardianPickRows) return false;
  for (const GuardianRow& row : *rows) {
    if (row.id == id) return false;
  }
  rows->push_back(GuardianRow{id, enemy, !enemy});
  return true;
}

GuardianPicks GuardianPicksOf(const std::vector<GuardianRow>& rows) {
  GuardianPicks picks;
  for (const GuardianRow& row : rows) (row.affected ? picks.affected : picks.unaffected).push_back(row.id);
  return picks;
}

GuardianPick GuardianPickOf(const GuardianPicks& picks, uint32_t id) {
  if (std::find(picks.affected.begin(), picks.affected.end(), id) != picks.affected.end()) return GuardianPick::kAffected;
  if (std::find(picks.unaffected.begin(), picks.unaffected.end(), id) != picks.unaffected.end()) {
    return GuardianPick::kUnaffected;
  }
  return GuardianPick::kNone;
}

bool SpiritGuardiansAffectsPicked(bool is_caster, bool enemy, GuardianPick pick) {
  if (is_caster) return false;
  if (pick == GuardianPick::kAffected) return true;
  if (pick == GuardianPick::kUnaffected) return false;
  return enemy;
}

}  // namespace rules
