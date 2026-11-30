#include "check.h"
#include "rules/action_economy.h"
#include "rules/area_origin.h"
#include "rules/cantrips.h"
#include "rules/concentration.h"
#include "rules/hide_end.h"
#include "rules/material_components.h"
#include "rules/quickbar.h"
#include "rules/spells2024.h"

#include <algorithm>
#include <string>
#include <vector>

using namespace rules;

// #39 level 3, build 2 (owner, 2026-11-24: "you can start building #39"; Q4 A, Q8 A): SRD 5.2.1's Call Lightning,
// Vampiric Touch, Spirit Guardians, Mass Healing Word and Revivify - their rows, numbers and upcasting.
TEST(Level3Build2Table) {
  const Spell2024* call = Spell2024Of(kCallLightning);
  CHECK_EQ(call != nullptr, true);
  CHECK_EQ(call->level, 3);
  CHECK_EQ(call->dice, 3);
  CHECK_EQ(call->die, 10);
  CHECK_EQ(call->upcast_dice, 1);
  CHECK_EQ(call->damage_type, kDamageTypeLightning);
  CHECK_EQ(call->save == Ability::kDexterity && call->half_on_save, true);
  CHECK_EQ(call->shape == SpellShape2024::kSphere, true);
  CHECK_EQ(call->feet, 5);  // each creature within 5 feet of the bolt's point
  CHECK_EQ(std::string(call->script) == "n5_s_calllight", true);
  const Spell2024* touch = Spell2024Of(kVampiricTouch);
  CHECK_EQ(touch != nullptr, true);
  CHECK_EQ(touch->level, 3);
  CHECK_EQ(touch->effect == SpellEffect2024::kSpellAttack, true);
  CHECK_EQ(touch->melee, true);
  CHECK_EQ(touch->dice, 3);
  CHECK_EQ(touch->die, 6);
  CHECK_EQ(touch->damage_type, kDamageTypeNecrotic);
  CHECK_EQ(SpellDiceAt(*touch, 5), 5);  // 1d6 more a slot level above 3
  const Spell2024* guardians = Spell2024Of(kSpiritGuardians);
  CHECK_EQ(guardians != nullptr, true);
  CHECK_EQ(guardians->level, 3);
  CHECK_EQ(guardians->dice, 3);
  CHECK_EQ(guardians->die, 8);
  CHECK_EQ(guardians->save == Ability::kWisdom && guardians->half_on_save, true);
  CHECK_EQ(guardians->shape == SpellShape2024::kEmanation, true);
  CHECK_EQ(guardians->feet, 15);
  CHECK_EQ(SpellDiceAt(*guardians, 4), 4);
  const Spell2024* mass = Spell2024Of(kMassHealingWord);
  CHECK_EQ(mass != nullptr, true);
  CHECK_EQ(mass->level, 3);
  CHECK_EQ(mass->effect == SpellEffect2024::kHealing, true);
  CHECK_EQ(mass->bonus_action, true);
  CHECK_EQ(mass->dice, 2);
  CHECK_EQ(mass->die, 4);
  CHECK_EQ(SpellDiceAt(*mass, 3), 2);
  CHECK_EQ(SpellDiceAt(*mass, 5), 4);  // 1d4 more a slot level above 3
  const Spell2024* revivify = Spell2024Of(kRevivify);
  CHECK_EQ(revivify != nullptr, true);
  CHECK_EQ(revivify->level, 3);
  CHECK_EQ(revivify->melee, true);  // Touch
  // Mass Healing Word casts as every Bonus Action spell does: its feat casts its row, on you (its six chosen then).
  const BonusActionSpell* bonus = BonusActionSpellOf(kMassHealingWord);
  CHECK_EQ(bonus != nullptr, true);
  CHECK_EQ(bonus->bonus_row, kMassHealingWordBonus);
  CHECK_EQ(bonus->feat, kFeatMassHealingWord);
  CHECK_EQ(bonus->feet, 0);
  CHECK_EQ(BonusActionSpellOf(kMassHealingWordBonus) == bonus, true);
  CHECK_EQ(IsSlotSpellBonusFeat(kFeatMassHealingWord), true);
  CHECK_EQ(IsBonusActionSpellOrder(kMassHealingWord), true);
  CHECK_EQ(IsBonusActionSpellOrder(kMassHealingWordBonus), false);
  // The repeats are Magic actions (not Bonus Actions), beside their spells in the radial.
  CHECK_EQ(IsSlotSpellBonusFeat(kFeatCallLightningAgain) || IsSlotSpellBonusFeat(kFeatVampiricTouchAgain), false);
  const SpellActionLeaf* storm = SpellActionLeafOf(kCallLightning);
  CHECK_EQ(storm != nullptr && storm->feat == kFeatCallLightningAgain, true);
  const SpellActionLeaf* drain = SpellActionLeafOf(kVampiricTouch);
  CHECK_EQ(drain != nullptr && drain->feat == kFeatVampiricTouchAgain, true);
  CHECK_EQ(SpellActionLeafOf(kSpiritGuardians) == nullptr && SpellActionLeafOf(kRevivify) == nullptr, true);
  // Later uses: no cast to counter, no Verbal cast out of hiding; the spells themselves are casts.
  CHECK_EQ(SpellRowIsALaterUse(kCallLightningAgain) && SpellRowIsALaterUse(kVampiricTouchAgain), true);
  CHECK_EQ(SpellRowIsALaterUse(kCallLightning) || SpellRowIsALaterUse(kVampiricTouch), false);
  CHECK_EQ(SpellRowIsALaterUse(kSpiritGuardians) || SpellRowIsALaterUse(kMassHealingWordBonus), false);
  // Concentration: the three spells, not the repeats (each would end the spell it repeats).
  CHECK_EQ(IsConcentrationSpell(kCallLightning) && IsConcentrationSpell(kVampiricTouch), true);
  CHECK_EQ(IsConcentrationSpell(kSpiritGuardians), true);
  CHECK_EQ(IsConcentrationSpell(kCallLightningAgain) || IsConcentrationSpell(kVampiricTouchAgain), false);
  CHECK_EQ(IsConcentrationSpell(kMassHealingWord) || IsConcentrationSpell(kRevivify), false);
  // Revivify's diamond: 300 GP on hand, all of it consumed.
  const ComponentCost cost = CostlyComponent(kRevivify);
  CHECK_EQ(cost.needed, 300);
  CHECK_EQ(cost.consumed, 300);
  CHECK_EQ(ComponentAffordable(299, cost), false);
  CHECK_EQ(ComponentAffordable(300, cost), true);
  // The Emanation's lines start at its creature.
  CHECK_EQ(OriginOf2024(SpellShape2024::kEmanation) == AreaOrigin::kCreature, true);
}

