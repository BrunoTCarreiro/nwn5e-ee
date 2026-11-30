#include "rules/hide_start.h"

#include "rules/action_economy.h"

namespace rules {

HideCase HideCaseOf(bool enemy_nearby, bool in_combat) {
  if (in_combat) return HideCase::kInCombat;
  return enemy_nearby ? HideCase::kEnemyNearby : HideCase::kNoEnemyNearby;
}

HiddenFrom HiddenFromWatcher(const HideWatcher& watcher, bool naturally_stealthy) {
  if (!watcher.sees || !watcher.in_cone) return HiddenFrom::kOutOfSight;
  if (watcher.obscuring_area || (watcher.dark_spot && !watcher.darkvision)) return HiddenFrom::kHeavilyObscured;
  if (watcher.cover) return HiddenFrom::kCover;
  if (naturally_stealthy && watcher.larger_between) return HiddenFrom::kNaturallyStealthy;
  return HiddenFrom::kSeen;
}

bool SeenClearly(const HideWatcher& watcher, int light, bool naturally_stealthy) {
  return light == kLightBright && HiddenFromWatcher(watcher, naturally_stealthy) == HiddenFrom::kSeen;
}

int FirstSeeingWatcher(const HideWatcher* watchers, int count, bool naturally_stealthy) {
  for (int i = 0; watchers && i < count; ++i) {
    if (HiddenFromWatcher(watchers[i], naturally_stealthy) == HiddenFrom::kSeen) return i;
  }
  return -1;
}

bool HideStartMet(bool enemy_nearby, int first_seeing) { return !enemy_nearby || first_seeing < 0; }

bool LargerForNaturallyStealthy(int hider_size, int other_size) { return other_size >= hider_size + 1; }

bool StandsBetween(float ax, float ay, float bx, float by, float cx, float cy, float radius) {
  const float dx = bx - ax, dy = by - ay;
  const float length2 = dx * dx + dy * dy;
  if (length2 <= 1e-6f) return false;
  const float t = ((cx - ax) * dx + (cy - ay) * dy) / length2;
  if (t <= 0.0f || t >= 1.0f) return false;
  const float px = ax + t * dx - cx, py = ay + t * dy - cy;
  return px * px + py * py <= radius * radius;
}

HideRefusal HideRefusedBeforeRoll(HideCase which, bool start_met, int stealth_bonus, bool action_free,
                                  bool bonus_action, bool attacked_this_round, bool cast_this_round) {
  if (HideCostsAction(which, bonus_action) && attacked_this_round) return HideRefusal::kAttacked;
  if (HideCostsAction(which, bonus_action) && cast_this_round) return HideRefusal::kCastSpell;
  if (HideCostsAction(which, bonus_action) && !action_free) return HideRefusal::kActionUsed;
  if (!start_met) return HideRefusal::kSeen;
  if (which == HideCase::kNoEnemyNearby && 20 + stealth_bonus < kHideDc) return HideRefusal::kCannotReach15;
  return HideRefusal::kNone;
}

bool CastTakesAction(bool spell, bool bonus_action_feat, bool potion, bool grenade) {
  return spell && !bonus_action_feat && !potion && !grenade;
}

int HideRollUntilDc(int stealth_bonus, const std::function<int()>& d20, int* rolls) {
  int count = 0;
  while (count < kHideRollCap) {
    const int die = d20();
    ++count;
    if (die + stealth_bonus >= kHideDc) {
      if (rolls) *rolls = count;
      return die;
    }
  }
  if (rolls) *rolls = count;
  const int lowest = kHideDc - stealth_bonus;
  return lowest < 1 ? 1 : (lowest > 20 ? 20 : lowest);
}

bool HideRollHides(int total) { return total >= kHideDc; }

bool HideCostsAction(HideCase which, bool bonus_action) { return which == HideCase::kInCombat && !bonus_action; }

bool HideActionFree(bool spent, bool round_ended_since, long long ms_since_spent) {
  return BonusActionFree(spent, round_ended_since, ms_since_spent);
}

}  // namespace rules
