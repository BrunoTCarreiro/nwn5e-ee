// Decisions CM9 / CM10: the frame for the 2024 class features (port of 1.69's
// rules_features.cpp; docs/EE-PORT.md E4c) — `!features` lists a character's
// features by class level with what nwn5e does with each
// (rules::ClassFeatures2024), and its SRD subclass, granted at class level 3
// (the prestige classes are off in faithful: rules_progression.cpp). The
// features themselves are built class by class, each from its brief
// (rules_fighter.cpp).
//
// Granted features (Fighter F2 Second Wind, ...): the feats a character's 2024
// class levels give (rules::GrantedFeats2024) are added by nwn5e — so a
// character made before gets them too — and recorded on the character
// (nwn5e_granted_feats: a bit per rules::GrantableFeats2024 entry); NWN mode
// and off remove what was recorded. EE's AddFeat gives a feat with uses per
// day its full uses; the next player update shows the change.
//
// X1 (owner, 2026-10-24: "remove them completely, we don't need to keep NWN
// compatibility"): in faithful the NWN class feats with no 2024 counterpart
// (rules::NwnOnlyClassFeats: the Barbarian's, the Rogue's and the Monk's) are
// taken off characters by the same sync - the classes' feat tables served in
// faithful no longer grant them. The Monk's general feats (Cleave, Improved
// Unarmed Strike, the epic Improved Stunning Fist: rules::NwnOnlyMonkFeats)
// only from characters with Monk levels - others may have picked them. #47 1c: the Wizard's Scribe Scroll and Summon
// Familiar (rules::NwnOnlyWizardFeats) only from characters with Wizard levels, Summon Familiar kept with Sorcerer
// levels (NWN's Sorcerer, #46).

#include <windows.h>

#include <stdint.h>

#include <algorithm>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "chat.h"
#include "config.h"
#include "creature.h"
#include "creature_update.h"
#include "ee_layout.h"
#include "engine.h"
#include "hooks.h"
#include "log.h"
#include "records.h"
#include "player_text.h"
#include "rules/class_features.h"
#include "rules/nwn_conversion.h"
#include "rules/wizard.h"

