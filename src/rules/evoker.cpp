#include "rules/evoker.h"

#include <algorithm>

namespace rules {

bool HasPotentCantrip(int wizard_level) { return wizard_level >= kPotentCantripLevel; }

int PotentCantripDamage(int rolled, int wizard_level) {
  if (!HasPotentCantrip(wizard_level) || rolled <= 0) return 0;
  return rolled / 2;
}

bool HasSculptSpells(int wizard_level) { return wizard_level >= kSculptSpellsLevel; }

int SculptSpellsCount(int spell_level) { return 1 + (spell_level > 0 ? spell_level : 0); }

std::vector<uint32_t> SculptedCreatures(const std::vector<SculptCandidate>& candidates, int spell_level,
                                        int wizard_level, bool evocation) {
  std::vector<uint32_t> chosen;
  if (!HasSculptSpells(wizard_level) || !evocation) return chosen;
  std::vector<SculptCandidate> eligible;
  for (const SculptCandidate& c : candidates) {
    if (!c.caster && c.seen && (c.party || c.friendly)) eligible.push_back(c);
  }
  std::stable_sort(eligible.begin(), eligible.end(), [](const SculptCandidate& a, const SculptCandidate& b) {
    if (a.party != b.party) return a.party;
    return a.distance < b.distance;
  });
  const size_t count = static_cast<size_t>(SculptSpellsCount(spell_level));
  for (size_t i = 0; i < eligible.size() && i < count; ++i) chosen.push_back(eligible[i].id);
  return chosen;
}

}  // namespace rules
