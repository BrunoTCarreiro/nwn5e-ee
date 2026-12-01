// #36 Part 3a (owner, 2026-11-04: "go with your recommendations. But for 3, can you make the window show up for wizard
// characters while they are resting? Here they can change their memorized spells but the button to accept the
// memorized spells only becomes enabled once the full rest completes?" - 1A 2A 3A; docs/PLAN.md "Phase 4"),
// spellcasting faithful: the Prepare spells window and the lists behind it.
// - A 2024 caster's known list (per class slot) is its cantrips (level 0) and prepared spells (1+): the radial and the
//   spellbook show those and casting takes any of them with any slot of its level (classes.if_spells2024;
//   rules_spell_slots.cpp caps the list at 2024's counts). A Wizard's whole spellbook is its Spellbook item - a book,
//   undroppable, the spell ids in its local n5_spellbook (copied on the character as nwn5e_spellbook) - and a scroll
//   it learns goes into the book.
// - The window (NUI n5prep): the class's cantrips, its prepared spells (from its class's list, or the Wizard's book)
//   and the Wizard's spellbook; a click picks or drops a spell and shows its description. It opens when a rest begins
//   (its Accept waits for the rest's end; an interrupted rest closes it, nothing changed - and a rest's start ends
//   an earlier rest's change, 0.75.2), from the radial (feat Prepare Spells)
//   and by itself when a list is empty or over its count (a new character, 0.75.0's change). What may change
//   (rules/spell_lists.h, SRD 5.2): filling a list up, always; as a Long Rest finishes - in the window of that rest,
//   until it is accepted, cancelled or closed (0.75.4: no grace period after it) - Cleric, Druid and Wizard any
//   prepared spell, Paladin and Ranger one, the Wizard one cantrip; the spellbook only grows. A rest with no window
//   at its start (ForceRest: a script's, !test's) opens one at its end.
// - Creatures that aren't player characters (henchmen too) cast as in Part 1: where a caster class's known list is
//   empty at a level it has slots for, it holds every spell of its class at that level (filled when first seen and
//   after a rest). NWN keeps no list for a Cleric, Druid, Paladin or Ranger, and a blueprint Wizard has only its
//   memorised spells (nw_skelmage), so without it they would cast nothing; a Bard's or Sorcerer's list stays.
// Part 3b: the Spells page at creation and level-up (with the level-up swaps: Bard and Sorcerer a spell, a cantrip).
// #47 build 1d (Q6 A): Evocation Savant - free Evocation picks for a Wizard 3+'s book, on the level-up page and, for
// those still owed (a record counts the ones taken), in the window's Spellbook tab.

#include "prepare_spells.h"

#include <windows.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "chat.h"
#include "config.h"
#include "creature.h"
#include "creature_update.h"
#include "ee_layout.h"
#include "effects.h"
#include "engine.h"
#include "hooks.h"
#include "log.h"
#include "nui.h"
#include "rest.h"
#include "script_hooks.h"
#include "player_text.h"
#include "records.h"
#include "rules/class_features.h"
#include "rules/nwn_conversion.h"
#include "rules/spell_lists.h"
#include "rules/spell_slots.h"
#include "rules/spells2024.h"
#include "rules/test_profile.h"
#include "rules/wizard.h"

int ClericExtraCantrips(void* stats, int class_row);  // rules_cleric.cpp (#42: Divine Order's Thaumaturge)
// rules_wizard.cpp (#47 build 1a): Arcane Recovery's spent slots (levels, highest first; empty when it's spent or
// there's none) and the picked ones given back.
std::vector<int> ArcaneRecoveryRowsOf(void* creature, int class_slot);
std::vector<int> ApplyArcaneRecovery(void* creature, int class_slot, const std::vector<int>& levels);