namespace {

using FeatFn = void (*)(void* stats, uint16_t feat);

FeatFn g_add_feat = nullptr;
FeatFn g_remove_feat = nullptr;

constexpr const char* kVarGranted = "nwn5e_granted_feats";
constexpr DWORD kSyncEveryMs = 2000;
std::unordered_map<uint32_t, DWORD> g_last_sync;  // by creature id

const char* ClassName(rules::CharacterClass c) {
  static const char* const kNames[] = {"Barbarian", "Bard",   "Cleric", "Druid",    "Fighter", "Monk",
                                       "Paladin",   "Ranger", "Rogue",  "Sorcerer", "Warlock", "Wizard"};
  return kNames[static_cast<int>(c)];
}

// !features
std::vector<std::string> FeaturesCommand(void* creature, const std::string& /*args*/) {
  if (g_config.class_features != rules::RuleVariant::kFaithful) {
    return {PlayerText("features.features_shows_the_2024_class")};
  }
  void* stats = StatsOf(creature);
  if (!stats) return {PlayerText("features.no_character")};
  std::vector<std::string> lines;
  for (const rules::ClassLevels& c : rules::GroupClassLevels(ReadClassSlots(stats))) {
    const int level = c.levels < 20 ? c.levels : 20;
    lines.push_back(PlayerText(level < rules::kSubclassLevel ? "features.class_head_at_3" : "features.class_head",
                               {{"class", ClassName(c.character_class)}, {"level", std::to_string(level)},
                                {"subclass", rules::Subclass2024(c.character_class)}}));
    if (!rules::HasFeatureList(c.character_class)) {
      lines.push_back("  its 2024 features come with its own brief (Phase 3, one class at a time).");
      continue;
    }
    for (const rules::ClassFeature& f : rules::ClassFeatures2024(c.character_class, level)) {
      lines.push_back("  " + std::to_string(f.level) + " " + f.name + (f.subclass ? " (subclass)" : "") + " - " +
                      f.status);
    }
  }
  if (lines.empty()) lines.push_back(PlayerText("features.no_2024_class"));
  return lines;
}

// X1: the NWN-only class feats off a character (faithful).
void RemoveNwnOnlyFeats(void* stats, const CreatureFacts& facts, uint32_t id) {
  std::vector<std::string> names;
  std::vector<int> feats = rules::NwnOnlyClassFeats();
  if (ClassLevel2024(stats, rules::CharacterClass::kMonk) > 0) {
    feats.insert(feats.end(), rules::NwnOnlyMonkFeats().begin(), rules::NwnOnlyMonkFeats().end());
  }
  if (ClassLevel2024(stats, rules::CharacterClass::kWizard) > 0) {  // #47 1c
    const std::vector<int> wizard =
        rules::NwnOnlyWizardFeats(ClassLevel2024(stats, rules::CharacterClass::kSorcerer) > 0);
    feats.insert(feats.end(), wizard.begin(), wizard.end());
  }
  for (int feat : feats) {
    if (!engine::HasFeat(stats, feat)) continue;
    g_remove_feat(stats, static_cast<uint16_t>(feat));
    Log("features: %s 0x%08X removed NWN feat %d (no 2024 counterpart, X1)", KindOf(facts), id, feat);
    const std::string name = rules::NwnOnlyClassFeatName(feat);
    if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
  }
  if (!names.empty() && facts.is_player) {
    std::string what;
    for (size_t i = 0; i < names.size(); ++i) {
      what += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
    }
    TellPlayer(id, PlayerText(names.size() == 1 ? "features.not_2024_one" : "features.not_2024_many",
                              {{"what", what}}));
  }
}

// #47 1c (Q4 A): a specialist Wizard a generalist in faithful (school 0: no opposition school, no extra slot), its
// school kept in a record for NWN mode (rules::WizardSchoolSync). Every sync: a level-up's message may store the
// client's school again (CNWSCreatureStats::LevelUp).
using GetSchoolFn = uint8_t (*)(void* stats, uint8_t slot);
using SetSchoolFn = void (*)(void* stats, uint8_t slot, uint8_t school);
GetSchoolFn g_get_school = nullptr;
SetSchoolFn g_set_school = nullptr;
constexpr const char* kVarSchool = "nwn5e_wizard_school";  // the school + 1 (0: none)
constexpr int kNwnClassWizard = 10;
constexpr const char* kSchoolNames[] = {"General",     "Abjuration", "Conjuration", "Divination",   "Enchantment",
                                        "Evocation",   "Illusion",   "Necromancy",  "Transmutation"};

const char* SchoolName(int school) { return school >= 0 && school <= 8 ? kSchoolNames[school] : "an unknown school"; }

void SyncWizardSchool(void* creature, void* stats, const CreatureFacts& facts, uint32_t id, bool faithful) {
  if (!g_get_school || !g_set_school) return;
  const std::vector<rules::NwnClassSlot> slots = ReadClassSlots(stats);
  for (size_t slot = 0; slot < slots.size(); ++slot) {
    if (slots[slot].nwn_class_id != kNwnClassWizard) continue;
    const int school = g_get_school(stats, static_cast<uint8_t>(slot));
    const int record = engine::GetLocalInt(creature, kVarSchool);
    const rules::SchoolSync wanted = rules::WizardSchoolSync(faithful, school, record);
    if (wanted.school != school) {
      g_set_school(stats, static_cast<uint8_t>(slot), static_cast<uint8_t>(wanted.school));
      Log(faithful ? "features: %s 0x%08X Wizard - a specialist (%s) made a generalist (no opposition school, #47 1c)"
                   : "features: %s 0x%08X Wizard - its school (%s) back (NWN mode)",
          KindOf(facts), id, SchoolName(faithful ? school : wanted.school));
    }
    if (wanted.record != record) SetRecord(creature, kVarSchool, wanted.record);
    return;  // one Wizard slot
  }
}

std::set<uint64_t> g_given_back;  // (creature id, feat) logged once

void FeaturesCreatureUpdate(void* creature) {
  const uint32_t id = Field<uint32_t>(creature, ee::kObjectId);
  if (id == ee::kObjectInvalid) return;
  const DWORD now = GetTickCount();
  auto last = g_last_sync.find(id);
  if (last != g_last_sync.end() && now - last->second < kSyncEveryMs) return;
  g_last_sync[id] = now;
  void* stats = StatsOf(creature);
  if (!stats || !engine::AreaOf(creature)) return;
  const CreatureFacts facts = ReadCreatureFacts(stats);
  if (!facts.character || !facts.plausible) return;
  if (facts.is_player) EnsureRecords(creature);  // C6
  const bool faithful = g_config.class_features == rules::RuleVariant::kFaithful;
  const int recorded = engine::GetLocalInt(creature, kVarGranted);
  if (faithful) RemoveNwnOnlyFeats(stats, facts, id);
  SyncWizardSchool(creature, stats, facts, id, faithful);  // #47 1c
  if (!faithful && !recorded) return;  // nothing to take back
  std::vector<int> wanted =
      faithful ? rules::GrantedFeats2024(rules::GroupClassLevels(ReadClassSlots(stats))) : std::vector<int>();
  if (faithful && facts.is_player) {  // G1: the Shove (players only - the AI of others would use it far more)
    for (int feat : rules::FeatsEveryoneHas2024(g_config.knockdown == rules::RuleVariant::kFaithful,
                                                g_config.actions == rules::RuleVariant::kFaithful)) {
      wanted.push_back(feat);
    }
  }
  int now_recorded = recorded;
  const std::vector<int>& grantable = rules::GrantableFeats2024();
  for (size_t i = 0; i < grantable.size() && i < 31; ++i) {
    const int feat = grantable[i];
    const bool want = std::find(wanted.begin(), wanted.end(), feat) != wanted.end();
    const bool had = (recorded >> i) & 1;
    if (want && !had) {
      if (!engine::HasFeat(stats, feat)) {
        g_add_feat(stats, static_cast<uint16_t>(feat));
      } else if (rules::GrantedOnlyWhenMissing(feat)) {
        continue;  // the character's own (taken): not nwn5e's to take back
      }
      now_recorded |= 1 << i;
      Log("features: %s 0x%08X granted feat %d", KindOf(facts), id, feat);
    } else if (want && had && !engine::HasFeat(stats, feat)) {
      // 0.58.1: granted before, now gone - a level loss (!test's reset to level 1) or a swapped class took it
      // (Shove, Shove: push, Grapple): given back, the record unchanged.
      g_add_feat(stats, static_cast<uint16_t>(feat));
      if (g_given_back.insert((static_cast<uint64_t>(id) << 16) | static_cast<uint64_t>(feat)).second) {
        Log("features: %s 0x%08X feat %d given back (granted, then lost)", KindOf(facts), id, feat);
      }
    } else if (!want && had) {
      if (engine::HasFeat(stats, feat)) g_remove_feat(stats, static_cast<uint16_t>(feat));
      now_recorded &= ~(1 << i);
      Log("features: %s 0x%08X removed feat %d", KindOf(facts), id, feat);
    }
  }
  if (now_recorded != recorded) SetRecord(creature, kVarGranted, now_recorded);
}

}  // namespace

