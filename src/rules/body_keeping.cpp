#include "rules/body_keeping.h"

#include <cstddef>

#include "rules/spells2024.h"  // kRevivifySeconds

namespace rules {

bool TakesOverDeath(const DyingBody& body) {
  if (body.load_game || body.player || body.associate || body.modules || body.spectacular || !body.in_area) {
    return false;
  }
  if (body.kept) return true;
  return body.destroyable && !body.lootable && body.engine_decays;
}

AfterDeath AfterTheDeath(const DeadBody& body) {
  if (!body.dead || body.lootable) return AfterDeath::kNothing;
  if (body.flags_changed || !body.destroyable) return AfterDeath::kEnginesDecay;
  return body.kept ? AfterDeath::kStillKept : AfterDeath::kKeep;
}

bool BagDue(uint64_t now_ms, uint64_t died_ms, uint32_t decay_ms) {
  return now_ms >= died_ms && now_ms - died_ms >= decay_ms;
}

bool ClickableNow(uint64_t now_ms, uint64_t died_ms) {
  return now_ms < died_ms || now_ms - died_ms <= static_cast<uint64_t>(kRevivifySeconds) * 1000;
}

bool KeptBodyClickable(uint64_t now_ms, uint64_t died_ms, bool known_time, bool holds_loot) {
  return holds_loot || (known_time && ClickableNow(now_ms, died_ms));
}

std::vector<uint32_t> KeptBodies::Keep(uint32_t id, uint32_t area, int cap) {
  Forget(id);
  std::vector<uint32_t> let_go;
  int here = CountIn(area);
  for (size_t i = 0; i < entries_.size() && here >= cap;) {
    if (entries_[i].area == area) {
      let_go.push_back(entries_[i].id);
      entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(i));
      --here;
    } else {
      ++i;
    }
  }
  entries_.push_back({id, area});
  return let_go;
}

bool KeptBodies::Forget(uint32_t id) {
  for (size_t i = 0; i < entries_.size(); ++i) {
    if (entries_[i].id == id) {
      entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(i));
      return true;
    }
  }
  return false;
}

bool KeptBodies::Has(uint32_t id) const {
  for (const Entry& entry : entries_) {
    if (entry.id == id) return true;
  }
  return false;
}

void KeptBodies::MoveTo(uint32_t id, uint32_t area) {
  for (Entry& entry : entries_) {
    if (entry.id == id) entry.area = area;
  }
}

std::vector<uint32_t> KeptBodies::LetGoWhereNoPlayer(const std::set<uint32_t>& areas_with_players) {
  std::vector<uint32_t> let_go;
  std::vector<Entry> kept;
  for (const Entry& entry : entries_) {
    if (areas_with_players.count(entry.area)) {
      kept.push_back(entry);
    } else {
      let_go.push_back(entry.id);
    }
  }
  entries_.swap(kept);
  return let_go;
}

int KeptBodies::CountIn(uint32_t area) const {
  int count = 0;
  for (const Entry& entry : entries_) count += entry.area == area;
  return count;
}

std::vector<uint32_t> KeptBodies::Ids() const {
  std::vector<uint32_t> ids;
  ids.reserve(entries_.size());
  for (const Entry& entry : entries_) ids.push_back(entry.id);
  return ids;
}

}  // namespace rules