namespace {

constexpr const char* kWindow = "n5prep";
constexpr const char* kBookResRef = "nw_it_book015";  // a plain book (base item 74), renamed
constexpr const char* kBookTag = "n5_spellbook";
constexpr const char* kBookVar = "n5_spellbook";       // on the book: the spell ids, "107,166,..."
constexpr const char* kBookCopy = "nwn5e_spellbook";   // the same on the character
constexpr const char* kBookChecked = "nwn5e_spellbook_checked";  // 1 a book found, 2 none
constexpr const char* kChangeVar = "nwn5e_prepare_change";      // 1 while a Long Rest's change is open
constexpr const char* kBaseVar = "nwn5e_prepare_base";          // + slot: "c1,2/p3,4" when it opened
constexpr int kTabCantrips = 0;
constexpr int kTabPrepared = 1;
constexpr int kTabBook = 2;
constexpr int kTabRecovery = 3;  // #47: Arcane Recovery, at a Wizard's Short Rest's end
constexpr int kNwnClassWizard = 10;

using AddKnownFn = void (*)(void* class_info, uint8_t level, uint32_t spell);
using RemoveKnownFn = void (*)(void* class_info, uint8_t level, uint32_t spell);
using GetKnownFn = uint32_t (*)(void* class_info, uint8_t level, uint8_t index);
using NumberKnownFn = uint16_t (*)(void* class_info, uint8_t level);
using GetSpellFn = void* (*)(const void* spells, int id);
using SpellLevelFn = uint8_t (*)(void* spell, uint8_t nwn_class);
using SpellNameFn = void* (*)(void* spell, void* out);  // CExoString CNWSpell::GetSpellNameText()
using ExoStringFreeFn = void (*)(void* text);           // CExoString::~CExoString
using LearnScrollFn = int (*)(void* creature, uint32_t item);

AddKnownFn g_add_known = nullptr;
RemoveKnownFn g_remove_known = nullptr;
GetKnownFn g_get_known = nullptr;
NumberKnownFn g_number_known = nullptr;
GetSpellFn g_get_spell = nullptr;
SpellLevelFn g_spell_level = nullptr;
SpellNameFn g_spell_name = nullptr;
ExoStringFreeFn g_free_text = nullptr;
LearnScrollFn g_learn_scroll = nullptr;
int g_lines = 0;
bool g_installed = false;  // InstallPrepareSpells ran with its window and updates

bool LogLine() { return g_lines < 300 && ++g_lines; }

struct ExoText {
  char* text = nullptr;
  uint32_t length = 0;
};

struct SpellEntry {
  int id = 0;
  int level = 0;
  std::string name;
  int school = 0;  // #47 build 1d: spellschools.2da row (5 Evocation)
};

// --- The engine's lists ------------------------------------------------------------------------------------

void* RulesObject() {
  static void** const global = reinterpret_cast<void**>(EngineExport(ee::kRules));
  return global ? *global : nullptr;
}

void* ClassInfoOf(void* stats, int slot) {
  return static_cast<uint8_t*>(stats) + ee::kStatsClassInfo + slot * ee::kClassInfoSize;
}

bool IsPlayer(void* creature) { return creature && Field<int32_t>(creature, ee::kCreatureIsPlayerCharacter) != 0; }

uint32_t IdOf(void* creature) { return Field<uint32_t>(creature, ee::kObjectId); }

// The engine's known list at a level, as it is (Ritual Adept's spells too).
std::vector<int> KnownRaw(void* stats, int slot, int level) {
  std::vector<int> spells;
  void* info = ClassInfoOf(stats, slot);
  const int count = g_number_known(info, static_cast<uint8_t>(level));
  for (int i = 0; i < count && i < 255; ++i) {
    spells.push_back(static_cast<int>(g_get_known(info, static_cast<uint8_t>(level), static_cast<uint8_t>(i))));
  }
  return spells;
}

// #47 build 1b (Q3 A), Ritual Adept: a Wizard player character's unprepared book Ritual spells sit in its known list
// (the radial lists only that) while it may cast them - each marked by a record (saved with the character, so a loaded
// game knows them apart from its prepared spells). Every reader here of the prepared list skips them (Known).
constexpr const char* kAdeptPrefix = "nwn5e_adept_";  // + spell row: 1 while Ritual Adept put it in the known list

std::string AdeptVar(int spell) { return kAdeptPrefix + std::to_string(spell); }

bool AdeptMarked(void* creature, int spell) {
  if (!creature) return false;
  EnsureRecords(creature);
  return engine::GetLocalInt(creature, AdeptVar(spell).c_str()) == 1;
}

bool IsWizardSlot(void* stats, int slot) {
  const std::vector<rules::NwnClassSlot> slots = ReadClassSlots(stats);
  return slot >= 0 && slot < static_cast<int>(slots.size()) && slots[slot].nwn_class_id == kNwnClassWizard;
}

// The class's cantrips (level 0) or prepared spells at a level - a Wizard's without Ritual Adept's.
std::vector<int> Known(void* stats, int slot, int level) {
  std::vector<int> spells = KnownRaw(stats, slot, level);
  if (level < 1 || spells.empty()) return spells;
  void* creature = CreatureOf(stats);
  if (!IsPlayer(creature) || !IsWizardSlot(stats, slot)) return spells;
  spells.erase(std::remove_if(spells.begin(), spells.end(), [&](int spell) { return AdeptMarked(creature, spell); }),
               spells.end());
  return spells;
}

std::vector<int> KnownFrom(void* stats, int slot, int first_level, int last_level) {
  std::vector<int> spells;
  for (int level = first_level; level <= last_level; ++level) {
    for (int spell : Known(stats, slot, level)) spells.push_back(spell);
  }
  return spells;
}

// Every spell with a level for the class (0-9), by level then name; built once per class.
const std::vector<SpellEntry>& ClassSpells(int row) {
  static std::map<int, std::vector<SpellEntry>> catalogue;
  auto found = catalogue.find(row);
  if (found != catalogue.end()) return found->second;
  std::vector<SpellEntry>& entries = catalogue[row];
  void* rules_object = RulesObject();
  void* spells = rules_object ? Field<void*>(rules_object, ee::kRulesSpells) : nullptr;
  const int count = spells ? Field<int32_t>(spells, ee::kSpellArrayCount) : 0;
  for (int id = 0; id < count && count < 100000; ++id) {
    void* spell = g_get_spell(spells, id);
    if (!spell) continue;
    const int level = g_spell_level(spell, static_cast<uint8_t>(row));
    if (level > 9) continue;
    ExoText text;
    g_spell_name(spell, &text);
    std::string name = text.text ? text.text : "";
    g_free_text(&text);
    if (name.empty()) continue;
    entries.push_back({id, level, name, Field<uint8_t>(spell, ee::kSpellSchool)});
  }
  std::sort(entries.begin(), entries.end(), [](const SpellEntry& a, const SpellEntry& b) {
    return a.level != b.level ? a.level < b.level : a.name < b.name;
  });
  return entries;
}

// #39 (0.88.0, 4A): a spell off the class's list - a retired NWN cantrip - drops out of the window's lists.
const SpellEntry* EntryOf(int row, int id);
void DropUnlisted(int row, std::vector<int>* ids) {
  ids->erase(std::remove_if(ids->begin(), ids->end(), [row](int id) { return EntryOf(row, id) == nullptr; }),
             ids->end());
}

const SpellEntry* EntryOf(int row, int id) {
  for (const SpellEntry& e : ClassSpells(row)) {
    if (e.id == id) return &e;
  }
  return nullptr;
}

// The highest spell level the class has slots for at its level (0: cantrips only).
int TopLevel(int row, int level) {
  int top = 0;
  for (int spell_level = 1; spell_level <= 9; ++spell_level) {
    if (rules::SpellGain2024(row, level, spell_level) > 0) top = spell_level;
  }
  return top;
}

bool Contains(const std::vector<int>& list, int id) { return std::find(list.begin(), list.end(), id) != list.end(); }

std::string Join(const std::vector<int>& list) {
  std::string text;
  for (int id : list) text += (text.empty() ? "" : ",") + std::to_string(id);
  return text;
}

std::vector<int> Split(const std::string& text) {
  std::vector<int> list;
  size_t at = 0;
  while (at < text.size()) {
    const size_t end = text.find(',', at);
    const std::string piece = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
    if (!piece.empty()) list.push_back(atoi(piece.c_str()));
    if (end == std::string::npos) break;
    at = end + 1;
  }
  return list;
}

std::string Quoted(const std::string& text) {  // an NWScript string literal
  std::string out = "\"";
  for (char c : text) {
    if (c == '"' || c == '\\') out += '\\';
    if (c == '\n' || c == '\r') {
      out += ' ';
      continue;
    }
    out += c;
  }
  return out + "\"";
}

// --- The Wizard's Spellbook item ---------------------------------------------------------------------------------

std::vector<int> Book(void* creature) { return Split(engine::GetLocalString(creature, kBookCopy)); }

void WriteBook(void* creature, const std::vector<int>& book) {
  std::string listing;
  for (int level = 1; level <= 9; ++level) {
    std::string names;
    for (const SpellEntry& e : ClassSpells(kNwnClassWizard)) {
      if (e.level == level && Contains(book, e.id)) names += (names.empty() ? "" : ", ") + e.name;
    }
    if (!names.empty()) listing += "Level " + std::to_string(level) + ": " + names + ". ";
  }
  const std::string description =
      "Your spellbook: the level 1+ Wizard spells you know. After a Long Rest you prepare spells from it (Prepare "
      "Spells, on the radial). " + listing;
  std::string code =
      "object b = GetItemPossessedBy(OBJECT_SELF, \"" + std::string(kBookTag) + "\");\n"
      "if (!GetIsObjectValid(b)) {\n"
      "  b = CreateItemOnObject(\"" + std::string(kBookResRef) + "\", OBJECT_SELF, 1, \"" + kBookTag + "\");\n"
      "  SetName(b, \"Spellbook\"); SetIdentified(b, TRUE); SetItemCursedFlag(b, TRUE); SetPlotFlag(b, TRUE);\n"
      "}\n"
      "SetLocalString(b, \"" + kBookVar + "\", \"" + Join(book) + "\");\n"
      "SetLocalString(OBJECT_SELF, \"" + kBookCopy + "\", \"" + Join(book) + "\");\n"
      "SetDescription(b, " + Quoted(description) + ");\n";
  RunScriptChunk(code.c_str(), IdOf(creature));
}

// The book found on the character (its list copied on the character); false when it has none.
bool FindBook(void* creature) {
  std::string code =
      "object b = GetItemPossessedBy(OBJECT_SELF, \"" + std::string(kBookTag) + "\");\n"
      "if (GetIsObjectValid(b)) SetLocalString(OBJECT_SELF, \"" + kBookCopy + "\", GetLocalString(b, \"" + kBookVar +
      "\"));\n"
      "SetLocalInt(OBJECT_SELF, \"" + kBookChecked + "\", GetIsObjectValid(b) ? 1 : 2);\n";
  RunScriptChunk(code.c_str(), IdOf(creature));
  return engine::GetLocalInt(creature, kBookChecked) == 1;
}

// --- Who prepares what -------------------------------------------------------------------------------------------

struct CasterSlot {
  int slot = 0;
  int row = 0;
  int level = 0;
};

std::vector<CasterSlot> CasterSlots(void* stats) {
  std::vector<CasterSlot> casters;
  const std::vector<rules::NwnClassSlot> slots = ReadClassSlots(stats);
  for (size_t i = 0; i < slots.size(); ++i) {
    if (rules::CasterKindOfClass(slots[i].nwn_class_id) == rules::CasterKind::kNone) continue;
    casters.push_back({static_cast<int>(i), slots[i].nwn_class_id, slots[i].levels});
  }
  return casters;
}

bool ChangeOpen(void* creature) { return engine::GetLocalInt(creature, kChangeVar) != 0; }

void SetChangeOpen(void* creature, bool open) {
  if (ChangeOpen(creature) == open) return;
  engine::SetLocalInt(creature, kChangeVar, open ? 1 : 0);
}

// The lists when a Long Rest's change opened ("c1,2/p3,4"), per class slot.
void SaveBase(void* creature, void* stats, const CasterSlot& c) {
  const std::string value = "c" + Join(Known(stats, c.slot, 0)) + "/p" + Join(KnownFrom(stats, c.slot, 1, 9));
  std::string code = "SetLocalString(OBJECT_SELF, \"" + std::string(kBaseVar) + std::to_string(c.slot) + "\", \"" +
                     value + "\");";
  RunScriptChunk(code.c_str(), IdOf(creature));
}

void LoadBase(void* creature, int slot, std::vector<int>* cantrips, std::vector<int>* prepared) {
  const std::string value = engine::GetLocalString(creature, (std::string(kBaseVar) + std::to_string(slot)).c_str());
  const size_t split = value.find("/p");
  if (value.size() < 1 || value[0] != 'c' || split == std::string::npos) return;
  *cantrips = Split(value.substr(1, split - 1));
  *prepared = Split(value.substr(split + 2));
}

// --- The window ----------------------------------------------------------------------------------------------------

struct Session {
  CasterSlot caster;
  int extra_cantrips = 0;  // #42: a Thaumaturge's
  int tab = kTabPrepared;
  std::vector<int> cantrips, prepared, book;           // being edited
  std::vector<int> base_cantrips, base_prepared;       // what may go: the lists when the change opened
  std::vector<int> start_book;                         // the book when the window opened (it only grows)
  std::vector<int> shown;                              // the tab's spells, in the list's order
  bool resting = false;                                // opened as a rest began: Accept waits for its end
  bool rest_done = false;
  // #47 build 1a (Q2 A): opened at a Short Rest's end - Memorize Spell's swap (a Wizard 5+) and Arcane Recovery's
  // spent slots (their levels, highest first) with the rows picked (indices into them).
  bool short_rest = false;
  bool short_rest_over = false;                        // a spell was cast since: the window closes, nothing changed
  std::vector<int> recovery_rows;
  std::vector<int> recovery_picked;
  // #202 (owner, 2026-11-30: "A for #202"): a Short Rest's window (no Long Rest's change open, no rest begun) shows
  // only the tabs that can change, and the counts line only the open tab's count.
  bool short_view = false;
  rules::ShortRestTabs short_tabs;
  // #47 build 1d: Evocation Savant - the picks taken (the record) and owed (SavantOwedNow) when the window opened.
  int savant_taken = 0;
  int savant_high = 0;  // 0.100.2: those above level 2
  int savant_owed = 0;
  int selected = -1;
  std::string note;                                    // the last click's word
  int token = 0;                                       // its window (a replaced window's events aren't its)
};
std::map<uint32_t, Session> g_sessions;
// Opened on the next update - not from inside the engine's rest or a NUI event: the class slot (-1 the first),
// whether a rest has begun.
struct PendingOpen {
  int slot = -1;
  bool resting = false;
  bool short_rest = false;  // #47: a Wizard's Short Rest's end
};
std::map<uint32_t, PendingOpen> g_open_pending;
constexpr const char* kSeenVar = "nwn5e_prepare_seen";  // on a creature: its lists looked at (saved with it)

// --- #47 build 1b (Q3 A): Ritual Adept's spells in the known list ------------------------------------------------
constexpr const char* kAdeptOkVar = "n5_adept_ok";  // the update's look: out of a fight, the Spellbook carried
constexpr uint64_t kAdeptLookMs = 1000;
std::map<uint32_t, uint64_t> g_adept_due;  // a player character -> when its next look is due
struct AdeptNow {
  int slot = -1;            // its Wizard class slot
  std::vector<int> spells;  // Ritual Adept's spells in its known list
};
std::map<uint32_t, AdeptNow> g_adept_now;  // a player character -> the same, for the slot and client hooks (fast)
bool g_levelup_hooked = false;  // without it Ritual Adept's spells stay out of the known list

bool WizardFeaturesFaithful() {
  return g_config.class_features == rules::RuleVariant::kFaithful &&
         g_config.spellcasting == rules::RuleVariant::kFaithful;
}

// --- #47 build 1d (Q6 A): Evocation Savant ------------------------------------------------------------------------
// A record counts the free Evocation picks taken - none on a Wizard that levelled past 3 before it: all owed. The
// book's size doesn't decide (copied scrolls grow it too). The picks owed are extra places on the level-up Spells
// page (spells_page.cpp) and in the window's Spellbook tab, Evocation only once the regular places are used
// (rules::BookPickFits); the new book spells past the regular ones count as taken (rules::SplitBookPicks).
constexpr const char* kSavantVar = "nwn5e_savant_taken";
// 0.100.2's review (the picks in any order): how many of those were above level 2 - the picks left follow them.
constexpr const char* kSavantHighVar = "nwn5e_savant_high";

int SavantTaken(void* creature) {
  if (!creature) return 0;
  EnsureRecords(creature);
  return std::max(0, engine::GetLocalInt(creature, kSavantVar));
}

int SavantHigh(void* creature) {
  if (!creature) return 0;
  EnsureRecords(creature);
  return std::max(0, engine::GetLocalInt(creature, kSavantHighVar));
}

rules::NewBookSpell NewBookSpellOf(int id) {
  const SpellEntry* e = EntryOf(kNwnClassWizard, id);
  return {id, e ? e->level : 0, e && e->school == rules::kSchoolEvocation};
}

// The spells of `book` not in `before`, in the book's order.
std::vector<rules::NewBookSpell> NewBookSpells(const std::vector<int>& book, const std::vector<int>& before) {
  std::vector<rules::NewBookSpell> spells;
  for (int id : book) {
    if (!Contains(before, id)) spells.push_back(NewBookSpellOf(id));
  }
  return spells;
}

// The Savant picks a Wizard of `wizard_level` can take now: owed (its features faithful), and no more than its list
// has Evocation spells for outside `book` - a book holding them all leaves no place that can't be filled.
int SavantOwedNow(void* creature, int wizard_level, const std::vector<int>& book) {
  if (!WizardFeaturesFaithful()) return 0;
  const int taken = SavantTaken(creature);
  if (rules::EvocationSavantOwed(wizard_level, taken) <= 0) return 0;
  std::vector<rules::NewBookSpell> candidates;
  for (const SpellEntry& e : ClassSpells(kNwnClassWizard)) {
    if (e.level >= 1 && e.school == rules::kSchoolEvocation && !Contains(book, e.id)) {
      candidates.push_back({e.id, e.level, true});
    }
  }
  return static_cast<int>(
      rules::SplitBookPicks(candidates, 0, taken, wizard_level, SavantHigh(creature)).savant.size());
}

// The book's new spells (`picks`; the book held `book_before` before them): those filling Savant picks counted in the
// record, with a log line.
void TakeSavantPicks(void* creature, int wizard_level, int book_before, const std::vector<rules::NewBookSpell>& picks,
                     const char* where) {
  if (!WizardFeaturesFaithful() || picks.empty()) return;
  const int taken = SavantTaken(creature);
  if (rules::EvocationSavantOwed(wizard_level, taken) <= 0) return;
  const int high = SavantHigh(creature);
  const rules::SavantSplit split = rules::SplitBookPicks(
      picks, rules::RegularBookRoom(wizard_level, taken, book_before), taken, wizard_level, high);
  if (!split.savant.empty()) {
    SetRecord(creature, kSavantVar, taken + static_cast<int>(split.savant.size()));
    SetRecord(creature, kSavantHighVar, high + rules::EvocationSavantHigh(picks, split.savant));
  }
  if (LogLine()) {
    Log("prepare: 0x%08X Evocation Savant (%s) - %zu free Evocation spell(s) [%s], %d of %d taken; %zu regular "
        "[%s]%s",
        IdOf(creature), where, split.savant.size(), Join(split.savant).c_str(),
        taken + static_cast<int>(split.savant.size()), rules::EvocationSavantPicks(wizard_level), split.regular.size(),
        Join(split.regular).c_str(),
        split.over > 0 ? (", " + std::to_string(split.over) + " past the book's places (kept)").c_str() : "");
  }
}

int WizardSlotOf(void* stats) {
  for (const CasterSlot& c : CasterSlots(stats)) {
    if (c.row == kNwnClassWizard) return c.slot;
  }
  return -1;
}

// The Ritual Adept spells in its Wizard known list now.
std::vector<int> AdeptKnown(void* creature, void* stats, int slot) {
  std::vector<int> spells;
  if (slot < 0) return spells;
  for (int level = 1; level <= 9; ++level) {
    for (int spell : KnownRaw(stats, slot, level)) {
      if (AdeptMarked(creature, spell)) spells.push_back(spell);
    }
  }
  return spells;
}

void AddAdept(void* creature, void* stats, int slot, int spell) {
  const SpellEntry* e = EntryOf(kNwnClassWizard, spell);
  if (!e || e->level < 1) return;
  g_add_known(ClassInfoOf(stats, slot), static_cast<uint8_t>(e->level), static_cast<uint32_t>(spell));
  RegisterRecord(AdeptVar(spell));
  SetRecord(creature, AdeptVar(spell).c_str(), 1);
}

void RemoveAdept(void* creature, void* stats, int slot, int spell) {
  const SpellEntry* e = EntryOf(kNwnClassWizard, spell);
  if (e && slot >= 0) {
    g_remove_known(ClassInfoOf(stats, slot), static_cast<uint8_t>(e->level), static_cast<uint32_t>(spell));
  }
  SetRecord(creature, AdeptVar(spell).c_str(), 0);
}

// Ritual Adept's spells out of the known list - before anything reads or rewrites it as the prepared list (the window,
// a rest, a level-up, !test). Every Wizard Ritual spell's record is cleared, so none is left marked. The spells taken
// out; the next look (a second on) puts them back when it may.
std::vector<int> StripRitualAdept(void* creature, const char* why) {
  std::vector<int> removed;
  void* stats = StatsOf(creature);
  if (!stats || !IsPlayer(creature) || !g_installed) return removed;
  const int slot = WizardSlotOf(stats);
  removed = AdeptKnown(creature, stats, slot);
  for (int spell : removed) RemoveAdept(creature, stats, slot, spell);
  for (const SpellEntry& e : ClassSpells(kNwnClassWizard)) {
    if (rules::IsRitualSpell(e.id) && AdeptMarked(creature, e.id)) SetRecord(creature, AdeptVar(e.id).c_str(), 0);
  }
  g_adept_due[IdOf(creature)] = GetTickCount64() + kAdeptLookMs;
  g_adept_now.erase(IdOf(creature));
  if (!removed.empty() && LogLine()) {
    Log("prepare: 0x%08X Ritual Adept - %zu spell(s) out of the known list (%s)", IdOf(creature), removed.size(), why);
  }
  return removed;
}

// Each second, a Wizard player character's known list holds its book's unprepared Ritual spells (of levels it has
// slots for) while it may cast them: Wizard features faithful, out of a fight (in combat, or an enemy in sight), the
// Spellbook item carried, no Prepare spells window open or due, not resting.
void RitualAdeptUpdate(void* creature, void* stats) {
  const uint32_t id = IdOf(creature);
  const uint64_t now = GetTickCount64();
  uint64_t& due = g_adept_due[id];
  if (now < due) return;
  due = now + kAdeptLookMs;
  const int slot = WizardSlotOf(stats);
  if (slot < 0) {
    g_adept_now.erase(id);
    return;
  }
  std::vector<int> want;
  const bool resting = (Field<uint32_t>(creature, ee::kCreatureActivities) & ee::kActivityResting) != 0;
  if (g_levelup_hooked && WizardFeaturesFaithful() && !g_sessions.count(id) && !g_open_pending.count(id) &&
      !resting) {
    const std::string code =
        "object b = GetItemPossessedBy(OBJECT_SELF, \"" + std::string(kBookTag) + "\");\n"
        "if (GetIsObjectValid(b)) SetLocalString(OBJECT_SELF, \"" + kBookCopy + "\", GetLocalString(b, \"" + kBookVar +
        "\"));\n"
        "int f = GetIsInCombat() || GetIsObjectValid(GetNearestCreature(CREATURE_TYPE_REPUTATION, "
        "REPUTATION_TYPE_ENEMY, OBJECT_SELF, 1, CREATURE_TYPE_PERCEPTION, PERCEPTION_SEEN));\n"
        "SetLocalInt(OBJECT_SELF, \"" + kAdeptOkVar + "\", GetIsObjectValid(b) && !f);";
    engine::SetLocalInt(creature, kAdeptOkVar, 0);
    RunScriptChunk(code.c_str(), id);
    if (engine::GetLocalInt(creature, kAdeptOkVar) == 1) {
      std::vector<rules::BookSpell> book;
      for (int spell : Book(creature)) {
        const SpellEntry* e = EntryOf(kNwnClassWizard, spell);
        if (e) book.push_back({spell, e->level});
      }
      int wizard_level = 0;
      for (const CasterSlot& c : CasterSlots(stats)) {
        if (c.slot == slot) wizard_level = c.level;
      }
      want = rules::RitualAdeptSpells(book, KnownFrom(stats, slot, 1, 9), rules::WizardHighestSlotLevel(wizard_level));
    }
  }
  const std::vector<int> have = AdeptKnown(creature, stats, slot);
  int added = 0, removed = 0;
  for (int spell : have) {
    if (!Contains(want, spell)) RemoveAdept(creature, stats, slot, spell), ++removed;
  }
  for (int spell : want) {
    if (!Contains(have, spell)) AddAdept(creature, stats, slot, spell), ++added;
  }
  g_adept_now[id] = {slot, want};
  if ((added || removed) && LogLine()) {
    Log("prepare: 0x%08X Ritual Adept - %d unprepared Ritual spell(s) in the radial (%d in, %d out)", id,
        static_cast<int>(want.size()), added, removed);
  }
}

int CantripLimit(const Session& s) {
  return rules::CantripsKnown2024(s.caster.row, s.caster.level) + s.extra_cantrips;
}
int PreparedLimit(const Session& s) { return rules::PreparedSpells2024(s.caster.row, s.caster.level); }
// The book's regular places left when the window opened (#47 build 1d: the Savant's picks in it aside).
int BookRoom(const Session& s) {
  return rules::RegularBookRoom(s.caster.level, s.savant_taken, static_cast<int>(s.start_book.size()));
}
// The book's count: what it held, its regular places left and (#47 build 1d) the Savant picks owed.
int BookLimit(const Session& s) {
  return s.caster.row == kNwnClassWizard ? static_cast<int>(s.start_book.size()) + BookRoom(s) + s.savant_owed : 0;
}

// #47 build 1d: whether a spell may join the book - with Savant picks owed, all the new ones still fit a place
// (rules::BookPickFits: Evocation only once the regular places are used); else the count alone.
bool BookPickOk(const Session& s, int id) {
  if (s.savant_owed <= 0) return true;
  return rules::BookPickFits(NewBookSpells(s.book, s.start_book), NewBookSpellOf(id), BookRoom(s), s.savant_taken,
                             s.caster.level, s.savant_high);
}

// #47 build 1d: the Savant picks still to make in the window.
int SavantLeft(const Session& s) {
  if (s.savant_owed <= 0) return 0;
  const rules::SavantSplit split =
      rules::SplitBookPicks(NewBookSpells(s.book, s.start_book), BookRoom(s), s.savant_taken, s.caster.level,
                            s.savant_high);
  return std::max(0, s.savant_owed - static_cast<int>(split.savant.size()));
}

rules::ListChange PreparedChange(void* creature, const Session& s) {
  if (ChangeOpen(creature) || s.resting) return rules::LongRestChange(s.caster.row);
  // #47: Memorize Spell - a Wizard 5+'s one swap at a Short Rest's end.
  return s.short_rest ? rules::ShortRestChange(s.caster.row, s.caster.level) : rules::ListChange::kNone;
}

// #47: Arcane Recovery's picked rows, as slot levels.
std::vector<int> RecoveryLevels(const Session& s) {
  std::vector<int> levels;
  for (int index : s.recovery_picked) {
    if (index >= 0 && index < static_cast<int>(s.recovery_rows.size())) levels.push_back(s.recovery_rows[index]);
  }
  return levels;
}

rules::ListChange CantripChange(void* creature, const Session& s) {
  return ChangeOpen(creature) || s.resting ? rules::LongRestCantripChange(s.caster.row)
                                                                : rules::ListChange::kNone;
}

bool Waiting(const Session& s) { return s.resting && !s.rest_done; }

// 0.84.2 (owner, 2026-11-06, WZ-3: "should not allow to accept without picking all the spells and cantrips"):
// each list holds its count, or every spell it could take (rules::ListComplete).
bool Complete(const Session& s) {
  const int row = s.caster.row;
  const int top = TopLevel(row, s.caster.level);
  int cantrips = 0, prepared = 0, book = 0;
  for (const SpellEntry& e : ClassSpells(row)) {
    if (e.level == 0) {
      ++cantrips;
    } else if (e.level <= top) {
      ++book;
      if (!rules::PreparesFromSpellbook(row) || Contains(s.book, e.id)) ++prepared;
    }
  }
  return rules::ListComplete(static_cast<int>(s.cantrips.size()), CantripLimit(s), cantrips) &&
         rules::ListComplete(static_cast<int>(s.prepared.size()), PreparedLimit(s), prepared) &&
         (row != kNwnClassWizard || rules::ListComplete(static_cast<int>(s.book.size()), BookLimit(s), book));
}

bool Allowed(void* creature, const Session& s) {
  return rules::ListChangeAllowed(CantripChange(creature, s), s.base_cantrips, s.cantrips, CantripLimit(s)) &&
         rules::ListChangeAllowed(PreparedChange(creature, s), s.base_prepared, s.prepared, PreparedLimit(s)) &&
         rules::ListChangeAllowed(rules::ListChange::kNone, s.start_book, s.book, BookLimit(s));
}

const char* ClassName(int row) {
  switch (row) {
    case 1: return "Bard";
    case 2: return "Cleric";
    case 3: return "Druid";
    case 6: return "Paladin";
    case 7: return "Ranger";
    case 9: return "Sorcerer";
    case 10: return "Wizard";
    default: return "Caster";
  }
}

const char* ChangeWords(rules::ListChange change) {
  switch (change) {
    case rules::ListChange::kAny: return "any of them";
    case rules::ListChange::kOne: return "one of them";
    case rules::ListChange::kNone:
    default: return "none (fill empty places only)";
  }
}

std::string Layout(bool wizard, bool several, const rules::ShortRestTabs& tabs_shown) {
  using namespace nui;
  const std::string icon =
      "{\"type\":\"button_image\",\"label\":{\"bind\":\"ic\"},\"value\":null,\"id\":\"pi\",\"width\":32.0,"
      "\"height\":32.0,\"enabled\":{\"bind\":\"en\"}}";
  const std::string name =
      "{\"type\":\"button\",\"label\":{\"bind\":\"nm\"},\"value\":null,\"id\":\"sp\",\"height\":32.0,"
      "\"enabled\":{\"bind\":\"en\"}}";
  const std::string level = "{\"type\":\"label\",\"label\":null,\"value\":{\"bind\":\"lv\"},\"text_halign\":1,"
                            "\"text_valign\":1}";
  const std::string mark = "{\"type\":\"label\",\"label\":null,\"value\":{\"bind\":\"mk\"},\"text_halign\":1,"
                           "\"text_valign\":1}";
  const std::string list = ListView(Cell(icon, 32.0f, false) + "," + Cell(name, 0.0f, true) + "," +
                                        Cell(level, 70.0f, false) + "," + Cell(mark, 90.0f, false),
                                    Bind("n"), 34.0f);
  // The Wizard's Spellbook first: the book is what it prepares from (owner, 2026-11-05: "PR6. spellbook tab should
  // be the first one.").
  std::vector<std::string> buttons;  // #202: a Short Rest's view has only some of them
  if (wizard && tabs_shown.book) buttons.push_back(Sized(Button("t2", Str("Spellbook")), 140.0f));
  if (tabs_shown.cantrips) buttons.push_back(Sized(Button("t0", Str("Cantrips")), 140.0f));
  if (tabs_shown.prepared) buttons.push_back(Sized(Button("t1", Str("Prepared")), 140.0f));
  if (tabs_shown.recovery) {
    buttons.push_back(Sized(Button("t3", Str(PlayerText("wizard.recovery_tab_button"))), 160.0f));
  }
  std::string tabs;
  for (const std::string& b : buttons) tabs += (tabs.empty() ? "" : ",") + b;
  if (several) tabs += "," + Spacer() + "," + Sized(Button("cls", Str("Next class")), 140.0f);
  const std::string ok =
      "{\"type\":\"button\",\"label\":\"Accept\",\"value\":null,\"id\":\"ok\",\"width\":120.0,"
      "\"enabled\":{\"bind\":\"ok_on\"}}";
  const std::string root =
      Col(Label(Bind("head"), 26.0f) + "," + Label(Bind("counts"), 26.0f) + "," + Row(tabs) + "," +
          Label(Bind("tab"), 22.0f) + "," +
          Row(Sized(list, 480.0f) + "," + Text(Bind("desc"))) + "," + Text(Bind("status"), 56.0f) + "," +
          Row(Spacer() + "," + ok + "," + Sized(Button("cancel", Str("Cancel")), 120.0f)));
  return Window(root, Str("Prepare spells"), 100.0f, 70.0f, 980.0f, 680.0f);
}

std::string JsonString(const std::string& text) {
  std::string out = "\"";
  for (char c : text) {
    if (c == '"' || c == '\\') out += '\\';
    out += c;
  }
  return out + "\"";
}

// A spell tab's rows (Cantrips, Prepared, Spellbook).
void SyncSpellRows(uint32_t player, Session& s) {
  const int row = s.caster.row;
  const int top = TopLevel(row, s.caster.level);
  s.shown.clear();
  const std::vector<int>* picked = &s.prepared;
  if (s.tab == kTabCantrips) {
    picked = &s.cantrips;
    for (const SpellEntry& e : ClassSpells(row)) {
      if (e.level == 0) s.shown.push_back(e.id);
    }
  } else if (s.tab == kTabBook) {
    picked = &s.book;
    for (const SpellEntry& e : ClassSpells(row)) {
      if (e.level >= 1 && e.level <= top) s.shown.push_back(e.id);
    }
  } else {
    for (const SpellEntry& e : ClassSpells(row)) {
      if (e.level < 1 || e.level > top) continue;
      if (rules::PreparesFromSpellbook(row) && !Contains(s.book, e.id)) continue;
      s.shown.push_back(e.id);
    }
  }
  // 0.84.2 (SP-3): a full list greys the spells it doesn't hold; dropping one frees them.
  const int limit = s.tab == kTabCantrips ? CantripLimit(s) : s.tab == kTabBook ? BookLimit(s) : PreparedLimit(s);
  std::string names = "[", levels = "[", marks = "[", enabled = "[";  // each under the 8 KB literal cap
  for (size_t i = 0; i < s.shown.size(); ++i) {
    const SpellEntry* e = EntryOf(row, s.shown[i]);
    const bool on = Contains(*picked, s.shown[i]);
    const char* sep = i ? "," : "";
    // #47 build 1d: in the Spellbook tab, a spell no place left fits (Evocation Savant's) greyed too.
    const bool fits = on || s.tab != kTabBook || BookPickOk(s, s.shown[i]);
    enabled += std::string(sep) +
               (fits && rules::PickRowEnabled(on, static_cast<int>(picked->size()), limit) ? "true" : "false");
    names += sep + JsonString(e ? e->name : "?");
    levels += sep + JsonString(e && e->level ? "Level " + std::to_string(e->level) : "Cantrip");
    marks += sep + JsonString(on ? (s.tab == kTabBook ? "in book" : "prepared") : "");
  }
  names += "]";
  levels += "]";
  marks += "]";
  enabled += "]";
  NuiSetJson(player, kWindow, "en", enabled);
  NuiSetJson(player, kWindow, "nm", names);
  NuiSetJson(player, kWindow, "lv", levels);
  NuiSetJson(player, kWindow, "mk", marks);
  NuiSetJson(player, kWindow, "n", std::to_string(s.shown.size()));
  // The icons: spells.2da's IconResRef, read by the script.
  const int token = NuiToken(player, kWindow);
  std::string code = "json ids = JsonParse(\"[" + Join(s.shown) +
                     "]\"); json icons = JsonArray(); int i; int n = JsonGetLength(ids);\n"
                     "for (i = 0; i < n; i++) icons = JsonArrayInsert(icons, JsonString(Get2DAString(\"spells\", "
                     "\"IconResRef\", JsonGetInt(JsonArrayGet(ids, i)))));\n"
                     "NuiSetBind(OBJECT_SELF, " + std::to_string(token) + ", \"ic\", icons);";
  RunScriptChunk(code.c_str(), player);
}

// #47 build 1a: Arcane Recovery's tab - a row per spent slot (levels 1-5 within the budget, highest first); a row
// can be ticked while it fits the budget with the others.
void SyncRecoveryRows(uint32_t player, Session& s) {
  s.shown.clear();
  const std::vector<int> picked_levels = RecoveryLevels(s);
  std::string names = "[", levels = "[", marks = "[", enabled = "[";
  for (size_t i = 0; i < s.recovery_rows.size(); ++i) {
    s.shown.push_back(static_cast<int>(i));
    const int level = s.recovery_rows[i];
    const bool on = Contains(s.recovery_picked, static_cast<int>(i));
    const char* sep = i ? "," : "";
    enabled += std::string(sep) + (on || rules::ArcaneRecoveryFits(picked_levels, level, s.caster.level) ? "true"
                                                                                                         : "false");
    names += sep + JsonString(PlayerText("wizard.recovery_row", {{"level", std::to_string(level)}}));
    levels += sep + JsonString(PlayerText("wizard.recovery_level", {{"level", std::to_string(level)}}));
    marks += sep + JsonString(on ? PlayerText("wizard.recovery_mark") : std::string());
  }
  names += "]";
  levels += "]";
  marks += "]";
  enabled += "]";
  NuiSetJson(player, kWindow, "en", enabled);
  NuiSetJson(player, kWindow, "nm", names);
  NuiSetJson(player, kWindow, "lv", levels);
  NuiSetJson(player, kWindow, "mk", marks);
  NuiSetJson(player, kWindow, "n", std::to_string(s.shown.size()));
  // Each row's icon: the Wizard's own (classes.2da's Icon), read by the script.
  const std::string code = "json icons = JsonArray(); string r = Get2DAString(\"classes\", \"Icon\", " +
                           std::to_string(kNwnClassWizard) + "); int i;\nfor (i = 0; i < " +
                           std::to_string(s.shown.size()) +
                           "; i++) icons = JsonArrayInsert(icons, JsonString(r));\nNuiSetBind(OBJECT_SELF, " +
                           std::to_string(NuiToken(player, kWindow)) + ", \"ic\", icons);";
  RunScriptChunk(code.c_str(), player);
}

// The tab's rows and the window's texts.
void Sync(uint32_t player) {
  auto found = g_sessions.find(player);
  void* creature = CreatureById(player);
  if (found == g_sessions.end() || !creature) return;
  Session& s = found->second;
  const int row = s.caster.row;
  if (s.tab == kTabRecovery) {
    SyncRecoveryRows(player, s);
  } else {
    SyncSpellRows(player, s);
  }
  // Two lines (0.75.6: one was cut off past "spellbook 10 of"): the class, then the counts. The tab's hint is a
  // one-line label (kept short); the status wraps in its text box.
  const std::string head = std::string(ClassName(row)) + " " + std::to_string(s.caster.level);
  std::string counts = "Cantrips " + std::to_string(s.cantrips.size()) + " of " + std::to_string(CantripLimit(s)) +
                       "    Prepared " + std::to_string(s.prepared.size()) + " of " +
                       std::to_string(PreparedLimit(s));
  if (row == kNwnClassWizard) {  // 0.83.2 (owner: the labels "don't follow the button order"): the tabs' order
    counts = "Spellbook " + std::to_string(s.book.size()) + " of " + std::to_string(BookLimit(s)) + "    " + counts;
  }
  const std::string recovery_counts =  // #47: Arcane Recovery's slot levels picked of its budget
      s.recovery_rows.empty()
          ? std::string()
          : PlayerText("wizard.recovery_counts",
                       {{"picked", std::to_string(rules::SlotLevelsPicked(RecoveryLevels(s)))},
                        {"budget", std::to_string(rules::ArcaneRecoveryBudget(s.caster.level))}});
  if (s.short_view) {  // #202: the open tab's count alone (the whole line was cut off past "Arcane Recovery 0 of")
    counts = s.tab == kTabRecovery ? recovery_counts
             : s.tab == kTabCantrips
                 ? "Cantrips " + std::to_string(s.cantrips.size()) + " of " + std::to_string(CantripLimit(s))
             : s.tab == kTabBook
                 ? "Spellbook " + std::to_string(s.book.size()) + " of " + std::to_string(BookLimit(s))
                 : "Prepared " + std::to_string(s.prepared.size()) + " of " + std::to_string(PreparedLimit(s));
  } else if (!recovery_counts.empty()) {
    counts += "    " + recovery_counts;
  }
  const std::string tab = s.tab == kTabRecovery ? PlayerText("wizard.recovery_tab")
                          : s.tab == kTabCantrips ? "Cantrips you know - click one to pick or drop it"
                          : s.tab == kTabBook     ? "Spellbook - click a spell to add it (it stays in the book)"
                          : rules::PreparesFromSpellbook(row) ? "Prepared spells - from your spellbook"
                                                              : "Prepared spells - from your class's list";
  std::string status;
  if (Waiting(s)) {
    status = "Resting. You can change your spells now; Accept is ready once the rest is complete.";
  } else if (ChangeOpen(creature)) {
    status = std::string("After your Long Rest you can change prepared spells: ") +
             ChangeWords(rules::LongRestChange(row)) +
             (rules::LongRestCantripChange(row) != rules::ListChange::kNone ? "; and one cantrip" : "") +
             " - in this window; once you accept, cancel or close it, the change is over until your next Long "
             "Rest.";
  } else if (s.short_rest) {  // #47: Memorize Spell (a Wizard 5+), Arcane Recovery
    const bool memorize = rules::ShortRestChange(row, s.caster.level) != rules::ListChange::kNone;
    if (!s.recovery_rows.empty()) status = PlayerText("wizard.short_rest_recovery");
    if (memorize) status += (status.empty() ? "" : " ") + PlayerText("wizard.short_rest_memorize");
    if (status.empty()) status = "Fill empty places now; prepared spells change after a Long Rest.";
  } else {
    status = "Fill empty places now; prepared spells change after a Long Rest.";
  }
  const int savant_left = row == kNwnClassWizard ? SavantLeft(s) : 0;  // #47 build 1d
  if (savant_left > 0) {
    status += " " + PlayerText(savant_left == 1 ? "wizard.savant_status_one" : "wizard.savant_status",
                               {{"count", std::to_string(savant_left)}});
  }
  if (!s.note.empty()) status = s.note + " " + status;
  const bool complete = Complete(s);  // 0.84.2 (WZ-3): every list filled first
  const bool ok = !Waiting(s) && Allowed(creature, s) && complete;
  if (!Waiting(s) && !Allowed(creature, s)) status += " Too many changes for this rest - undo some to accept.";
  if (!Waiting(s) && !complete) {
    status += row == kNwnClassWizard ? " Accept once your spellbook, cantrips and prepared spells are all picked."
                                     : " Accept once your cantrips and prepared spells are all picked.";
  }
  NuiSetTexts(player, kWindow, {{"head", head}, {"counts", counts}, {"tab", tab}, {"status", status}});
  NuiSetJson(player, kWindow, "ok_on", ok ? "true" : "false");
}

void ShowDescription(uint32_t player, int spell) {
  const int token = NuiToken(player, kWindow);
  if (!token) return;
  std::string code = "NuiSetBind(OBJECT_SELF, " + std::to_string(token) +
                     ", \"desc\", JsonString(GetStringByStrRef(StringToInt(Get2DAString(\"spells\", \"SpellDesc\", " +
                     std::to_string(spell) + ")))));";
  RunScriptChunk(code.c_str(), player);
}

// #202: whether a tab is in the window (a Short Rest's view shows only the tabs that can change).
bool TabShown(const Session& s, int tab) {
  if (tab == kTabRecovery) return !s.recovery_rows.empty() && (!s.short_view || s.short_tabs.recovery);
  if (!s.short_view) return tab != kTabBook || s.caster.row == kNwnClassWizard;
  return tab == kTabBook ? s.short_tabs.book : tab == kTabCantrips ? s.short_tabs.cantrips : s.short_tabs.prepared;
}

void Open(uint32_t player, int slot, bool resting, bool short_rest = false) {
  void* creature = CreatureById(player);
  void* stats = StatsOf(creature);
  if (!stats) return;
  StripRitualAdept(creature, "the Prepare spells window");  // #47 build 1b: its lists are the prepared ones
  const std::vector<CasterSlot> casters = CasterSlots(stats);
  if (casters.empty()) {
    TellPlayer(player, PlayerText("prepare_spells.prepare_spells_you_have_no"));
    return;
  }
  const CasterSlot* caster = &casters[0];
  for (const CasterSlot& c : casters) {
    if (c.slot == slot) caster = &c;
  }
  Session s;
  s.caster = *caster;
  s.extra_cantrips = ClericExtraCantrips(stats, s.caster.row);
  s.resting = resting;
  s.short_rest = short_rest;
  if (short_rest && s.caster.row == kNwnClassWizard) s.recovery_rows = ArcaneRecoveryRowsOf(creature, s.caster.slot);
  s.cantrips = Known(stats, s.caster.slot, 0);
  s.prepared = KnownFrom(stats, s.caster.slot, 1, 9);
  if (s.caster.row == kNwnClassWizard) {
    s.book = s.start_book = Book(creature);
    s.savant_taken = SavantTaken(creature);  // #47 build 1d
    s.savant_high = SavantHigh(creature);
    s.savant_owed = SavantOwedNow(creature, s.caster.level, s.book);
  }
  s.base_cantrips = s.cantrips;
  s.base_prepared = s.prepared;
  if (ChangeOpen(creature)) LoadBase(creature, s.caster.slot, &s.base_cantrips, &s.base_prepared);
  // #39 (0.88.0, 4A): "a character who knows one drops it at its next Prepare" - out of the base too, so it
  // isn't counted as a change of the rest's.
  for (std::vector<int>* ids : {&s.cantrips, &s.prepared, &s.base_cantrips, &s.base_prepared}) {
    DropUnlisted(s.caster.row, ids);
  }
  if (s.prepared.empty() && !s.cantrips.empty() && CantripLimit(s) > 0) s.tab = kTabPrepared;
  if (s.cantrips.empty() && CantripLimit(s) > 0) s.tab = kTabCantrips;
  if (s.caster.row == kNwnClassWizard && static_cast<int>(s.book.size()) < BookLimit(s)) s.tab = kTabBook;
  if (!s.recovery_rows.empty()) s.tab = kTabRecovery;  // #47: a Short Rest's Arcane Recovery first
  rules::ShortRestTabs tabs_shown;  // every tab (Arcane Recovery's only with its rows)
  tabs_shown.book = tabs_shown.cantrips = tabs_shown.prepared = true;
  tabs_shown.recovery = !s.recovery_rows.empty();
  s.short_view = short_rest && !resting && !ChangeOpen(creature);
  if (s.short_view) {  // #202
    s.short_tabs = rules::ShortRestTabsShown(
        !s.recovery_rows.empty(), rules::ShortRestChange(s.caster.row, s.caster.level) != rules::ListChange::kNone,
        s.caster.row == kNwnClassWizard && static_cast<int>(s.book.size()) < BookLimit(s),
        static_cast<int>(s.cantrips.size()) < CantripLimit(s),
        static_cast<int>(s.prepared.size()) < PreparedLimit(s));
    tabs_shown = s.short_tabs;
    if (!TabShown(s, s.tab)) {
      s.tab = tabs_shown.recovery ? kTabRecovery
              : tabs_shown.prepared ? kTabPrepared
              : tabs_shown.book     ? kTabBook
                                    : kTabCantrips;
    }
  }
  g_sessions[player] = s;
  const int token =
      NuiOpen(player, kWindow, Layout(s.caster.row == kNwnClassWizard, casters.size() > 1, tabs_shown));
  if (!token) {
    g_sessions.erase(player);
    return;
  }
  g_sessions[player].token = token;
  Sync(player);
  if (s.tab == kTabRecovery) NuiSetTexts(player, kWindow, {{"desc", PlayerText("wizard.arcane_recovery_srd")}});
  if (LogLine()) {
    Log("prepare: 0x%08X window opened - %s %d%s%s, cantrips %zu, prepared %zu%s", player, ClassName(s.caster.row),
        s.caster.level, resting ? " (a rest began)" : "", short_rest ? " (a Short Rest ended)" : "",
        s.cantrips.size(), s.prepared.size(), ChangeOpen(creature) ? ", a Long Rest's change open" : "");
    if (!s.recovery_rows.empty()) {
      std::string rows;
      for (int level : s.recovery_rows) rows += (rows.empty() ? "" : ",") + std::to_string(level);
      Log("prepare: 0x%08X Arcane Recovery offered - spent slots %s, budget %d", player, rows.c_str(),
          rules::ArcaneRecoveryBudget(s.caster.level));
    }
  }
}

// Accept: the lists into the engine (and the book).
void Commit(uint32_t player) {
  auto found = g_sessions.find(player);
  void* creature = CreatureById(player);
  void* stats = StatsOf(creature);
  if (found == g_sessions.end() || !stats) return;
  const Session& s = found->second;
  void* info = ClassInfoOf(stats, s.caster.slot);
  const std::vector<int> cantrips = Known(stats, s.caster.slot, 0);
  const std::vector<int> prepared = KnownFrom(stats, s.caster.slot, 1, 9);
  int removed = 0, added = 0;
  for (int id : cantrips) {
    if (!Contains(s.cantrips, id)) g_remove_known(info, 0, static_cast<uint32_t>(id)), ++removed;
  }
  for (int id : s.cantrips) {
    if (!Contains(cantrips, id)) g_add_known(info, 0, static_cast<uint32_t>(id)), ++added;
  }
  for (int id : prepared) {
    const SpellEntry* e = EntryOf(s.caster.row, id);
    if (e && !Contains(s.prepared, id)) g_remove_known(info, static_cast<uint8_t>(e->level), static_cast<uint32_t>(id)), ++removed;
  }
  for (int id : s.prepared) {
    const SpellEntry* e = EntryOf(s.caster.row, id);
    if (e && !Contains(prepared, id)) g_add_known(info, static_cast<uint8_t>(e->level), static_cast<uint32_t>(id)), ++added;
  }
  if (s.caster.row == kNwnClassWizard && s.book != s.start_book) {
    WriteBook(creature, s.book);
    // #47 build 1d: the new ones past the regular places are Savant picks taken.
    if (s.savant_owed > 0) {
      TakeSavantPicks(creature, s.caster.level, static_cast<int>(s.start_book.size()),
                      NewBookSpells(s.book, s.start_book), "the Prepare spells window");
    }
  }
  // #47: Arcane Recovery's picked slots back (the use spent only when one is picked).
  const std::vector<int> picked = RecoveryLevels(s);
  const std::vector<int> recovered =
      picked.empty() ? std::vector<int>() : ApplyArcaneRecovery(creature, s.caster.slot, picked);
  if (!recovered.empty()) {
    std::string slots;
    for (int level : recovered) slots += (slots.empty() ? "" : ", ") + std::to_string(level);
    TellPlayer(player, PlayerText("wizard.recovered", {{"slots", slots}}));
  }
  if (LogLine()) {
    Log("prepare: 0x%08X accepted - %s: cantrips %zu, prepared %zu (+%d -%d)%s", player, ClassName(s.caster.row),
        s.cantrips.size(), s.prepared.size(), added, removed,
        s.book != s.start_book ? (", spellbook " + std::to_string(s.book.size())).c_str() : "");
  }
}

void Toggle(uint32_t player, int index) {
  auto found = g_sessions.find(player);
  void* creature = CreatureById(player);
  if (found == g_sessions.end() || !creature) return;
  Session& s = found->second;
  if (index < 0 || index >= static_cast<int>(s.shown.size())) return;
  const int id = s.shown[index];
  s.selected = id;
  s.note.clear();
  if (s.tab == kTabRecovery) {  // #47: a spent slot ticked or unticked, within the budget
    auto at = std::find(s.recovery_picked.begin(), s.recovery_picked.end(), index);
    if (at != s.recovery_picked.end()) {
      s.recovery_picked.erase(at);
    } else if (rules::ArcaneRecoveryFits(RecoveryLevels(s), s.recovery_rows[index], s.caster.level)) {
      s.recovery_picked.push_back(index);
    } else {
      s.note = PlayerText("wizard.recovery_over_budget");
    }
    Sync(player);
    NuiSetTexts(player, kWindow, {{"desc", PlayerText("wizard.arcane_recovery_srd")}});
    return;
  }
  std::vector<int>* list = s.tab == kTabCantrips ? &s.cantrips : s.tab == kTabBook ? &s.book : &s.prepared;
  const int limit = s.tab == kTabCantrips ? CantripLimit(s) : s.tab == kTabBook ? BookLimit(s) : PreparedLimit(s);
  auto at = std::find(list->begin(), list->end(), id);
  if (at != list->end()) {
    if (s.tab == kTabBook && Contains(s.start_book, id)) {
      s.note = "A spell stays in your spellbook.";
    } else {
      list->erase(at);
      if (s.tab == kTabBook) s.prepared.erase(std::remove(s.prepared.begin(), s.prepared.end(), id), s.prepared.end());
    }
  } else if (static_cast<int>(list->size()) >= limit) {
    s.note = "That list is full - drop a spell first.";
  } else if (s.tab == kTabBook && !BookPickOk(s, id)) {  // #47 build 1d
    s.note = PlayerText("wizard.savant_only");
  } else {
    list->push_back(id);
  }
  Sync(player);
  ShowDescription(player, id);
}

// The window closed (Accept, Cancel, its X): a Long Rest's change is over (0.75.4).
void EndSession(uint32_t player, const char* how) {
  g_sessions.erase(player);
  void* creature = CreatureById(player);
  if (creature && ChangeOpen(creature)) {
    SetChangeOpen(creature, false);
    if (LogLine()) Log("prepare: 0x%08X window %s - the Long Rest's change is over", player, how);
  }
}

void OnEvent(const NuiEvent& event) {
  auto found = g_sessions.find(event.player);
  if (event.type == "close") {
    if (found != g_sessions.end() && found->second.token == event.token) EndSession(event.player, "closed");
    return;
  }
  if (event.type != "click" || found == g_sessions.end()) return;
  Session& s = found->second;
  if (event.element == "sp" || event.element == "pi") {
    Toggle(event.player, event.array_index);
  } else if ((event.element == "t0" || event.element == "t1" || event.element == "t2" || event.element == "t3") &&
             TabShown(s, event.element[1] - '0')) {
    s.tab = event.element[1] - '0';
    s.note.clear();
    Sync(event.player);
    if (s.tab == kTabRecovery) NuiSetTexts(event.player, kWindow, {{"desc", PlayerText("wizard.arcane_recovery_srd")}});
  } else if (event.element == "cls") {
    void* stats = StatsOf(CreatureById(event.player));
    const std::vector<CasterSlot> casters = stats ? CasterSlots(stats) : std::vector<CasterSlot>();
    int next = casters.empty() ? 0 : casters[0].slot;
    for (size_t i = 0; i < casters.size(); ++i) {
      if (casters[i].slot == s.caster.slot && i + 1 < casters.size()) next = casters[i + 1].slot;
    }
    // NuiOpen replaces it on the next update; a spell cast since the Short Rest ended its offer (#47).
    g_open_pending[event.player] = {next, Waiting(s), s.short_rest && !s.short_rest_over};
    g_sessions.erase(event.player);
  } else if (event.element == "ok") {
    void* creature = CreatureById(event.player);
    if (Waiting(s) || !creature || !Allowed(creature, s) || !Complete(s)) return;
    Commit(event.player);
    EndSession(event.player, "accepted");
    NuiClose(event.player, kWindow);
  } else if (event.element == "cancel") {
    EndSession(event.player, "cancelled");
    NuiClose(event.player, kWindow);
  }
}

// --- When it opens -----------------------------------------------------------------------------------------------

bool HasLongRestChange(void* stats) {
  for (const CasterSlot& c : CasterSlots(stats)) {
    if (rules::LongRestChange(c.row) != rules::ListChange::kNone ||
        rules::LongRestCantripChange(c.row) != rules::ListChange::kNone) {
      return true;
    }
  }
  return false;
}

int FirstLongRestSlot(void* stats) {
  for (const CasterSlot& c : CasterSlots(stats)) {
    if (rules::LongRestChange(c.row) != rules::ListChange::kNone) return c.slot;
  }
  return -1;
}

void RestBegun(void* creature) {
  if (IsPlayer(creature)) StripRitualAdept(creature, "a rest");  // #47 build 1b
  if (!IsPlayer(creature) || !HasLongRestChange(StatsOf(creature))) return;
  SetChangeOpen(creature, false);  // 0.75.2: an earlier rest's change ends - only this rest's end opens one
  const uint32_t id = IdOf(creature);
  auto found = g_sessions.find(id);
  if (found != g_sessions.end() && found->second.short_view) {  // #202: a Short Rest's view - reopened whole
    const int slot = found->second.caster.slot;
    g_sessions.erase(found);
    g_open_pending[id] = {slot, true};
    return;
  }
  if (found != g_sessions.end()) {  // open already: it waits for the rest's end now
    found->second.resting = true;
    found->second.rest_done = false;
    // #47: a Short Rest's offer is over - the Long Rest refills the slots.
    found->second.short_rest = false;
    found->second.recovery_rows.clear();
    found->second.recovery_picked.clear();
    if (found->second.tab == kTabRecovery) found->second.tab = kTabPrepared;
    Sync(id);
    return;
  }
  g_open_pending[id] = {FirstLongRestSlot(StatsOf(creature)), true};
}

void RestDone(void* stats) {
  void* creature = CreatureOf(stats);
  if (!creature || !IsPlayer(creature) || !HasLongRestChange(stats)) return;
  for (const CasterSlot& c : CasterSlots(stats)) SaveBase(creature, stats, c);
  SetChangeOpen(creature, true);
  const uint32_t id = IdOf(creature);
  auto found = g_sessions.find(id);
  if (found != g_sessions.end()) {
    found->second.rest_done = true;
    found->second.note = "The rest is complete.";
    LoadBase(creature, found->second.caster.slot, &found->second.base_cantrips, &found->second.base_prepared);
    Sync(id);
  } else {
    g_open_pending[id] = {FirstLongRestSlot(stats), false};  // a rest with no window at its start (ForceRest)
  }
  if (LogLine()) Log("prepare: 0x%08X rested - prepared spells can change in the rest's window", id);
}

// A creature that isn't a player character casts as in Part 1: every spell of its class at the levels it has slots
// for, where its list for that level is empty (a Cleric's, Druid's, Paladin's or Ranger's - NWN keeps no list - or
// a blueprint Wizard's, which has only memorised spells).
void FillCreatureLists(void* stats) {
  int added = 0;
  for (const CasterSlot& c : CasterSlots(stats)) {
    void* info = ClassInfoOf(stats, c.slot);
    const int top = TopLevel(c.row, c.level);
    for (int level = 0; level <= top; ++level) {
      if (level == 0 && rules::CantripsKnown2024(c.row, c.level) <= 0) continue;
      if (g_number_known(info, static_cast<uint8_t>(level)) != 0) continue;
      for (const SpellEntry& e : ClassSpells(c.row)) {
        if (e.level == level) g_add_known(info, static_cast<uint8_t>(level), static_cast<uint32_t>(e.id)), ++added;
      }
    }
  }
  if (added && LogLine()) {
    Log("prepare: 0x%08X (not a player character) knows every spell of its class it has slots for: %d added",
        ObjectIdOf(stats), added);
  }
}

// A player character's Wizard: its NWN spellbook (the known list's level 1+ spells) into a Spellbook item, once.
// Part 3b-2: the Spells page's picks (they land in the known list) into the Wizard's book, and its prepared list kept
// to its count - what was prepared first, then the picks (rules::TakeWizardPicks); `had_book` false: a new book.
void TakeWizardPicksFor(void* creature, void* stats, const CasterSlot& c, bool had_book) {
  const std::vector<int> book = had_book ? Book(creature) : std::vector<int>();
  const std::vector<int> known = KnownFrom(stats, c.slot, 1, 9);
  // #47 build 1d: a level-up page's picks past the regular places are Evocation Savant picks taken (a new book - NWN's
  // spellbook moved - has no picks).
  if (had_book) {
    TakeSavantPicks(creature, c.level, static_cast<int>(book.size()), NewBookSpells(known, book), "a level-up");
  }
  const rules::WizardLists lists =
      rules::TakeWizardPicks(book, known, rules::PreparedSpells2024(c.row, c.level));
  void* info = ClassInfoOf(stats, c.slot);
  int unprepared = 0;
  for (int id : known) {
    if (Contains(lists.prepared, id)) continue;
    const SpellEntry* e = EntryOf(c.row, id);
    if (e) g_remove_known(info, static_cast<uint8_t>(e->level), static_cast<uint32_t>(id)), ++unprepared;
  }
  if (!had_book || lists.book != book) WriteBook(creature, lists.book);
  if (LogLine() && (!had_book || lists.book != book || unprepared)) {
    Log("prepare: 0x%08X Wizard - spellbook %zu (%zu new), %zu prepared%s", IdOf(creature), lists.book.size(),
        lists.book.size() - book.size(), lists.prepared.size(), had_book ? "" : " - a new Spellbook item");
  }
}

// A player character's Wizard: its book found (or made from what it knows: NWN's spellbook, or the Spells page's
// picks at creation), and the page's picks of a level-up taken into it.
void MoveWizardBook(void* creature, void* stats) {
  for (const CasterSlot& c : CasterSlots(stats)) {
    if (c.row != kNwnClassWizard) continue;
    TakeWizardPicksFor(creature, stats, c, FindBook(creature));
    return;
  }
}

bool NeedsPreparing(void* stats) {
  for (const CasterSlot& c : CasterSlots(stats)) {
    const int cantrips = static_cast<int>(Known(stats, c.slot, 0).size());
    const int prepared = static_cast<int>(KnownFrom(stats, c.slot, 1, 9).size());
    if (prepared == 0 && rules::PreparedSpells2024(c.row, c.level) > 0) return true;
    if (cantrips > rules::CantripsKnown2024(c.row, c.level) + ClericExtraCantrips(stats, c.row) ||
        prepared > rules::PreparedSpells2024(c.row, c.level)) {
      return true;
    }
  }
  return false;
}

// A list with room (or over its count): a class's cantrips or prepared spells, a Wizard's spellbook.
bool HasEmptyPlaces(void* creature, void* stats) {
  for (const CasterSlot& c : CasterSlots(stats)) {
    const int cantrips = static_cast<int>(Known(stats, c.slot, 0).size());
    const int prepared = static_cast<int>(KnownFrom(stats, c.slot, 1, 9).size());
    if (cantrips != rules::CantripsKnown2024(c.row, c.level) + ClericExtraCantrips(stats, c.row)) return true;
    if (prepared != rules::PreparedSpells2024(c.row, c.level)) return true;
    // A Wizard's book: its regular places, and (#47 build 1d) the Evocation Savant picks owed.
    if (c.row == kNwnClassWizard) {
      const std::vector<int> book = Book(creature);
      if (rules::RegularBookRoom(c.level, SavantTaken(creature), static_cast<int>(book.size())) > 0 ||
          SavantOwedNow(creature, c.level, book) > 0) {
        return true;
      }
    }
  }
  return false;
}

std::map<uint32_t, int> g_levels;  // a player character's caster levels when last seen
uint32_t g_player_id = 0;          // the player character last seen (single player: the one)

int CasterLevels(void* stats) {
  int total = 0;
  for (const CasterSlot& c : CasterSlots(stats)) total += c.level * 16 + c.row;
  return total;
}

// The radial's Prepare Spells (with Turn Undead's class abilities; rules_quickbar.cpp also puts it on an empty
// quickbar slot, 0.75.3).
void GrantPrepareSpells(void* creature, void* stats) {
  if (engine::HasFeat(stats, rules::kFeatPrepareSpells)) return;
  const bool added = engine::AddFeat(stats, rules::kFeatPrepareSpells);
  if (LogLine()) Log("prepare: 0x%08X Prepare Spells (feat %d) %s", IdOf(creature), rules::kFeatPrepareSpells,
                    added ? "granted" : "REFUSED by the engine");
}

// A creature's lists looked at once (a local on it, so a loaded game's creatures are looked at again unless they were
// before it was saved): one that isn't a player character knows its class's spells; a player character gets the
// radial's Prepare Spells, a Wizard its Spellbook item, and the window when a list is empty or over its count.
void FirstSight(void* creature, void* stats) {
  engine::SetLocalInt(creature, kSeenVar, 1);
  if (!IsPlayer(creature)) {
    FillCreatureLists(stats);
    return;
  }
  if (CasterSlots(stats).empty()) return;
  GrantPrepareSpells(creature, stats);
  MoveWizardBook(creature, stats);
  if (NeedsPreparing(stats)) g_open_pending[IdOf(creature)] = {-1, false};
}

void Update(void* creature) {
  void* stats = StatsOf(creature);
  if (!stats) return;
  if (engine::GetLocalInt(creature, kSeenVar) == 0) FirstSight(creature, stats);
  if (!IsPlayer(creature)) return;
  const uint32_t id = IdOf(creature);
  g_player_id = id;
  RitualAdeptUpdate(creature, stats);  // #47 build 1b
  // A level-up: the new places are to fill.
  const int levels = CasterLevels(stats);
  auto known_levels = g_levels.find(id);
  if (known_levels == g_levels.end()) {
    g_levels[id] = levels;
  } else if (known_levels->second != levels) {
    known_levels->second = levels;
    if (!CasterSlots(stats).empty()) {
      GrantPrepareSpells(creature, stats);
      MoveWizardBook(creature, stats);
      // 3b-1 / 3b-2: NWN's Spells page fills the new places of a level-up (MoveWizardBook takes a Wizard's picks into
      // its book); the window opens for what's left (a page closed short).
      if (!g_sessions.count(id) && !g_open_pending.count(id) && HasEmptyPlaces(creature, stats)) {
        g_open_pending[id] = {-1, false};
      }
    }
  }
  auto pending = g_open_pending.find(id);
  if (pending != g_open_pending.end()) {
    const PendingOpen open = pending->second;
    g_open_pending.erase(pending);
    const bool resting = (Field<uint32_t>(creature, ee::kCreatureActivities) & ee::kActivityResting) != 0;
    if (!open.resting || resting) {
      Open(id, open.slot, open.resting, open.short_rest);
    } else if (!g_sessions.count(id)) {
      NuiClose(id, kWindow);  // #202's review: a Short Rest's window left for a rest that didn't begin - none dead
    }
    return;
  }
  auto found = g_sessions.find(id);
  if (found != g_sessions.end() && found->second.short_rest_over) {  // #47: a spell cast since the Short Rest
    g_sessions.erase(found);
    NuiClose(id, kWindow);
    TellPlayer(id, PlayerText("wizard.short_rest_over"));
    if (LogLine()) Log("prepare: 0x%08X cast a spell - the Short Rest's window closed, nothing changed", id);
    return;
  }
  if (found != g_sessions.end() && Waiting(found->second) &&
      !(Field<uint32_t>(creature, ee::kCreatureActivities) & ee::kActivityResting)) {
    g_sessions.erase(found);
    NuiClose(id, kWindow);
    TellPlayer(id, PlayerText("prepare_spells.the_rest_was_interrupted_your"));
    if (LogLine()) Log("prepare: 0x%08X the rest was interrupted - the window closed, no change", id);
  }
}

// The creatures that aren't player characters get their lists after a rest too (a henchman's level-up).
void RestDoneForCreatures(void* stats) {
  void* creature = CreatureOf(stats);
  if (creature && !IsPlayer(creature)) FillCreatureLists(stats);
}

// #47 build 1b: the level-up message (the server checks the new known lists against the class's counts): Ritual
// Adept's spells out first, and out again after should the message have put them back (the level-up page's lists
// held them). The next look puts them back.
using LevelUpMessageFn = int (*)(void* message, void* player, uint8_t minor);
using PlayerObjectFn = void* (*)(void* player);
constexpr const char* kPlayerGameObject = "?GetGameObject@CNWSPlayer@@QEAAPEAVCNWSObject@@XZ";
LevelUpMessageFn g_levelup_message = nullptr;
PlayerObjectFn g_player_object = nullptr;

int LevelUpMessage(void* message, void* player, uint8_t minor) {
  void* object = player && g_player_object ? g_player_object(player) : nullptr;
  void* creature = object ? CreatureById(IdOf(object)) : nullptr;
  if (!creature || !IsPlayer(creature)) return g_levelup_message(message, player, minor);
  const std::vector<int> adept = StripRitualAdept(creature, "a level-up");
  const int result = g_levelup_message(message, player, minor);
  void* stats = StatsOf(creature);
  const int slot = stats ? WizardSlotOf(stats) : -1;
  for (int spell : adept) {
    const SpellEntry* e = EntryOf(kNwnClassWizard, spell);
    if (e && slot >= 0 && Contains(KnownRaw(stats, slot, e->level), spell)) {
      g_remove_known(ClassInfoOf(stats, slot), static_cast<uint8_t>(e->level), static_cast<uint32_t>(spell));
      if (LogLine()) Log("prepare: 0x%08X Ritual Adept - spell %d back from the level-up, taken out", IdOf(creature), spell);
    }
  }
  return result;
}

// #47 build 1b (Q5 A): the clock `minutes` on (SetTime: an hour past midnight is the next day's).
void ClockOn(uint32_t id, int minutes) {
  char code[600];
  sprintf_s(code,
            "int per = FloatToInt(HoursToSeconds(1) * 1000.0); int add = per / 60 * %d;"
            " int ms = (GetTimeMinute() * 60 + GetTimeSecond()) * 1000 + GetTimeMillisecond() + add; int h = GetTimeHour();"
            " while (ms >= per) { ms -= per; h++; }"
            " while (h >= 24) h -= 24;"
            " DelayCommand(0.0, SetTime(h, ms / 60000, (ms / 1000) %% 60, ms %% 1000));",
            minutes);
  RunScriptChunk(code, id);
}

// A scroll a Wizard learns: into its book, not its prepared spells.
int LearnScroll(void* creature, uint32_t item) {
  void* stats = StatsOf(creature);
  if (!stats || !IsPlayer(creature)) return g_learn_scroll(creature, item);
  int slot = -1;
  for (const CasterSlot& c : CasterSlots(stats)) {
    if (c.row == kNwnClassWizard) slot = c.slot;
  }
  if (slot < 0) return g_learn_scroll(creature, item);
  // 0.75.5 (owner: "PR8. grease is already in the spellbook"): a spell already in the book - the engine checks only
  // the known (prepared) list and would use the scroll up - is refused, the scroll kept.
  char code[700];
  sprintf_s(code,
            "object i = StringToObject(\"%x\"); int s = -1; itemproperty p = GetFirstItemProperty(i);\n"
            "while (GetIsItemPropertyValid(p)) { if (GetItemPropertyType(p) == ITEM_PROPERTY_CAST_SPELL) { s = "
            "StringToInt(Get2DAString(\"iprp_spells\", \"SpellIndex\", GetItemPropertySubType(p))); break; } p = "
            "GetNextItemProperty(i); }\nSetLocalInt(OBJECT_SELF, \"nwn5e_scroll_spell\", s);",
            item);
  engine::SetLocalInt(creature, "nwn5e_scroll_spell", -1);  // not an earlier scroll's, should the script not run
  RunScriptChunk(code, IdOf(creature));
  const int scroll_spell = engine::GetLocalInt(creature, "nwn5e_scroll_spell");
  if (scroll_spell >= 0 && Contains(Book(creature), scroll_spell)) {
    const SpellEntry* e = EntryOf(kNwnClassWizard, scroll_spell);
    TellPlayer(IdOf(creature), PlayerText("prepare_spells.already_in_book",
                                          {{"spell", e ? e->name : PlayerText("prepare_spells.that_spell")}}));
    if (LogLine()) Log("prepare: 0x%08X scroll of spell %d refused - already in the Spellbook", IdOf(creature), scroll_spell);
    return 0;
  }
  // #47 build 1b (Q5 A): copying it costs 50 GP and 2 hours a spell level - a level 1+ Wizard spell of a level with
  // Wizard slots, out of a fight; refused (the scroll kept) otherwise.
  int copy_level = 0;
  const SpellEntry* copied = scroll_spell >= 0 ? EntryOf(kNwnClassWizard, scroll_spell) : nullptr;
  if (copied && WizardFeaturesFaithful()) {
    engine::SetLocalInt(creature, "n5_copy_fight", 0);
    engine::SetLocalInt(creature, "n5_copy_gold", 0);
    RunScriptChunk("SetLocalInt(OBJECT_SELF, \"n5_copy_gold\", GetGold(OBJECT_SELF));"
                   " SetLocalInt(OBJECT_SELF, \"n5_copy_fight\", GetIsInCombat() || GetIsObjectValid(GetNearestCreature("
                   "CREATURE_TYPE_REPUTATION, REPUTATION_TYPE_ENEMY, OBJECT_SELF, 1, CREATURE_TYPE_PERCEPTION, "
                   "PERCEPTION_SEEN)));",
                   IdOf(creature));
    int wizard_level = 0;
    for (const CasterSlot& c : CasterSlots(stats)) {
      if (c.slot == slot) wizard_level = c.level;
    }
    const int highest = rules::WizardHighestSlotLevel(wizard_level);
    const int gold = engine::GetLocalInt(creature, "n5_copy_gold");
    const rules::CopyCheck check =
        rules::CopyFromScroll(copied->level, highest, gold, engine::GetLocalInt(creature, "n5_copy_fight") != 0);
    const std::string level = std::to_string(copied->level);
    const std::string cost = std::to_string(rules::CopyGold(copied->level));
    const std::string hours = std::to_string(rules::CopyHours(copied->level));
    std::string refusal;
    switch (check) {
      case rules::CopyCheck::kCantrip:
        refusal = PlayerText("wizard.copy_cantrip", {{"spell", copied->name}});
        break;
      case rules::CopyCheck::kTooHigh:
        refusal = PlayerText("wizard.copy_too_high",
                             {{"spell", copied->name}, {"level", level}, {"highest", std::to_string(highest)}});
        break;
      case rules::CopyCheck::kInFight:
        refusal = PlayerText("wizard.copy_in_fight", {{"spell", copied->name}, {"hours", hours}});
        break;
      case rules::CopyCheck::kNoGold:
        refusal = PlayerText("wizard.copy_no_gold",
                             {{"spell", copied->name}, {"gold", cost}, {"have", std::to_string(gold)}});
        break;
      case rules::CopyCheck::kOk:
        copy_level = copied->level;
        break;
    }
    if (!refusal.empty()) {
      TellPlayer(IdOf(creature), refusal);
      if (LogLine()) {
        Log("prepare: 0x%08X scroll of spell %d refused - copying (level %d, %d GP, %d GP carried)", IdOf(creature),
            scroll_spell, copied->level, rules::CopyGold(copied->level), gold);
      }
      return 0;
    }
  }
  const std::vector<int> before = KnownFrom(stats, slot, 1, 9);
  const int result = g_learn_scroll(creature, item);
  std::vector<int> book = Book(creature);
  bool changed = false;
  for (int id : KnownFrom(stats, slot, 1, 9)) {
    if (Contains(before, id)) continue;
    const SpellEntry* e = EntryOf(kNwnClassWizard, id);
    if (e) g_remove_known(ClassInfoOf(stats, slot), static_cast<uint8_t>(e->level), static_cast<uint32_t>(id));
    if (!Contains(book, id)) book.push_back(id), changed = true;
    if (LogLine()) Log("prepare: 0x%08X learned spell %d from a scroll - into the Spellbook", IdOf(creature), id);
  }
  if (changed) WriteBook(creature, book);
  if (copy_level > 0 && changed && Contains(book, scroll_spell)) {  // #47 build 1b: the copy's gold and hours
    const int gold = rules::CopyGold(copy_level);
    const int hours = rules::CopyHours(copy_level);
    RunScriptChunk(("TakeGoldFromCreature(" + std::to_string(gold) + ", OBJECT_SELF, TRUE);").c_str(), IdOf(creature));
    ClockOn(IdOf(creature), hours * 60);
    TellPlayer(IdOf(creature), PlayerText("wizard.copied", {{"spell", copied->name},
                                                            {"gold", std::to_string(gold)},
                                                            {"hours", std::to_string(hours)}}));
    if (LogLine()) {
      Log("prepare: 0x%08X copied spell %d into the Spellbook - %d GP, %d hours", IdOf(creature), scroll_spell, gold,
          hours);
    }
  }
  return result;
}

void OpenScript(uint32_t self) {
  void* creature = CreatureById(self);
  if (!IsPlayer(creature)) return;
  if (g_sessions.count(self)) return;
  Open(self, -1, false);
}

std::vector<std::string> PrepareCommand(void* creature, const std::string&) {
  OpenScript(IdOf(creature));
  return {};
}

// #169: names joined for the player, in the lists' order.
std::string SpellNames(int row, const std::vector<int>& ids) {
  std::string names;
  for (int id : ids) {
    const SpellEntry* e = EntryOf(row, id);
    if (e) names += (names.empty() ? "" : ", ") + e->name;
  }
  return names;
}

std::string SkipWhy(const rules::ProfileSpellSkipped& skip) {
  switch (skip.why) {
    case rules::ProfileSpellSkip::kNotOnList: return PlayerText("prepare_spells.preset_not_on_list");
    case rules::ProfileSpellSkip::kTooHigh:
      return PlayerText("prepare_spells.preset_too_high", {{"level", std::to_string(skip.level)}});
    case rules::ProfileSpellSkip::kCantripsFull: return PlayerText("prepare_spells.preset_cantrips_full");
    case rules::ProfileSpellSkip::kPreparedFull: return PlayerText("prepare_spells.preset_prepared_full");
    case rules::ProfileSpellSkip::kBookFull: return PlayerText("prepare_spells.preset_book_full");
    case rules::ProfileSpellSkip::kNoSpellbook: return PlayerText("prepare_spells.preset_no_book");
    case rules::ProfileSpellSkip::kCantripInBook: return PlayerText("prepare_spells.preset_cantrip_in_book");
  }
  return {};
}

// #169: a !test profile's spells onto the emptied lists - as the window's Accept puts them (Commit), a Wizard's
// Spellbook written - and the window left shut: no open pending, the levels as seen (no level-up opening), the
// lists looked at (no first sight opening).
std::vector<std::string> SetProfileSpells(void* creature, void* stats, const std::vector<std::string>& spells,
                                          const std::vector<std::string>& spellbook, int savant) {
  const uint32_t id = IdOf(creature);
  const std::vector<CasterSlot> casters = CasterSlots(stats);
  std::vector<rules::ProfileCaster> classes;
  // #47 build 1d: the profile's Evocation Savant picks - room for them in its book, and those taken: the ones it says,
  // or (its review) the ones its book holds past the regular count (rules::ProfileSavantTaken).
  const bool savant_on = WizardFeaturesFaithful();
  int savant_taken = 0;
  for (const CasterSlot& c : casters) {
    rules::ProfileCaster p;
    p.top_level = TopLevel(c.row, c.level);
    p.cantrips = rules::CantripsKnown2024(c.row, c.level) + ClericExtraCantrips(stats, c.row);
    p.prepared = rules::PreparedSpells2024(c.row, c.level);
    const int savant_room = c.row == kNwnClassWizard && savant_on ? rules::ProfileSavantRoom(savant, c.level) : 0;
    p.book = c.row == kNwnClassWizard ? rules::SpellbookSpells2024(c.level) + savant_room : 0;
    for (const SpellEntry& e : ClassSpells(c.row)) p.list.push_back({e.id, e.level, e.name});
    classes.push_back(p);
  }
  std::vector<rules::ProfileSpellSkipped> skipped;
  const std::vector<rules::ProfileCasterLists> lists = rules::PickProfileSpells(classes, spells, spellbook, &skipped);
  std::vector<std::string> lines;
  for (size_t i = 0; i < casters.size() && i < lists.size(); ++i) {
    const CasterSlot& c = casters[i];
    void* info = ClassInfoOf(stats, c.slot);
    for (int spell : lists[i].cantrips) g_add_known(info, 0, static_cast<uint32_t>(spell));
    for (int spell : lists[i].prepared) {
      const SpellEntry* e = EntryOf(c.row, spell);
      if (e) g_add_known(info, static_cast<uint8_t>(e->level), static_cast<uint32_t>(spell));
    }
    if (c.row == kNwnClassWizard) {
      WriteBook(creature, lists[i].book);
      savant_taken =
          savant_on ? rules::ProfileSavantTaken(savant, c.level, static_cast<int>(lists[i].book.size())) : 0;
      SetRecord(creature, kSavantVar, savant_taken);  // #47 build 1d
      SetRecord(creature, kSavantHighVar, 0);         // a profile's picks taken count as level 2 or lower
    }
    std::string parts;
    if (!lists[i].cantrips.empty()) {
      parts += PlayerText("prepare_spells.preset_cantrips", {{"names", SpellNames(c.row, lists[i].cantrips)}});
    }
    if (!lists[i].prepared.empty()) {
      parts += (parts.empty() ? "" : "; ") +
               PlayerText("prepare_spells.preset_prepared", {{"names", SpellNames(c.row, lists[i].prepared)}});
    }
    if (c.row == kNwnClassWizard) {
      parts += (parts.empty() ? "" : "; ") +
               PlayerText("prepare_spells.preset_book", {{"count", std::to_string(lists[i].book.size())}});
    }
    lines.push_back("  " + PlayerText("prepare_spells.preset_lists", {{"class", ClassName(c.row)}, {"lists", parts}}));
    if (LogLine()) {
      Log("prepare: 0x%08X !test - %s %d set by the profile: cantrips %zu of %d, prepared %zu of %d%s", id,
          ClassName(c.row), c.level, lists[i].cantrips.size(), classes[i].cantrips, lists[i].prepared.size(),
          classes[i].prepared,
          c.row == kNwnClassWizard
              ? (", spellbook " + std::to_string(lists[i].book.size()) + " of " + std::to_string(classes[i].book) +
                 ", Evocation Savant picks taken " + std::to_string(savant_taken))
                    .c_str()
              : "");
    }
  }
  for (const rules::ProfileSpellSkipped& skip : skipped) {
    lines.push_back("  " + PlayerText("prepare_spells.preset_skipped", {{"name", skip.name}, {"why", SkipWhy(skip)}}));
    if (LogLine()) Log("prepare: 0x%08X !test - profile spell \"%s\" skipped (%d)", id, skip.name.c_str(),
                      static_cast<int>(skip.why));
  }
  g_open_pending.erase(id);
  g_levels[id] = CasterLevels(stats);
  engine::SetLocalInt(creature, kSeenVar, 1);
  GrantPrepareSpells(creature, stats);
  return lines;
}

}  // namespace

