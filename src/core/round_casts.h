#pragma once

#include <stdint.h>

// #196 (owner, 2026-11-30: "should a spell cast this round also block a Hide in combat, like a swing?" - "1. yes"):
// each creature's last spell cast with its action (rules::CastTakesAction: the Magic action, a scroll's or a wand's
// spell; not a Bonus Action's feat, a potion, a grenade or a power), heard as it goes off - CNWSObject::
// SpellCastAndImpact, rules_spells2024.cpp's hook (a countered spell too: its action wasted, still spent). Perception
// faithful only. round_casts.cpp.
void SpellGoesOff(void* object, uint32_t spell, uint32_t item);
// It cast a spell with its action this round - the swing's round (round_swings.h's SwungThisRound): its round not
// ended since, within a round's time. ForgetCasts: a game started or loaded.
bool CastThisRound(uint32_t id);
void ForgetCasts();
// The item uses noted as they're ordered (item_use.h's UseItem guard, never refusing): a potion's base item kept for
// its spell going off, its item maybe gone by then. False (logged) when UseItem can't be hooked.
bool HearItemUses();

// rules_spells2024.cpp: CNWSObject::SpellCastAndImpact hooked once - Counterspell's (spellcasting faithful) and the
// round's casts above (perception faithful); false (logged) when it can't be.
bool HookSpellGoesOff();
