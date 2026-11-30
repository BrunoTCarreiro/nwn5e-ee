#include "rules/test_profile.h"

#include <ctype.h>
#include <stdlib.h>

#include <sstream>

namespace rules {

namespace {

std::string Trim(const std::string& text) {
  const size_t first = text.find_first_not_of(" \t\r");
  if (first == std::string::npos) return "";
  return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

std::string Lower(std::string text) {
  for (char& c : text) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
  return text;
}

std::vector<std::string> SplitCommas(const std::string& text) {
  std::vector<std::string> parts;
  std::string part;
  std::istringstream in(text);
  while (std::getline(in, part, ',')) {
    part = Trim(part);
    if (!part.empty()) parts.push_back(part);
  }
  return parts;
}

int RaceFromName(const std::string& name) {
  static const char* const kRaces[] = {"dwarf", "elf", "gnome", "halfling", "half-elf", "half-orc", "human"};
  for (int i = 0; i < 7; ++i) {
    if (name == kRaces[i]) return i;
  }
  if (name == "halfelf") return 4;
  if (name == "halforc" || name == "orc") return 5;
  return -1;
}

int ClassFromName(const std::string& name) {
  static const char* const kClasses[] = {"barbarian", "bard",    "cleric", "druid",    "fighter", "monk",
                                         "paladin",   "ranger",  "rogue",  "sorcerer", "wizard"};
  for (int i = 0; i < 11; ++i) {
    if (name == kClasses[i]) return i;
  }
  return -1;
}

bool ParseItem(const std::string& text, TestItem* item) {
  std::istringstream in(text);
  std::string word;
  if (!(in >> word)) return false;
  item->blueprint = Lower(word);
  if (item->blueprint.size() > 16) return false;
  for (char c : item->blueprint) {
    if (!isalnum(static_cast<unsigned char>(c)) && c != '_') return false;
  }
  while (in >> word) {
    word = Lower(word);
    if (word == "equip") {
      item->equip = true;
    } else if (word == "offhand") {
      item->equip = item->offhand = true;
    } else if (word.size() > 1 && word[0] == 'x' && isdigit(static_cast<unsigned char>(word[1]))) {
      item->stack = atoi(word.c_str() + 1);
      if (item->stack < 1 || item->stack > 99) return false;
    } else {
      return false;
    }
  }
  return true;
}

// "<switch>=<value>", a switch a profile may set and a value in its range.
bool ParseSwitch(const std::string& text, TestSwitch* test_switch) {
  const size_t equals = text.find('=');
  if (equals == std::string::npos) return false;
  test_switch->name = Lower(Trim(text.substr(0, equals)));
  const std::string number = Trim(text.substr(equals + 1));
  if (number.empty() || number.size() > 6) return false;
  for (char c : number) {
    if (!isdigit(static_cast<unsigned char>(c))) return false;
  }
  test_switch->value = atoi(number.c_str());
  int low = 0, high = 0;
  return TestSwitchRange(test_switch->name, &low, &high) && test_switch->value >= low && test_switch->value <= high;
}

}  // namespace

bool IsTestProfileName(const std::string& name) {
  if (name.empty() || name.size() > 32) return false;
  for (char c : name) {
    if (!isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_') return false;
  }
  return true;
}

bool TestProfileBuildsCharacter(const TestProfile& profile) {
  return profile.swap_class >= 0 || profile.nwn_class >= 0 || !profile.levels.empty();
}

bool TestProfileEmptiesInventory(const TestProfile& profile) {
  return TestProfileBuildsCharacter(profile) || !profile.items.empty();
}

bool TestSwitchRange(const std::string& name, int* low, int* high) {
  struct Range {
    const char* name;
    int low, high;
  };
  static const Range kRanges[] = {{"attack_trace", 0, 1},
                                  {"attacks_per_round", 0, 6},
                                  {"clock_x", 0, 2000},
                                  {"clock_y", 0, 2000},
                                  {"creature_hp_multiplier", 0, 100},
                                  {"creature_min_hp", 0, 30000},
                                  {"flask_patches", 0, 1},
                                  {"free_material_components", 0, 1},  // #39 level 3 build 2: Revivify's diamond
                                  {"push_slide_delay_ms", 0, 500},
                                  {"push_slide_ms", 100, 1500},
                                  {"rest_clock", 0, 1},
                                  {"shove_slide_ms", 100, 1500}};
  for (const Range& range : kRanges) {
    if (name == range.name) {
      *low = range.low;
      *high = range.high;
      return true;
    }
  }
  return false;
}

bool ParseSkillCheckArgs(const std::string& text, Skill2024* skill, int* dc) {
  const std::string trimmed = Trim(text);
  const size_t space = trimmed.find_last_of(" \t");
  if (space == std::string::npos) return false;
  const std::string number = trimmed.substr(space + 1);
  if (number.empty() || number.size() > 2 || number.find_first_not_of("0123456789") != std::string::npos) {
    return false;
  }
  const int value = atoi(number.c_str());
  if (value < 1 || value > 60) return false;
  const std::optional<Skill2024> parsed = ParseSkill2024(Trim(trimmed.substr(0, space)));
  if (!parsed || IsTool(*parsed)) return false;
  *skill = *parsed;
  *dc = value;
  return true;
}

bool ParseClockHours(const std::string& text, int* hours) {
  std::istringstream words(text);
  std::string word, extra;
  if (!(words >> word)) {
    *hours = 0;
    return true;
  }
  if (words >> extra) return false;
  if (word[0] == '+') word.erase(0, 1);
  if (word.empty() || word.size() > 2 || word.find_first_not_of("0123456789") != std::string::npos) return false;
  const int value = atoi(word.c_str());
  if (value < 1 || value > kTestClockMaxHours) return false;
  *hours = value;
  return true;
}

bool ParseGoldAmount(const std::string& text, int* gold) {
  std::istringstream words(text);
  std::string word, extra;
  if (!(words >> word)) {
    *gold = -1;
    return true;
  }
  if (words >> extra) return false;
  if (word.size() > 7 || word.find_first_not_of("0123456789") != std::string::npos) return false;
  const int value = atoi(word.c_str());
  if (value > kTestGoldMax) return false;
  *gold = value;
  return true;
}

std::string CastMarkTag(const std::string& text) {
  std::istringstream words(Lower(text));
  std::string word, extra;
  if (!(words >> word) || (words >> extra)) return "";
  if (word.size() > kCastMarkNameMax) return "";
  for (char c : word) {
    if (!isalnum(static_cast<unsigned char>(c)) && c != '_') return "";
  }
  return kCastMarkPrefix + word;
}

bool ParseSpawnOptions(const std::string& text, SpawnOptions* options) {
  SpawnOptions read;
  std::istringstream words(Lower(text));
  std::string word;
  while (words >> word) {
    if (word == "ally") {
      read.ally = true;
    } else if (word == "neutral") {
      read.neutral = true;
    } else if (word == "dr") {
      read.reduction = true;
    } else if (word == "away") {
      read.away = true;
    } else if (word == "counter") {
      read.counter = true;
    } else if (word == "corpse") {
      read.corpse = true;
    } else if (word == "loot") {
      read.loot = true;
    } else if (word == "dies") {
      read.dies = true;
    } else if (word == "gone") {
      read.gone = true;
    } else {
      return false;
    }
  }
  if (read.ally) read.neutral = false;
  *options = read;
  return true;
}

int SpawnTurnDegrees(const SpawnOptions& options) { return options.away ? 0 : 180; }

bool ParseFearArgs(const std::string& text, bool* charm, int* seconds) {
  bool want_charm = false;
  int want_seconds = 0;
  std::istringstream words(Lower(text));
  std::string word;
  while (words >> word) {
    if (word == "charm") {
      want_charm = true;
    } else if (word == "fear") {
      want_charm = false;
    } else if (word.size() <= 3 && word.find_first_not_of("0123456789") == std::string::npos) {
      if (want_seconds != 0) return false;  // one time only
      want_seconds = atoi(word.c_str());
      if (want_seconds < 1 || want_seconds > kTestFearMaxSeconds) return false;
    } else {
      return false;
    }
  }
  *charm = want_charm;
  *seconds = want_seconds != 0 ? want_seconds : kTestFearSeconds;
  return true;
}

TestProfile ParseTestProfile(const std::string& text) {
  TestProfile profile;
  std::istringstream in(text);
  std::string line;
  int number = 0;
  while (std::getline(in, line)) {
    ++number;
    const size_t comment = line.find('#');
    if (comment != std::string::npos) line = line.substr(0, comment);
    line = Trim(line);
    if (line.empty()) continue;
    const size_t equals = line.find('=');
    if (equals == std::string::npos) {
      profile.errors.push_back("line " + std::to_string(number) + ": no '='");
      continue;
    }
    const std::string key = Lower(Trim(line.substr(0, equals)));
    const std::string value = Trim(line.substr(equals + 1));
    const std::string where = "line " + std::to_string(number) + " (" + key + "): ";
    if (key == "name") {
      profile.name = value;
    } else if (key == "species") {
      profile.race = RaceFromName(Lower(value));
      if (profile.race < 0) profile.errors.push_back(where + "unknown species \"" + value + "\"");
    } else if (key == "class") {
      profile.nwn_class = ClassFromName(Lower(value));
      if (profile.nwn_class < 0) profile.errors.push_back(where + "unknown class \"" + value + "\"");
    } else if (key == "swap_class") {
      profile.swap_class = ClassFromName(Lower(value));
      if (profile.swap_class < 0) profile.errors.push_back(where + "unknown class \"" + value + "\"");
    } else if (key == "xp") {
      profile.xp = atoi(value.c_str());
      if (profile.xp < 1 || profile.xp > 10000000) profile.errors.push_back(where + "xp is 1..10000000");
    } else if (key == "level") {
      profile.level = atoi(value.c_str());
      if (profile.level < 1 || profile.level > 20) profile.errors.push_back(where + "a level is 1..20");
    } else if (key == "abilities") {
      std::istringstream scores(value);
      int count = 0, score = 0;
      while (count < 6 && scores >> score) profile.abilities[count++] = score;
      profile.has_abilities = count == 6;
      for (int i = 0; i < count; ++i) {
        if (profile.abilities[i] < 3 || profile.abilities[i] > 30) profile.has_abilities = false;
      }
      if (!profile.has_abilities) profile.errors.push_back(where + "six scores 3..30, Str Dex Con Int Wis Cha");
    } else if (key == "savant") {  // #47 1d
      profile.savant = value.size() == 1 && value[0] >= '0' && value[0] <= '9' ? value[0] - '0' : -1;
      if (profile.savant < 0) profile.errors.push_back(where + "savant is 0..9 (the Evocation Savant picks taken)");
    } else if (key == "school") {  // #47 1c
      static const char* const kSchools[] = {"abjuration", "conjuration", "divination", "enchantment",
                                             "evocation",  "illusion",    "necromancy", "transmutation"};
      profile.school = -1;
      for (int i = 0; i < 8; ++i) {
        if (Lower(value) == kSchools[i]) profile.school = i + 1;
      }
      if (profile.school < 0) profile.errors.push_back(where + "unknown school \"" + value + "\"");
    } else if (key == "feats") {
      for (const std::string& feat : SplitCommas(value)) profile.feats.push_back(feat);
    } else if (key == "items") {
      for (const std::string& part : SplitCommas(value)) {
        TestItem item;
        if (ParseItem(part, &item)) {
          profile.items.push_back(item);
        } else {
          profile.errors.push_back(where + "\"" + part + "\" is not \"<blueprint> [xN] [equip] [offhand]\"");
        }
      }
    } else if (key == "levels") {
      for (const std::string& part : SplitCommas(value)) {
        std::istringstream words(part);
        std::string class_name, extra;
        TestLevels levels;
        if (words >> class_name >> levels.level && !(words >> extra)) levels.nwn_class = ClassFromName(Lower(class_name));
        if (levels.nwn_class >= 0 && levels.level >= 1 && levels.level <= 20) {
          profile.levels.push_back(levels);
        } else {
          profile.errors.push_back(where + "\"" + part + "\" is not \"<class> <level 1..20>\"");
        }
      }
    } else if (key == "switches") {
      for (const std::string& part : SplitCommas(value)) {
        TestSwitch test_switch;
        if (ParseSwitch(part, &test_switch)) {
          profile.switches.push_back(test_switch);
        } else {
          profile.errors.push_back(where + "\"" + part +
                                   "\": a profile sets attack_trace, attacks_per_round, creature_hp_multiplier, "
                                   "creature_min_hp or rest_clock, each with a value in its range");
        }
      }
    } else if (key == "note") {
      if (!value.empty()) profile.notes.push_back(value);
    } else if (key == "spells" || key == "spellbook") {  // #169
      for (const std::string& part : SplitCommas(value)) {
        if (SpellNameKey(part).empty()) {
          profile.errors.push_back(where + "\"" + part + "\" is not a spell's name");
        } else {
          (key == "spells" ? profile.spells : profile.spellbook).push_back(part);
        }
      }
    } else {
      profile.errors.push_back(where + "unknown key");
    }
  }
  if (profile.level > 0 && profile.nwn_class < 0) profile.errors.push_back("a level needs a class");
  if ((!profile.spells.empty() || !profile.spellbook.empty()) && !TestProfileBuildsCharacter(profile)) {
    profile.errors.push_back("spells need a built character (swap_class, class or levels)");
  }
  return profile;
}

std::string SpellNameKey(const std::string& name) {
  std::string key;
  for (char c : name) {
    if (isalnum(static_cast<unsigned char>(c))) key += static_cast<char>(tolower(static_cast<unsigned char>(c)));
  }
  return key;
}

namespace {

bool Holds(const std::vector<int>& ids, int id) {
  for (int held : ids) {
    if (held == id) return true;
  }
  return false;
}

const ProfileListSpell* OnList(const ProfileCaster& caster, const std::string& key) {
  for (const ProfileListSpell& entry : caster.list) {
    if (SpellNameKey(entry.name) == key) return &entry;
  }
  return nullptr;
}

// A `spells` name into one caster's lists: true placed (or there already), else `why` says what stopped it.
bool PlaceSpell(const ProfileCaster& caster, const ProfileListSpell& entry, ProfileCasterLists* lists,
                ProfileSpellSkip* why) {
  if (entry.level == 0) {
    if (Holds(lists->cantrips, entry.id)) return true;
    if (static_cast<int>(lists->cantrips.size()) >= caster.cantrips) {
      *why = ProfileSpellSkip::kCantripsFull;
      return false;
    }
    lists->cantrips.push_back(entry.id);
    return true;
  }
  if (Holds(lists->prepared, entry.id)) return true;
  if (entry.level > caster.top_level) {
    *why = ProfileSpellSkip::kTooHigh;
    return false;
  }
  if (static_cast<int>(lists->prepared.size()) >= caster.prepared) {
    *why = ProfileSpellSkip::kPreparedFull;
    return false;
  }
  const bool to_book = caster.book > 0 && !Holds(lists->book, entry.id);
  if (to_book && static_cast<int>(lists->book.size()) >= caster.book) {
    *why = ProfileSpellSkip::kBookFull;
    return false;
  }
  lists->prepared.push_back(entry.id);
  if (to_book) lists->book.push_back(entry.id);
  return true;
}

// A `spellbook` name into one caster's Spellbook.
bool PlaceInBook(const ProfileCaster& caster, const ProfileListSpell& entry, ProfileCasterLists* lists,
                 ProfileSpellSkip* why) {
  if (entry.level == 0) {
    *why = ProfileSpellSkip::kCantripInBook;
    return false;
  }
  if (Holds(lists->book, entry.id)) return true;
  if (entry.level > caster.top_level) {
    *why = ProfileSpellSkip::kTooHigh;
    return false;
  }
  if (static_cast<int>(lists->book.size()) >= caster.book) {
    *why = ProfileSpellSkip::kBookFull;
    return false;
  }
  lists->book.push_back(entry.id);
  return true;
}

}  // namespace

std::vector<ProfileCasterLists> PickProfileSpells(const std::vector<ProfileCaster>& casters,
                                                  const std::vector<std::string>& spells,
                                                  const std::vector<std::string>& spellbook,
                                                  std::vector<ProfileSpellSkipped>* skipped) {
  std::vector<ProfileCasterLists> lists(casters.size());
  for (int pass = 0; pass < 2; ++pass) {
    const bool book_pass = pass == 1;
    for (const std::string& name : book_pass ? spellbook : spells) {
      const std::string key = SpellNameKey(name);
      bool placed = false, found = false, any_book = false;
      ProfileSpellSkipped first{name, book_pass ? ProfileSpellSkip::kNoSpellbook : ProfileSpellSkip::kNotOnList, 0};
      for (size_t i = 0; i < casters.size() && !placed; ++i) {
        if (book_pass && casters[i].book <= 0) continue;
        any_book = true;
        const ProfileListSpell* entry = OnList(casters[i], key);
        if (!entry) continue;
        ProfileSpellSkip why = ProfileSpellSkip::kNotOnList;
        placed = book_pass ? PlaceInBook(casters[i], *entry, &lists[i], &why)
                           : PlaceSpell(casters[i], *entry, &lists[i], &why);
        if (!placed && !found) first = {name, why, entry->level};
        found = true;
      }
      if (placed) continue;
      if (book_pass && any_book && !found) first.why = ProfileSpellSkip::kNotOnList;
      if (skipped) skipped->push_back(first);
    }
  }
  return lists;
}

}  // namespace rules