std::vector<int> PrepareSpellsPlayerBook() {
  void* creature = g_player_id ? CreatureById(g_player_id) : nullptr;
  return creature ? Book(creature) : std::vector<int>();
}

bool RitualAdeptSpell(void* creature, int class_slot, int spell) {
  if (!IsPlayer(creature)) return false;
  auto found = g_adept_now.find(IdOf(creature));
  return found != g_adept_now.end() && found->second.slot == class_slot &&
         Contains(found->second.spells, rules::RitualMasterRow(spell));
}

bool RitualAdeptPlayerSpell(int class_slot, int spell) {
  void* creature = g_player_id ? CreatureById(g_player_id) : nullptr;
  return RitualAdeptSpell(creature, class_slot, spell);
}

void PrepareSpellsNoteCast(void* creature) {
  if (!IsPlayer(creature)) return;
  auto found = g_sessions.find(IdOf(creature));
  if (found != g_sessions.end() && found->second.short_rest) found->second.short_rest_over = true;  // #47
  if (!ChangeOpen(creature)) return;
  SetChangeOpen(creature, false);
  if (LogLine()) Log("prepare: 0x%08X cast a spell - the Long Rest's change is closed", IdOf(creature));
}

PrepareSpellsSavant PrepareSpellsPlayerSavant(int wizard_level) {
  void* creature = g_player_id ? CreatureById(g_player_id) : nullptr;
  PrepareSpellsSavant savant;
  if (!creature || !g_installed) return savant;
  savant.taken = SavantTaken(creature);
  savant.high = SavantHigh(creature);
  savant.owed = SavantOwedNow(creature, wizard_level, Book(creature));
  return savant;
}