// !test's rebuild (#47 1c): the Wizard slot's school set - the profile's `school`, a specialist as a character saved
// before nwn5e, or 0 - and the record cleared, so the next sync keeps a specialist's school for NWN mode.
std::string SetWizardSchoolForTest(void* creature, void* stats, int school) {
  if (!g_set_school) return "  school: skipped - no SetSchool export";
  const std::vector<rules::NwnClassSlot> slots = ReadClassSlots(stats);
  for (size_t slot = 0; slot < slots.size(); ++slot) {
    if (slots[slot].nwn_class_id != kNwnClassWizard) continue;
    g_set_school(stats, static_cast<uint8_t>(slot), static_cast<uint8_t>(school));
    SetRecord(creature, kVarSchool, 0);
    if (school > 0) Log("features: !test - the Wizard a specialist (%s)", SchoolName(school));
    return std::string("  school: ") + SchoolName(school) + " (a specialist, as saved before nwn5e)";
  }
  return "  school: skipped - no Wizard levels";
}

// Every mode: NWN mode and off take back the feats faithful granted.
void InstallFeatureRules() {
  AddChatCommand("!features", &FeaturesCommand);
  g_add_feat = reinterpret_cast<FeatFn>(EngineExport(ee::kAddFeat));
  g_remove_feat = reinterpret_cast<FeatFn>(EngineExport(ee::kRemoveFeat));
  if (!g_add_feat || !g_remove_feat) {
    Log("SKIP features: granted class feats - no AddFeat / RemoveFeat export");
    return;
  }
  RegisterRecords({kVarGranted, kVarSchool});
  g_get_school = reinterpret_cast<GetSchoolFn>(EngineExport(ee::kStatsGetSchool));
  g_set_school = reinterpret_cast<SetSchoolFn>(EngineExport(ee::kStatsSetSchool));
  Log("features: Wizard specialists %s (#47 1c)",
      !g_get_school || !g_set_school ? "SKIPPED - no GetSchool / SetSchool export"
      : g_config.class_features == rules::RuleVariant::kFaithful ? "made generalists (faithful)"
                                                                 : "keep their school (NWN mode gives a kept one back)");
  AddCreatureUpdateListener(&FeaturesCreatureUpdate);
}
