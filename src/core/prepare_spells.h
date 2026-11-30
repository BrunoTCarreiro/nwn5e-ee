#pragma once

#include <stdint.h>

#include <string>
#include <vector>

// #36 Part 3a: the Prepare spells window and the lists behind it (prepare_spells.cpp).

// spellcasting faithful: the window, the Wizard's Spellbook item, the lists of creatures that aren't player characters.
void InstallPrepareSpells();

// A creature cast a spell from a class (rules_spell_slots.cpp, UnReadySpell): a Long Rest's change closes.
void PrepareSpellsNoteCast(void* creature);

// !test (test_commands.cpp): a rebuilt player character's 2024 caster lists start empty, as a new character's -
// the automatic level-ups (LevelUpHenchman) pick spells from the class package - its Spellbook too; the window
// opens. #169: with the profile's `spells` / `spellbook` names, the lists are set to them instead
// (rules::PickProfileSpells) and the window stays shut. The lines for the player (none for a character with no
// spellcasting class).
// #47 build 1d: the Evocation Savant record (picks taken) 0 on every rebuild; a profile's Wizard then gets `savant`
// (-1 unsaid: as many as its book holds past the regular count - rules::ProfileSavantTaken).
std::vector<std::string> PrepareSpellsReset(void* creature, const std::vector<std::string>& spells = {},
                                            const std::vector<std::string>& spellbook = {}, int savant = -1);

// #169 (0.99.71; the owner's 0.99.70 log: "set by the profile", then "window opened ... a Long Rest's change open"
// 0.1 s later): !test's rest after the rebuild (ForceRest) ends in RestDone, which opens the window for a rest that
// had none - so after a profile that set the spells, that window is dropped. The Long Rest's change stays open (the
// rebuild's rest is one): the radial's Prepare Spells still changes them.
void PrepareSpellsKeepShut(void* creature);
// #47 build 1a (Q2 A): a Wizard's Short Rest ended - the window opens for its class slot on the next update (an open
// one replaced): Arcane Recovery's tab and Memorize Spell's one swap (rules_wizard.cpp).
// False when it can't (not a player character, the window not installed).
bool PrepareSpellsOpenShortRest(void* creature, int class_slot);

// Part 3b-2: the player character's Spellbook (single player: the one player character; its book's spell ids), for
// the client's Spells page. Empty when there is none.
std::vector<int> PrepareSpellsPlayerBook();
// The player character those read (its server object id; 0 none seen yet).
uint32_t PrepareSpellsPlayerId();

// #47 build 1d (Q6 A): the player character's Evocation Savant picks, for the level-up Spells page - `taken` (the
// record, in its book already) and `owed` at `wizard_level` (0 unless the Wizard's features are faithful; no more
// than its list has Evocation spells for outside the book).
struct PrepareSpellsSavant {
  int taken = 0;
  int owed = 0;
};
PrepareSpellsSavant PrepareSpellsPlayerSavant(int wizard_level);

// #47 build 1b (Q3 A): whether `spell` (a cast's row: Alarm's kinds, Find Familiar's forms count as theirs) is one of
// Ritual Adept's in `creature`'s known list for that class slot - a Wizard's unprepared book Ritual, there out of
// combat: cast only as a Ritual (rules_spells2024.cpp), at no slot (rules_spell_slots.cpp).
bool RitualAdeptSpell(void* creature, int class_slot, int spell);
// The same for the player character (single player; the client's radial and quickbar).
bool RitualAdeptPlayerSpell(int class_slot, int spell);