std::vector<std::string> PrepareSpellsReset(void* creature, const std::vector<std::string>& spells,
                                            const std::vector<std::string>& spellbook, int savant) {
  void* stats = StatsOf(creature);
  if (g_config.spellcasting != rules::RuleVariant::kFaithful || !g_number_known || !stats || !IsPlayer(creature)) {
    return {};
  }
  const uint32_t id = IdOf(creature);
  StripRitualAdept(creature, "!test");  // #47 build 1b: no record left for the rebuilt lists
  int removed = 0;
  bool wizard = false;
  for (const CasterSlot& c : CasterSlots(stats)) {
    wizard = wizard || c.row == kNwnClassWizard;
    void* info = ClassInfoOf(stats, c.slot);
    for (int level = 0; level <= 9; ++level) {
      for (int spell : Known(stats, c.slot, level)) {
        g_remove_known(info, static_cast<uint8_t>(level), static_cast<uint32_t>(spell));
        ++removed;
      }
    }
  }
  std::string code = "object b = GetItemPossessedBy(OBJECT_SELF, \"" + std::string(kBookTag) + "\");\n";
  code += wizard ? "" : "if (GetIsObjectValid(b)) { SetPlotFlag(b, FALSE); DestroyObject(b); }\n";
  code += "SetLocalString(OBJECT_SELF, \"" + std::string(kBookCopy) + "\", \"\");\n";
  RunScriptChunk(code.c_str(), id);
  // #47 build 1d: a new character's record - every Savant pick owed, should it be (or later become) a Wizard.
  SetRecord(creature, kSavantVar, 0);
  SetRecord(creature, kSavantHighVar, 0);
  if (wizard) WriteBook(creature, {});
  SetChangeOpen(creature, false);
  g_sessions.erase(id);
  if (CasterSlots(stats).empty()) return {};
  if (!spells.empty() || !spellbook.empty()) {  // #169
    if (LogLine()) Log("prepare: 0x%08X !test - lists emptied (%d spells), the profile's spells set", id, removed);
    return SetProfileSpells(creature, stats, spells, spellbook, savant);
  }
  g_open_pending[id] = {-1, false};
  if (LogLine()) Log("prepare: 0x%08X !test - lists emptied (%d spells), the window opens", id, removed);
  return {"  spells: cantrips and prepared spells empty" + std::string(wizard ? ", an empty Spellbook" : "") +
          " - the Prepare spells window opens"};
}

