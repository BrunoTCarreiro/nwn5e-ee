// #196: a creature's spell cast with its action this round (round_casts.h).

#include "round_casts.h"

#include <stdlib.h>

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "config.h"
#include "creature.h"
#include "data_serving.h"
#include "ee_layout.h"
#include "engine.h"
#include "game_clock.h"
#include "item_use.h"
#include "log.h"
#include "mastery.h"
#include "rules/action_economy.h"
#include "rules/grenades.h"
#include "rules/hide_start.h"
#include "spell_impact.h"

namespace {

constexpr int kUserTypeSpell = 1;  // spells.2da UserType: 1 spells, 2 creature powers, 3 feats, 4 item powers

struct LastCast {
  uint32_t round = 0;  // the rounds it had ended then (CombatRoundsEnded)
  uint64_t at = 0;
};
std::unordered_map<uint32_t, LastCast> g_last_cast;
int g_lines = 0;
bool LogSlot() { return g_lines < 200 && ++g_lines; }

bool IsSpellRow(uint32_t spell) {
  static const std::vector<std::string> types = GameTableColumn("spells", "UserType");
  return spell < types.size() && atoi(types[spell].c_str()) == kUserTypeSpell;
}

// The rows a Bonus Action's feat casts (feat.2da SPELLID of each feat rules::TakesBonusAction names) - a Bonus Action
// only under the 2024 action economy (`actions` faithful); with NWN's every spell is the action.
bool BonusActionFeatRow(uint32_t spell) {
  if (g_config.actions != rules::RuleVariant::kFaithful) return false;
  static const std::unordered_set<uint32_t> rows = [] {
    std::unordered_set<uint32_t> found;
    const std::vector<std::string> spell_ids = GameTableColumn("feat", "SPELLID");
    for (size_t feat = 0; feat < spell_ids.size(); ++feat) {
      const std::string& id = spell_ids[feat];
      if (id.empty() || id == "****" || !rules::TakesBonusAction(static_cast<int>(feat))) continue;
      found.insert(static_cast<uint32_t>(atoi(id.c_str())));
    }
    return found;
  }();
  return rows.count(spell) != 0;
}

bool PotionItem(uint32_t item) {
  void* object = item != ee::kObjectInvalid ? ItemById(item) : nullptr;
  return object && rules::IsPotionBaseItem(engine::BaseItemRow(object));
}

}  // namespace

void SpellGoesOff(void* object, uint32_t spell, uint32_t item) {
  if (!object || g_config.perception != rules::RuleVariant::kFaithful) return;
  const uint32_t id = Field<uint32_t>(object, ee::kObjectId);
  void* creature = CreatureById(id);
  if (!creature) return;
  const bool bonus = BonusActionFeatRow(spell);
  const bool potion = PotionItem(item);
  const bool action =
      rules::CastTakesAction(IsSpellRow(spell), bonus, potion, rules::IsGrenadeSpell(static_cast<int>(spell)));
  const bool player = Field<int32_t>(creature, ee::kCreatureIsPlayerCharacter) != 0;
  if (action) {
    if (g_last_cast.size() > 512) g_last_cast.clear();
    g_last_cast[id] = LastCast{CombatRoundsEnded(id), GameMs()};
  }
  if (player && (action || bonus || potion) && LogSlot()) {
    Log("round casts: 0x%08X %s goes off%s - %s", id, SpellNameOf(static_cast<int>(spell)).c_str(),
        item != ee::kObjectInvalid ? " (from an item)" : "",
        action   ? "its action this round (the Magic action): a Hide in combat refused until its next round"
        : potion ? "a potion: a Bonus Action, not its action"
                 : "through a Bonus Action's feat, not its action");
  }
}

bool CastThisRound(uint32_t id) {
  const auto it = g_last_cast.find(id);
  if (it == g_last_cast.end()) return false;
  // The swing's round (SwungThisRound): over once a round of its own ended since, or a round's time went by.
  return !rules::BonusActionFree(true, CombatRoundsEnded(id) != it->second.round,
                                 static_cast<long long>(GameMs() - it->second.at));
}

void ForgetCasts() { g_last_cast.clear(); }