TEST(Level3Build2CallLightning) {
  CHECK_EQ(CallLightningDice(3, false), 3);
  CHECK_EQ(CallLightningDice(3, true), 4);  // outdoors in a storm: 1d10 more
  CHECK_EQ(CallLightningDice(5, false), 5);
  CHECK_EQ(CallLightningDice(5, true), 6);
  CHECK_EQ(CallLightningDice(9, true), 10);
  // Outdoors in a storm: rain (1) or snow (2), above ground, not an interior.
  CHECK_EQ(OutdoorsInAStorm(false, true, 1), true);
  CHECK_EQ(OutdoorsInAStorm(false, true, 2), true);
  CHECK_EQ(OutdoorsInAStorm(false, true, 0), false);
  CHECK_EQ(OutdoorsInAStorm(false, true, -1), false);
  CHECK_EQ(OutdoorsInAStorm(true, true, 1), false);
  CHECK_EQ(OutdoorsInAStorm(false, false, 1), false);
  // Under the cloud: within its 60-foot radius (18.29 m) of the centre, a creature's half-width more.
  CHECK_EQ(UnderTheCloud(18.2f, 0.0f), true);
  CHECK_EQ(UnderTheCloud(18.4f, 0.0f), false);
  CHECK_EQ(UnderTheCloud(18.4f, 0.5f), true);
  CHECK_EQ(CallLightningAgainNow(true, 10.0f, 0.0f, true) == BoltAgain::kOk, true);
  CHECK_EQ(CallLightningAgainNow(false, 10.0f, 0.0f, true) == BoltAgain::kOtherArea, true);
  CHECK_EQ(CallLightningAgainNow(true, 25.0f, 0.5f, true) == BoltAgain::kNotUnder, true);
  CHECK_EQ(CallLightningAgainNow(true, 10.0f, 0.0f, false) == BoltAgain::kNotSeen, true);
  CHECK_EQ(CallLightningAgainNow(false, 25.0f, 0.0f, false) == BoltAgain::kOtherArea, true);  // the area first
}