// #47 build 1a: a Wizard's Short Rest ended (rules_wizard.cpp) - its window opens on the next update, an open one
// replaced (a Long Rest's change still open stays open in it).
bool PrepareSpellsOpenShortRest(void* creature, int class_slot) {
  if (!g_installed || !IsPlayer(creature)) return false;
  const uint32_t id = IdOf(creature);
  g_sessions.erase(id);
  g_open_pending[id] = {class_slot, false, true};
  return true;
}

void PrepareSpellsKeepShut(void* creature) {
  if (g_config.spellcasting != rules::RuleVariant::kFaithful || !creature) return;
  const uint32_t id = IdOf(creature);
  // SRW-3 (owner, 2026-11-30: "this test only passes after a second short rest. on the first one spellbook, cantrips
  // and prepares sections show up"): the rebuild's rest leaves no Long Rest's change open either - with no window, it
  // would stay open until a spell is cast, and a Short Rest's window would show every tab (#202).
  SetChangeOpen(creature, false);
  if (g_open_pending.erase(id) && LogLine()) {
    Log("prepare: 0x%08X !test - the rebuild's rest opens no window (the profile set the spells)", id);
  }
}

void InstallPrepareSpells() {
  if (g_config.spellcasting != rules::RuleVariant::kFaithful) return;
  g_add_known = reinterpret_cast<AddKnownFn>(EngineExport(ee::kClassInfoAddKnownSpell));
  g_remove_known = reinterpret_cast<RemoveKnownFn>(EngineExport(ee::kClassInfoRemoveKnownSpell));
  g_get_known = reinterpret_cast<GetKnownFn>(EngineExport(ee::kClassInfoGetKnownSpell));
  g_number_known = reinterpret_cast<NumberKnownFn>(EngineExport(ee::kClassInfoGetNumberKnownSpells));
  g_get_spell = reinterpret_cast<GetSpellFn>(EngineExport(ee::kGetSpell));
  g_spell_level = reinterpret_cast<SpellLevelFn>(EngineExport(ee::kSpellGetLevel));
  g_spell_name = reinterpret_cast<SpellNameFn>(EngineExport(ee::kSpellGetNameText));
  g_free_text = reinterpret_cast<ExoStringFreeFn>(EngineExport(ee::kExoStringDestructor));
  if (!g_add_known || !g_remove_known || !g_get_known || !g_number_known || !g_get_spell || !g_spell_level ||
      !g_spell_name || !g_free_text) {
    Log("SKIP prepare: an engine function for the known lists is missing - no Prepare spells window");
    return;
  }
  const bool window = AddNuiWindow(kWindow, &OnEvent);
  const bool update = AddCreatureUpdateListener(&Update);
  g_installed = window && update;  // #47: the window can open (a Short Rest's)
  const bool rest = AddRestStartListener(&RestBegun) && AddRestListener(&RestDone) &&
                    AddRestListener(&RestDoneForCreatures);
  const bool scrolls = HookExport("CNWSCreature::LearnScroll (a Wizard's scroll into its Spellbook, #36)",
                                  ee::kCreatureLearnScroll, reinterpret_cast<void*>(&LearnScroll),
                                  reinterpret_cast<void**>(&g_learn_scroll));
  // #47 build 1b: Ritual Adept's spells out of the known list as a level-up's message is checked.
  g_player_object = reinterpret_cast<PlayerObjectFn>(EngineExport(kPlayerGameObject));
  g_levelup_hooked = g_player_object &&
                       HookExport("CNWSMessage::HandlePlayerToServerLevelUpMessage (Ritual Adept's spells out, #47)",
                                  ee::kHandleLevelUpMessage, reinterpret_cast<void*>(&LevelUpMessage),
                                  reinterpret_cast<void**>(&g_levelup_message));
  RegisterRecords({kSavantVar, kSavantHighVar});  // #47 build 1d; 0.100.2's second count
  AddScriptHandler("n5_prepspl", &OpenScript);
  AddChatCommand("!prepare", &PrepareCommand);
  Log("prepare: the Prepare spells window (radial Prepare Spells, !prepare; opens as a rest begins, Accept at its end); "
      "a Wizard's Spellbook item; other creatures know their class's spells (#36 Part 3a)%s",
      window && update && rest && scrolls ? "" : " - SOME hooks missing");
  Log("prepare: #47 build 1b - Ritual Adept (a Wizard's unprepared book Rituals in the radial out of combat, cast only "
      "as a Ritual) and copying a scroll (50 GP and 2 hours a level)%s",
      g_levelup_hooked ? "" : " - the level-up hook MISSING: Ritual Adept's spells stay out of the radial");
}
