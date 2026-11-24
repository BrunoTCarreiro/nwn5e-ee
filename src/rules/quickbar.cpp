#include "rules/quickbar.h"

#include <algorithm>

#include "rules/class_features.h"
#include "rules/spells2024.h"

namespace rules {

namespace {

// Brutal Strike's sub-radial options (spells.barbarian.txt, FeatID = option * 65536 + 1311).
constexpr int kBrutalOptionForceful = 16000;
constexpr int kBrutalOptionHamstring = 16001;
constexpr int kBrutalOptionStaggering = 16002;
constexpr int kBrutalOptionSundering = 16003;
constexpr int kBrutalOptionOff = 16004;
// Cunning Strike's and Devious Strikes' (spells.rogue.txt; * 65536 + 1315 / 1316).
constexpr int kCunningOptionPoison = 16005;
constexpr int kCunningOptionTrip = 16006;
constexpr int kCunningOptionWithdraw = 16007;
constexpr int kCunningOptionOff = 16008;
constexpr int kDeviousOptionDaze = 16009;
constexpr int kDeviousOptionKnockOut = 16010;
constexpr int kDeviousOptionObscure = 16011;
constexpr int kCunningOptionCombatOptions = 16012;

// The record's bits - fixed once shipped (a character's record keeps them).
enum Bit {
  kBitSecondWind = 0,
  kBitRage = 1,
  kBitReckless = 2,
  kBitForceful = 3,
  kBitHamstring = 4,
  kBitStaggering = 5,
  kBitSundering = 6,
  kBitBrutalOff = 7,
  kBitIntimidatingPresence = 8,
  kBitShove = 9,
  kBitShovePush = 10,
  kBitGrapple = 11,
  kBitCunningPoison = 12,
  kBitCunningTrip = 13,
  kBitCunningWithdraw = 14,
  kBitCunningOff = 15,
  kBitDeviousDaze = 16,
  kBitDeviousKnockOut = 17,
  kBitDeviousObscure = 18,
  kBitCombatOptions = 19,
  kBitFlurryOfBlows = 20,
  kBitPatientDefense = 21,
  kBitStepOfTheWind = 22,
  kBitStunningStrike = 23,
  kBitSuperiorDefense = 24,
  kBitWholenessOfBody = 25,  // Monk part 4 (0.60.0)
  kBitQuiveringPalm = 26,
  kBitDisengage = 27,  // #54 (0.63.0)
  kBitDodge = 28,      // #56
  kBitDash = 29,
  kBitHelp = 30,
  // #53: the record's second half (bits 32 on).
  kBitActionSurge = 32,
  kBitCunningDash = 33,
  kBitCunningDisengage = 34,
  kBitCunningHide = 35,
  kBitSteadyAim = 36,
  kBitPatientDefenseFree = 37,  // #55
  kBitStepOfTheWindFree = 38,
  kBitPrepareSpells = 39,  // #36 Part 3a (0.75.3)
  kBitHuntersMarkMove = 40,  // #39 2a (0.99.20): while Hunter's Mark lasts
  kBitEscape = 41,           // #39 2a build 2c: while Entangle holds you
  kBitSilentImageMove = 42,  // #39 2a build 4b (0.99.47): while your Silent Image lasts
  kBitFamiliarDismiss = 43,  // #39 2a build 4c: while your familiar is here
  kBitFamiliarRecall = 44,   // #39 2a build 4c: while it's away
  // #39 level 2 build 1b: while the spell lasts (Flame Blade: Evoke while its blade is let go); Dragon's Breath's
  // exhale, a feat per type, while the breather has it.
  kBitSpiritualWeaponStrike = 45,
  kBitFlameBladeEvoke = 46,
  kBitHeatMetalAgain = 47,
  kBitDragonsBreathExhaleFirst = 48,  // 48-52: Acid, Cold, Fire, Lightning, Poison
  // #39 level 3 build 2: while the spell lasts, its Magic action again.
  kBitCallLightningAgain = 53,
  kBitVampiricTouchAgain = 54,
};

bool IsSecondWind(int value) {
  return value == kFeatSecondWind2 || value == kFeatSecondWind3 || value == kFeatSecondWind4;
}

}  // namespace

const std::vector<int>& QuickbarActionFeats2024() {
  static const std::vector<int> kFeats = {kFeatSecondWind2,    kFeatSecondWind3,  kFeatSecondWind4,
                                          kFeatRage,           kFeatRecklessAttack, kFeatBrutalStrike,
                                          kFeatIntimidatingPresence, kFeatKnockdownShove, kFeatShovePush,
                                          kFeatGrapple,        kFeatCunningStrike, kFeatDeviousStrikes,
                                          kFeatFlurryOfBlows,  kFeatPatientDefense, kFeatStepOfTheWind,
                                          kFeatStunningFist,   kFeatSuperiorDefense, kFeatWholenessOfBody,
                                          kFeatQuiveringPalm,  kFeatDisengage,    kFeatDodge,
                                          kFeatDash,           kFeatHelp,         kFeatActionSurge,
                                          kFeatCunningDash,    kFeatCunningDisengage, kFeatCunningHide,
                                          kFeatSteadyAim,      kFeatPatientDefenseFree, kFeatStepOfTheWindFree,
                                          kFeatPrepareSpells,  kFeatHuntersMarkMove, kFeatEscape,
                                          kFeatSilentImageMove, kFeatFamiliarDismiss, kFeatFamiliarRecall,
                                          kFeatSpiritualWeaponStrike, kFeatFlameBladeEvoke, kFeatHeatMetalAgain,
                                          kFeatDragonsBreathExhaleFirst, kFeatDragonsBreathExhaleFirst + 1,
                                          kFeatDragonsBreathExhaleFirst + 2, kFeatDragonsBreathExhaleFirst + 3,
                                          kFeatDragonsBreathExhaleLast, kFeatCallLightningAgain,
                                          kFeatVampiricTouchAgain};
  return kFeats;
}

std::vector<QuickbarAction> QuickbarActions2024(const QuickbarFacts& facts) {
  auto has = [&facts](int feat) {
    return std::find(facts.feats.begin(), facts.feats.end(), feat) != facts.feats.end();
  };
  std::vector<QuickbarAction> actions;
  const int second_wind = has(kFeatSecondWind4)   ? kFeatSecondWind4
                          : has(kFeatSecondWind3) ? kFeatSecondWind3
                          : has(kFeatSecondWind2) ? kFeatSecondWind2
                                                  : 0;
  if (second_wind) actions.push_back({kBitSecondWind, second_wind, "Second Wind"});
  if (has(kFeatRage)) actions.push_back({kBitRage, kFeatRage, "Rage"});
  if (has(kFeatRecklessAttack)) actions.push_back({kBitReckless, kFeatRecklessAttack, "Reckless Attack"});
  if (has(kFeatBrutalStrike)) {
    const struct {
      BrutalEffect effect;
      int option;
      int bit;
      const char* name;
    } kOptions[] = {
        {BrutalEffect::kForceful, kBrutalOptionForceful, kBitForceful, "Brutal Strike: Forceful Blow"},
        {BrutalEffect::kHamstring, kBrutalOptionHamstring, kBitHamstring, "Brutal Strike: Hamstring Blow"},
        {BrutalEffect::kStaggering, kBrutalOptionStaggering, kBitStaggering, "Brutal Strike: Staggering Blow"},
        {BrutalEffect::kSundering, kBrutalOptionSundering, kBitSundering, "Brutal Strike: Sundering Blow"},
    };
    for (const auto& o : kOptions) {
      if (BrutalEffectAvailable(o.effect, facts.barbarian_level)) {
        actions.push_back({o.bit, QuickbarFeatValue(kFeatBrutalStrike, o.option), o.name});
      }
    }
    actions.push_back({kBitBrutalOff, QuickbarFeatValue(kFeatBrutalStrike, kBrutalOptionOff), "Brutal Strike: Off"});
  }
  if (has(kFeatIntimidatingPresence)) {
    actions.push_back({kBitIntimidatingPresence, kFeatIntimidatingPresence, "Intimidating Presence"});
  }
  if (has(kFeatCunningStrike)) {
    actions.push_back({kBitCunningPoison, QuickbarFeatValue(kFeatCunningStrike, kCunningOptionPoison),
                       "Cunning Strike: Poison"});
    actions.push_back({kBitCunningTrip, QuickbarFeatValue(kFeatCunningStrike, kCunningOptionTrip), "Cunning Strike: Trip"});
    actions.push_back({kBitCunningWithdraw, QuickbarFeatValue(kFeatCunningStrike, kCunningOptionWithdraw),
                       "Cunning Strike: Withdraw"});
    actions.push_back({kBitCunningOff, QuickbarFeatValue(kFeatCunningStrike, kCunningOptionOff), "Cunning Strike: Off"});
    actions.push_back({kBitCombatOptions, QuickbarFeatValue(kFeatCunningStrike, kCunningOptionCombatOptions),
                       "Combat options"});
  }
  if (has(kFeatDeviousStrikes)) {
    actions.push_back({kBitDeviousDaze, QuickbarFeatValue(kFeatDeviousStrikes, kDeviousOptionDaze),
                       "Devious Strikes: Daze"});
    actions.push_back({kBitDeviousKnockOut, QuickbarFeatValue(kFeatDeviousStrikes, kDeviousOptionKnockOut),
                       "Devious Strikes: Knock Out"});
    actions.push_back({kBitDeviousObscure, QuickbarFeatValue(kFeatDeviousStrikes, kDeviousOptionObscure),
                       "Devious Strikes: Obscure"});
  }
  // Monk part 3 (0.56.0): Flurry of Blows' mode, the Focus feats, Stunning Strike (NWN's Stunning Fist).
  if (has(kFeatFlurryOfBlows)) actions.push_back({kBitFlurryOfBlows, kFeatFlurryOfBlows, "Flurry of Blows"});
  if (has(kFeatPatientDefense)) actions.push_back({kBitPatientDefense, kFeatPatientDefense, "Patient Defense"});
  if (has(kFeatStepOfTheWind)) actions.push_back({kBitStepOfTheWind, kFeatStepOfTheWind, "Step of the Wind"});
  if (has(kFeatStunningFist)) actions.push_back({kBitStunningStrike, kFeatStunningFist, "Stunning Strike"});
  if (has(kFeatSuperiorDefense)) actions.push_back({kBitSuperiorDefense, kFeatSuperiorDefense, "Superior Defense"});
  // Monk part 4 (0.60.0): Wholeness of Body (Open Hand 6), Quivering Palm (17). Open Hand Technique's choice
  // (Topple until changed) stays on its radial, !technique and !options - the record's bits are few.
  if (has(kFeatWholenessOfBody)) actions.push_back({kBitWholenessOfBody, kFeatWholenessOfBody, "Wholeness of Body"});
  if (has(kFeatQuiveringPalm)) actions.push_back({kBitQuiveringPalm, kFeatQuiveringPalm, "Quivering Palm"});
  if (has(kFeatKnockdownShove)) actions.push_back({kBitShove, kFeatKnockdownShove, "Shove"});
  if (has(kFeatShovePush)) actions.push_back({kBitShovePush, kFeatShovePush, "Shove: push"});
  if (has(kFeatGrapple)) actions.push_back({kBitGrapple, kFeatGrapple, "Grapple"});
  if (has(kFeatDisengage)) actions.push_back({kBitDisengage, kFeatDisengage, "Disengage"});  // #54 (3 B)
  if (has(kFeatDodge)) actions.push_back({kBitDodge, kFeatDodge, "Dodge"});                  // #56
  if (has(kFeatDash)) actions.push_back({kBitDash, kFeatDash, "Dash"});
  if (has(kFeatHelp)) actions.push_back({kBitHelp, kFeatHelp, "Rouse"});  // #39 build 2b: the Help action renamed
  // #53: the extra actions.
  if (has(kFeatActionSurge)) actions.push_back({kBitActionSurge, kFeatActionSurge, "Action Surge"});
  if (has(kFeatCunningDash)) actions.push_back({kBitCunningDash, kFeatCunningDash, "Cunning Action: Dash"});
  if (has(kFeatCunningDisengage)) {
    actions.push_back({kBitCunningDisengage, kFeatCunningDisengage, "Cunning Action: Disengage"});
  }
  if (has(kFeatCunningHide)) actions.push_back({kBitCunningHide, kFeatCunningHide, "Cunning Action: Hide"});
  if (has(kFeatSteadyAim)) actions.push_back({kBitSteadyAim, kFeatSteadyAim, "Steady Aim"});
  // #55: the Monk's free Patient Defense / Step of the Wind.
  if (has(kFeatPatientDefenseFree)) {
    actions.push_back({kBitPatientDefenseFree, kFeatPatientDefenseFree, "Patient Defense: Disengage"});
  }
  if (has(kFeatStepOfTheWindFree)) {
    actions.push_back({kBitStepOfTheWindFree, kFeatStepOfTheWindFree, "Step of the Wind: Dash"});
  }
  // #36 Part 3a (owner, 2026-11-05: "PR-4 where's the prepare spells in the radial menu?"): the window's button.
  // #39 2a (0.99.20; owner 2026-11-12: "I'm not a fan of using bonus actions automatically. I favour A. If there's an empty slot available put it there, but also have it available in the radial menu next to the hunter's mark"):
  // the feat Hunter's Mark grants while it lasts.
  if (has(kFeatHuntersMarkMove)) {
    actions.push_back({kBitHuntersMarkMove, kFeatHuntersMarkMove, "Hunter's Mark: Move"});
  }
  if (has(kFeatPrepareSpells)) actions.push_back({kBitPrepareSpells, kFeatPrepareSpells, "Prepare Spells"});
  // #39 2a build 2c (owner, 2026-11-12: "All recommended except Q3, go for B"): Escape, the feat a creature Entangle holds has while it's held.
  if (has(kFeatEscape)) actions.push_back({kBitEscape, kFeatEscape, "Escape"});
  // #39 2a build 4b (0.99.47, L4-27): Silent Image's Move, the feat its image grants while it lasts.
  if (has(kFeatSilentImageMove)) actions.push_back({kBitSilentImageMove, kFeatSilentImageMove, "Silent Image: Move"});
  // #39 2a build 4c: Find Familiar's Dismiss (its familiar here) and Recall (away).
  if (has(kFeatFamiliarDismiss)) {
    actions.push_back({kBitFamiliarDismiss, kFeatFamiliarDismiss, "Find Familiar: Dismiss"});
  }
  if (has(kFeatFamiliarRecall)) actions.push_back({kBitFamiliarRecall, kFeatFamiliarRecall, "Find Familiar: Recall"});
  // #39 level 2 build 1b (owner, 2026-11-18: Spiritual Weapon "quickbar and radial", Dragon's Breath "a player's breath a
  // quickbar action", Heat Metal "the repeat a quickbar action"): each spell's own action while it lasts.
  if (has(kFeatSpiritualWeaponStrike)) {
    actions.push_back({kBitSpiritualWeaponStrike, kFeatSpiritualWeaponStrike, "Spiritual Weapon: Strike"});
  }
  if (has(kFeatFlameBladeEvoke)) actions.push_back({kBitFlameBladeEvoke, kFeatFlameBladeEvoke, "Flame Blade: Evoke"});
  if (has(kFeatHeatMetalAgain)) actions.push_back({kBitHeatMetalAgain, kFeatHeatMetalAgain, "Heat Metal: Again"});
  static const char* const kExhales[] = {"Dragon's Breath: Exhale (Acid)", "Dragon's Breath: Exhale (Cold)",
                                         "Dragon's Breath: Exhale (Fire)", "Dragon's Breath: Exhale (Lightning)",
                                         "Dragon's Breath: Exhale (Poison)"};
  for (int i = 0; i <= kFeatDragonsBreathExhaleLast - kFeatDragonsBreathExhaleFirst; ++i) {
    if (has(kFeatDragonsBreathExhaleFirst + i)) {
      actions.push_back({kBitDragonsBreathExhaleFirst + i, kFeatDragonsBreathExhaleFirst + i, kExhales[i]});
    }
  }
  // #39 level 3 build 2 (Q4 A; the later-use feats of level 2's build 1b): Call Lightning's bolt and Vampiric Touch's
  // attack again, each a Magic action while its spell lasts.
  if (has(kFeatCallLightningAgain)) {
    actions.push_back({kBitCallLightningAgain, kFeatCallLightningAgain, "Call Lightning: Again"});
  }
  if (has(kFeatVampiricTouchAgain)) {
    actions.push_back({kBitVampiricTouchAgain, kFeatVampiricTouchAgain, "Vampiric Touch: Again"});
  }
  return actions;
}

bool SameQuickbarAction(int value_a, int value_b) {
  return value_a == value_b || (IsSecondWind(value_a) && IsSecondWind(value_b)) ||
         (IsRageFeat(value_a) && IsRageFeat(value_b));
}

std::vector<int> LostQuickbarActions(const std::vector<QuickbarSlot>& slots, const std::vector<QuickbarAction>& now) {
  QuickbarFacts every;
  every.feats = QuickbarActionFeats2024();
  every.barbarian_level = 20;
  const std::vector<QuickbarAction> all = QuickbarActions2024(every);
  auto matches = [](const std::vector<QuickbarAction>& actions, int value) {
    for (const QuickbarAction& a : actions) {
      if (SameQuickbarAction(a.value, value)) return true;
    }
    return false;
  };
  std::vector<int> lost;
  for (size_t i = 0; i < slots.size(); ++i) {
    if (slots[i].type != kQuickbarTypeFeat) continue;
    if (matches(all, slots[i].value) && !matches(now, slots[i].value)) lost.push_back(static_cast<int>(i));
  }
  return lost;
}

int QuickbarButtonFeat(int value) {
  const int feat = value & 0xFFFF;
  return IsRageFeat(feat) ? kFeatRage : feat;
}

std::vector<QuickbarChange> RebuildRestoredButtons(const std::vector<QuickbarSlot>& before,
                                                   const std::vector<QuickbarSlot>& now, const std::vector<int>& held) {
  std::vector<QuickbarChange> changes;
  const size_t count = std::min(before.size(), now.size());
  for (size_t i = 0; i < count; ++i) {
    if (before[i].type != kQuickbarTypeFeat || now[i].type != kQuickbarTypeEmpty) continue;
    const int value = before[i].value;
    if (std::find(held.begin(), held.end(), QuickbarButtonFeat(value)) == held.end()) continue;
    bool elsewhere = false;
    for (const QuickbarSlot& slot : now) {
      if (slot.type == kQuickbarTypeFeat && SameQuickbarAction(slot.value, value)) elsewhere = true;
    }
    if (!elsewhere) changes.push_back({static_cast<int>(i), IsRageFeat(value) ? kFeatRage : value, -1, false});
  }
  return changes;
}

std::vector<QuickbarChange> PlanQuickbar(const std::vector<QuickbarSlot>& slots, uint64_t placed,
                                         const std::vector<QuickbarAction>& actions, uint64_t* new_placed) {
  std::vector<QuickbarSlot> bar = slots;
  bar.resize(kQuickbarSlots);
  uint64_t record = placed;
  std::vector<QuickbarChange> changes;
  for (const QuickbarAction& action : actions) {
    const uint64_t bit = uint64_t{1} << action.record_bit;
    bool on_bar = false;
    for (int i = 0; i < kQuickbarSlots; ++i) {
      if (bar[i].type != kQuickbarTypeFeat || !SameQuickbarAction(bar[i].value, action.value)) continue;
      on_bar = true;
      // Second Wind after a level: the button follows the feat. Rage's chain is the engine's to move (0.59.5).
      if (bar[i].value != action.value && !IsRageFeat(bar[i].value)) {
        changes.push_back({i, action.value, action.record_bit, true});
        bar[i].value = action.value;
      }
    }
    if (record & bit) continue;  // placed before: never again
    if (on_bar) {
      record |= bit;
      continue;
    }
    for (int i = 0; i < kQuickbarSlots; ++i) {
      if (bar[i].type != kQuickbarTypeEmpty) continue;
      changes.push_back({i, action.value, action.record_bit, false});
      bar[i] = {kQuickbarTypeFeat, action.value};
      record |= bit;
      break;
    }
  }
  if (new_placed) *new_placed = record;
  return changes;
}

std::string QuickbarSlotLabel(int slot, bool number_keys) {
  if (slot < 0 || slot >= kQuickbarSlots) return "";
  const int key = slot % 12 + 1;
  if (number_keys && slot < 24 && key <= kQuickbarNumberKeys) return std::to_string(key);
  return "F" + std::to_string(key);
}

std::string QuickbarSlotKeys(int slot, bool number_keys) {
  if (slot < 0 || slot >= kQuickbarSlots) return "";
  const int key = slot % 12 + 1;
  const std::string row = slot < 12 ? "" : slot < 24 ? "Shift+" : "Ctrl+";
  const std::string f = row + "F" + std::to_string(key);
  // keys 1-9 on the first row and, Shift held, the second (Ctrl+1-4 keep EE's Quick Groups)
  if (number_keys && slot < 24 && key <= kQuickbarNumberKeys) return row + std::to_string(key) + " / " + f;
  return f;
}

}  // namespace rules
