#pragma once

#include <stdint.h>

// #39 level 3 (owner, 2026-11-24: "Revivify: B"): the corpse investigation's body-keeping (rules/body_keeping.h,
// core/rules_body_keeping.cpp). An ordinary NPC's body stays where it fell beside its Remains bag until no player
// character is left in its area, so Revivify reaches it within its minute. Faithful spellcasting only.

// The state one death carries across the engine's CNWSEffectListHandler::OnApplyDeath (which runs the creature's
// OnDeath script inside it): by value, so a death inside an OnDeath (a script killing another) keeps its own.
struct KeptDeath {
  bool taken = false;  // nwn5e took the death over: its decay put off for the engine's call
  bool kept = false;   // its body kept already (a second death on it)
  uint32_t id = 0;
  uint32_t decay_ms = 0;  // its own DecayTime, put back after the call
  int destroyable = 1;
  int raiseable = 0;
  int selectable = 0;
  int lootable = 0;
  bool held_loot = false;  // #194: a kept body holding its loot - its Lootable cleared for the call (no second bag)
};

// Before and after the engine's death, from rules_dying.cpp's OnApplyDeath hook (the one hook on it).
KeptDeath KeptBodyBeforeDeath(void* object, void* effect, int load_game);
void KeptBodyAfterDeath(void* object, void* effect, const KeptDeath& before);

// Installs the body-keeping (faithful spellcasting): true when it needs the OnApplyDeath hook.
bool InstallKeptBodies();