TEST(Level3Build2VampiricTouchAndGuardians) {
  CHECK_EQ(VampiricTouchHealing(11), 5);  // half, rounded down
  CHECK_EQ(VampiricTouchHealing(1), 0);
  CHECK_EQ(VampiricTouchHealing(0), 0);
  CHECK_EQ(VampiricTouchHealing(-3), 0);
  CHECK_EQ(VampiricTouchHealing(36), 18);
  CHECK_EQ(SpiritGuardiansDamageType(false), kDamageTypeRadiant);  // good or neutral
  CHECK_EQ(SpiritGuardiansDamageType(true), kDamageTypeNecrotic);   // evil
  // nwn5e's default: the caster's enemies are affected; the caster, its allies and the neutral aren't.
  CHECK_EQ(SpiritGuardiansAffects(false, true), true);
  CHECK_EQ(SpiritGuardiansAffects(false, false), false);
  CHECK_EQ(SpiritGuardiansAffects(true, true), false);
  CHECK_EQ(SpiritGuardiansSpeedFactor(1.0f, true), 0.5f);
  CHECK_EQ(SpiritGuardiansSpeedFactor(2.0f, true), 1.0f);  // a Dash halved too
  CHECK_EQ(SpiritGuardiansSpeedFactor(1.0f, false), 1.0f);
}

// #39 DT-6d: Vampiric Touch: Again's touch as it goes off - within 5 feet (the edge distance and the slack), and not
// behind Total Cover from the caster.
TEST(VampiricTouchAgainReachesAsItGoesOff) {
  const float slack = 0.5f;
  const float reach = FeetToMetres(5) + slack;
  CHECK_EQ(VampiricTouchAgainReaches(0.0f, slack, Cover::kNone) == DrainReach::kReaches, true);
  CHECK_EQ(VampiricTouchAgainReaches(reach, slack, Cover::kNone) == DrainReach::kReaches, true);  // the edge: in reach
  CHECK_EQ(VampiricTouchAgainReaches(2.0f, slack, Cover::kNone) == DrainReach::kReaches, true);   // 5 feet + slack
  CHECK_EQ(VampiricTouchAgainReaches(2.0f, 0.0f, Cover::kNone) == DrainReach::kOutOfReach, true);  // past 5 feet
  CHECK_EQ(VampiricTouchAgainReaches(2.1f, slack, Cover::kNone) == DrainReach::kOutOfReach, true);
  CHECK_EQ(VampiricTouchAgainReaches(4.0f, slack, Cover::kNone) == DrainReach::kOutOfReach, true);  // DT-6d: from afar
  CHECK_EQ(VampiricTouchAgainReaches(1.0f, slack, Cover::kTotal) == DrainReach::kTotalCover, true);
  CHECK_EQ(VampiricTouchAgainReaches(1.0f, slack, Cover::kThreeQuarters) == DrainReach::kReaches, true);  // AC only
  CHECK_EQ(VampiricTouchAgainReaches(1.0f, slack, Cover::kHalf) == DrainReach::kReaches, true);
  CHECK_EQ(VampiricTouchAgainReaches(3.0f, slack, Cover::kTotal) == DrainReach::kOutOfReach, true);  // reach first
}

