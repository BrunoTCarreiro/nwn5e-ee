#pragma once

// When the 2024 Hide ends (#9, #33 T3; owner, 2026-11-23: "yes to both, go with your recommendations"). SRD 5.2.1,
// Hide: "You stop being hidden immediately after any of the following occurs: you make a sound louder than a whisper,
// an enemy finds you, you make an attack roll, or you cast a spell with a Verbal component." Not modelled: a sound
// louder than a whisper. Thief 9, Supreme Sneak: "Stealth Attack (Cost: 1d6). If you have the Hide action's Invisible
// condition, this attack doesn't end that condition on you if you end the turn behind Three-Quarters Cover or Total
// Cover." This file only decides.

#include "rules/cover.h"

namespace rules {

enum class HideAct { kAttackRoll, kCast };
struct HideActFacts {
  bool on = true;              // attack_ends_hiding (and the faithful rules)
  bool hiding = false;         // in stealth mode as it acts
  HideAct act = HideAct::kAttackRoll;
  bool verbal = false;         // a cast: the spell has a Verbal component (spells.2da VS)
  bool without_verbal = false; // a cast made without its Verbal component (Subtle Spell - not in nwn5e yet: the hook)
  bool stealth_attack = false; // an attack roll with Supreme Sneak's Stealth Attack among its Cunning Strike
};
// kEngine: not nwn5e's to decide (attack_ends_hiding=0: NWN's own - stealth mode ends as a swing or any cast starts).
// kStays: still hidden. kEndsAfter: hidden through the attack roll (its Advantage) or the cast, out of hiding right
// after. kAtTurnEnd: decided at the end of the turn (Stealth Attack: SupremeSneakKeeps).
enum class HideAfter { kEngine, kNotHiding, kStays, kEndsAfter, kAtTurnEnd };
HideAfter HideAfterAct(const HideActFacts& facts);

// At the end of the turn of a Stealth Attack: the least cover the hider has from the enemies who could see it (the
// SRD names no one; nwn5e reads it as from each of them). Hidden still behind Three-Quarters or Total Cover.
bool SupremeSneakKeeps(Cover least_cover);
// The least of two covers (the one an enemy sees the most of you through).
Cover LessCover(Cover a, Cover b);

// A spells.2da row that is a spell's later use, not a cast (its row's VS is the spell's): Spiritual Weapon's Strike,
// Flame Blade evoked again, Heat Metal's damage again, a Dragon's Breath exhale; and (HE-1's follow-up, 2026-11-23)
// Silent Image's Move, Produce Flame's Hurl, Dancing Lights' Move, Find Familiar's Dismiss and Recall - each the
// spell's own action while it lasts (a Magic action, a Bonus Action), not casting it. Using one isn't casting a spell
// - an attack roll it makes still ends the hide (Hurl's ranged spell attack).
bool SpellRowIsALaterUse(int row);

// #9 (owner's HE-1, 2026-11-23): a cast nwn5e carries out itself, with no cast action of the engine's - a Bonus Action
// spell through its feat's use, Spiritual Weapon at a spot - ends the hide as any cast HideAfterAct ends it: after its
// impact script when one runs (its attack roll made hidden), at once when none does; kNone when the hide stays (no
// Verbal component, Subtle Spell, a later use's row, not hiding, the rule off).
enum class OwnCastHideEnd { kNone, kAfterImpact, kAtOnce };
OwnCastHideEnd OwnCastEndsHide(const HideActFacts& facts, bool impact_runs);

// Supreme Sneak: Thief 9 (the SRD's one Rogue subclass, as Thief's Reflexes).
bool HasSupremeSneak(int rogue_level);

}  // namespace rules
