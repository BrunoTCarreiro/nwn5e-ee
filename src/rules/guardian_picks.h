#pragma once

#include <stdint.h>

#include <vector>

// #39 level 3, build 2 - Spirit Guardians' unaffected creatures (owner, 2026-11-24: "Spirit guardians: A by default, B
// should be toggleable in the options"). SRD 5.2.1: "When you cast this spell, you can designate creatures to be
// unaffected by it." A (the default): the caster's enemies are affected; the caster, its allies and creatures not
// hostile to it aren't. B (an option in Combat configuration, off by default): a player character's cast opens a picker
// first (core/target_window.cpp, #171's window) listing the creatures it sees within 60 feet, the enemies preselected as
// affected; OK casts it with those picks.

namespace rules {

constexpr int kGuardianPickFeet = 60;  // the creatures listed: those the caster sees this close
constexpr int kGuardianPickRows = 10;  // the nearest this many

// A creature the picker may list.
struct GuardianCandidate {
  uint32_t id = 0;
  float metres = 0.0f;  // from the caster
  bool enemy = false;   // hostile to the caster
  bool seen = false;    // the caster sees it
};

// One of the picker's rows.
struct GuardianRow {
  uint32_t id = 0;
  bool enemy = false;
  bool affected = false;  // the pick: affected, or designated unaffected
};

// The rows: the creatures the caster sees within `reach` metres but itself, nearest first (ties: the lower id), at most
// kGuardianPickRows; each preselected as the default would have it (an enemy affected, an ally or a neutral creature
// not).
std::vector<GuardianRow> GuardianPickRows(uint32_t caster, std::vector<GuardianCandidate> candidates, float reach);

// Switches the listed creature `id` between affected and unaffected; false when it isn't listed.
bool ToggleGuardianRow(std::vector<GuardianRow>* rows, uint32_t id);

// A creature not listed yet - picked in the world - added as a row with the pick switched from the default (the click
// is a change); false when it's already listed, the rows are full, or it's the caster.
bool AddGuardianRow(std::vector<GuardianRow>* rows, uint32_t caster, uint32_t id, bool enemy);

// The picks the cast keeps.
enum class GuardianPick { kNone, kAffected, kUnaffected };
struct GuardianPicks {
  std::vector<uint32_t> affected;
  std::vector<uint32_t> unaffected;
};
GuardianPicks GuardianPicksOf(const std::vector<GuardianRow>& rows);
GuardianPick GuardianPickOf(const GuardianPicks& picks, uint32_t id);

// Whom the Emanation affects: never the caster; a creature picked at the cast as it was picked; any other - one the
// picker didn't list (unseen, farther than 60 feet, or come later), or with no picker - by the default: an enemy is
// affected, an ally or a neutral creature isn't.
bool SpiritGuardiansAffectsPicked(bool is_caster, bool enemy, GuardianPick pick);

}  // namespace rules