TEST(Level3Build2MassHealingWord) {
  const uint32_t me = 0x10;
  std::vector<HealCandidate> c;
  auto add = [&c](uint32_t id, int missing, int maximum, bool ally, bool seen) {
    HealCandidate h;
    h.id = id;
    h.missing = missing;
    h.maximum = maximum;
    h.ally = ally;
    h.seen = seen;
    c.push_back(h);
  };
  add(me, 4, 30, true, true);
  add(0x20, 20, 40, true, true);
  add(0x21, 0, 20, true, true);    // not hurt
  add(0x22, 15, 20, true, false);  // not seen
  add(0x23, 30, 30, false, true);  // not an ally
  add(0x24, 8, 10, true, true);
  add(0x25, 8, 40, true, true);    // as hurt as 0x24 by Hit Points, more of its maximum left
  std::vector<uint32_t> picked = MassHealingWordTargetsOf(me, c);
  CHECK_EQ(picked.size(), 4u);
  if (picked.size() == 4u) {
    CHECK_EQ(picked[0], 0x20u);
    CHECK_EQ(picked[1], 0x24u);
    CHECK_EQ(picked[2], 0x25u);
    CHECK_EQ(picked[3], me);
  }
  // The caster itself needs no sight; six at most, the most hurt first.
  c.clear();
  add(me, 1, 30, false, false);
  for (uint32_t i = 0; i < 8; ++i) add(0x30 + i, static_cast<int>(10 + i), 50, true, true);
  picked = MassHealingWordTargetsOf(me, c);
  CHECK_EQ(picked.size(), 6u);
  if (picked.size() == 6u) {
    CHECK_EQ(picked[0], 0x37u);
    CHECK_EQ(picked[5], 0x32u);
    CHECK_EQ(std::find(picked.begin(), picked.end(), me) == picked.end(), true);
  }
  // A tie on both counts: the caster first; a dying ally (below 0) the most hurt.
  c.clear();
  add(0x40, 5, 20, true, true);
  add(me, 5, 20, true, true);
  add(0x41, 25, 20, true, true);
  picked = MassHealingWordTargetsOf(me, c);
  CHECK_EQ(picked.size(), 3u);
  if (picked.size() == 3u) {
    CHECK_EQ(picked[0], 0x41u);
    CHECK_EQ(picked[1], me);
    CHECK_EQ(picked[2], 0x40u);
  }
  CHECK_EQ(MassHealingWordTargetsOf(me, {}).empty(), true);
}

TEST(Level3Build2Revivify) {
  CHECK_EQ(RevivifyNow(true, true, 0) == Revive::kOk, true);
  CHECK_EQ(RevivifyNow(true, true, 60000) == Revive::kOk, true);  // within the last minute
  CHECK_EQ(RevivifyNow(true, true, 60001) == Revive::kTooLate, true);
  CHECK_EQ(RevivifyNow(true, true, -1) == Revive::kUnknown, true);
  CHECK_EQ(RevivifyNow(false, true, 1000) == Revive::kNotDead, true);  // a dying player isn't dead
  CHECK_EQ(RevivifyNow(true, false, 1000) == Revive::kNotRaiseable, true);
  CHECK_EQ(RevivifyNow(false, false, -1) == Revive::kNotDead, true);  // not dead before anything else
}

// The repeats on the quickbar while their spells last (bits 53, 54).
TEST(Level3Build2Quickbar) {
  QuickbarFacts facts;
  facts.feats = {kFeatCallLightningAgain, kFeatVampiricTouchAgain};
  const std::vector<QuickbarAction> actions = QuickbarActions2024(facts);
  CHECK_EQ(actions.size(), 2u);
  if (actions.size() == 2u) {
    CHECK_EQ(actions[0].value, kFeatCallLightningAgain);
    CHECK_EQ(actions[0].record_bit, 53);
    CHECK_EQ(actions[1].value, kFeatVampiricTouchAgain);
    CHECK_EQ(actions[1].record_bit, 54);
  }
  const std::vector<int>& all = QuickbarActionFeats2024();
  CHECK_EQ(std::find(all.begin(), all.end(), kFeatCallLightningAgain) != all.end(), true);
  CHECK_EQ(std::find(all.begin(), all.end(), kFeatVampiricTouchAgain) != all.end(), true);
}

// The owner's CL-7 (2026-11-24: "didn't manage to get casted on again"): an NPC caster's repeat asked once a round of
// its own - a counted round end, half a round after the last ask; with none counted (CL-7's archer), every 7 s.
TEST(NpcRepeatRoundAsked) {
  CHECK_EQ(NpcRepeatRoundNow(4, 5, 6000), true);   // a round ended since: asked
  CHECK_EQ(NpcRepeatRoundNow(4, 5, 3000), true);
  CHECK_EQ(NpcRepeatRoundNow(4, 5, 2999), false);  // not twice in half a round
  CHECK_EQ(NpcRepeatRoundNow(4, 4, 6999), false);  // no round end, not yet 7 s
  CHECK_EQ(NpcRepeatRoundNow(4, 4, 7000), true);   // none counted: the clock asks
  CHECK_EQ(NpcRepeatRoundNow(4, 4, 0), false);     // the cast itself
  CHECK_EQ(NpcRepeatRoundNow(4, 5, -1), false);    // a clock behind (a new game): not yet
  CHECK_EQ(NpcRepeatRoundNow(9, 2, 4000), true);   // a count that went back still differs
}

// The owner's DT-6c (0.99.155: "Still doesn't do vampiric touch:again"): the creature an NPC caster's repeat aims at -
// the first of its fight's records naming a living enemy; its attack target reads none between swings.
TEST(NpcRepeatFoeFound) {
  const uint32_t self = 0x1A4, player = 0x7FFFFFFF, none = 0x7F000000;
  auto order = [](uint32_t id, bool living_enemy) {
    NpcFoeSeen seen;
    seen.id = id;
    seen.living_enemy = living_enemy;
    return seen;
  };
  auto swing = [](uint32_t id, bool living_enemy, long long ms) {
    NpcFoeSeen seen;
    seen.id = id;
    seen.living_enemy = living_enemy;
    seen.swing = true;
    seen.swing_ms = ms;
    return seen;
  };
  CHECK_EQ(NpcRepeatFoe({order(player, true)}, self), 0);                         // its attack target
  // DT-6c: no attack target between swings - its round's target names the player
  CHECK_EQ(NpcRepeatFoe({order(none, false), order(0, false), order(player, true)}, self), 2);
  CHECK_EQ(NpcRepeatFoe({order(0x55, false), order(player, true)}, self), 1);      // a dead or friendly one passed over
  CHECK_EQ(NpcRepeatFoe({order(self, true), order(player, true)}, self), 1);       // never itself
  CHECK_EQ(NpcRepeatFoe({order(none, true), order(0, true)}, self), -1);           // none named
  CHECK_EQ(NpcRepeatFoe({order(player, false)}, self), -1);                        // the player dead: none
  CHECK_EQ(NpcRepeatFoe({}, self), -1);
  CHECK_EQ(NpcRepeatFoe({order(none, false), swing(player, true, 9000)}, self), 1);  // swung at within 9 s
  CHECK_EQ(NpcRepeatFoe({order(none, false), swing(player, true, 9001)}, self), -1);  // an old swing
  CHECK_EQ(NpcRepeatFoe({swing(player, true, -1)}, self), -1);                     // a clock behind (a new game)
  CHECK_EQ(NpcRepeatFoe({swing(player, true, 0)}, self), 0);
  CHECK_EQ(NpcRepeatFoe({order(0x66, true), swing(player, true, 100)}, self), 0);  // the orders first
}
