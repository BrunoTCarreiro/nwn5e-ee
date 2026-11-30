// Test helpers (`[debug] test_commands=1`, or the older give_command=1; off by
// default), so combat rules can be tried on an existing character:
// - "!give <blueprint> [stack]" creates an item from its blueprint (resref)
//   in the speaker's inventory — e.g. a Tower Shield (nw_ashto001). The
//   blueprint is checked to be a resref (letters, digits, '_', at most 16)
//   before it goes into the script.
// - "!feat add <feat>" / "!feat remove <feat>": a feat by its number or by
//   one of nwn5e's names (alert, savage attacker, skilled, archery, defense,
//   great weapon fighting, two-weapon fighting, asi 1..7, mastery <weapon>).
//   No prerequisites or slots are checked: it is for testing.
// - "!test <profile>" applies data\tests\<profile>.txt (next to nwn5e.dll;
//   "!test" alone lists them; the format is in rules/test_profile.h) to the
//   speaker: species (race, model,
//   size), levels in a class (the engine's own level-ups; with feats faithful
//   they take the 2024 feats, rules_feats.cpp), ability scores, feats and items. The file is read each time,
//   so a new test needs only a new file, not a rebuild. Species features that
//   come as feats at creation stay those of the character's first species.
//   swap_class (owner, 2026-10-24: "change my PC's class to barbarian so I can
//   test this"): the first class becomes another, its level kept, through the
//   engine's SetClass; the old class's automatic feats (its feat table's List 3
//   up to that level) give way to the new one's - a Barbarian's Rage chain.
//   The level history follows (0.22.12: each level's class; the level-up
//   refused "invalid number of multiclasses" without it). For test
//   characters: an old caster's spell lists aren't rewritten. A Fighting
//   Style feat needs a class with the Fighting Style feature (Fighter 1,
//   Paladin / Ranger 2); with none, !test takes it away (0.41.3; owner: "make
//   it clear the fighting style") - one left from a swapped Fighter. One named
//   under `feats` is still given.
//   0.57.5 (#82; owner: "set different "!test" commands for each of the
//   different requirements"): a profile per test setup in data\tests; more
//   classes (`levels`); test switches for the session (`switches` - the ones
//   read each time they are used; every !test <profile> puts the ini's values
//   back first, so one test's switches don't stay on for the next); `note`
//   lines for what a profile can't do itself.
//   0.57.6 (owner, offered a reset or "levels are only added": "go with a"): a
//   profile that builds a character (swap_class, class or levels) first takes
//   it down to level 1 - a script SetXP 0, whose level loss (the engine's, as
//   the DM level-down script's; CM1 reads 0 as "level 1") takes the levels
//   away, the last taken first - so `!test fighter` is Fighter 13 whatever the
//   character was. If no level is lost, its XP goes back and the profile only
//   adds, as before.
//   0.57.7 (the owner's log, 2026-10-30: fourclass's Wizard refused - "Wizard
//   needs Intelligence 13" on the previous profile's Int 10): the profile's
//   scores are set before the levels too, so a new class's 13 test (CM2) sees
//   them; and again after, so the levels' own increases don't change them.
//   0.57.9 (owner: after "!test monk" "the quickbar's slots all became
//   empty"): a profile that builds a character forgets the quickbar's
//   placement record, so nwn5e's actions come back on empty slots (the reset
//   took the old buttons with their feats; the record kept them off).
// - "!export" saves the character to the vault as a campaign's chapter change
//   does (C6's check: its records come back from its own database).
// - "!spawn <blueprint> [ally]" (0.49.1, for the Grapple's and the Shove's size
//   rows - "a Huge creature wasn't available"): a creature from its blueprint 5 m
//   in front of the speaker, facing it, hostile - or with "ally" its henchman
//   (one that fights the others). E.g. nw_gntfrost (Frost Giant, Huge),
//   nw_gnthill (Hill Giant, Large), nw_orcb (Orc, Medium). 0.97.4 (#152, owner: "DR-1 the deer came closer to
//   inspect the sound"): "neutral" - in the commoners' faction, not hostile (a deer that flees a sound).
// - 0.50.3 (owner: "can't create a situation where EL1 and SL1 are testable"):
//   "!prone [seconds]" knocks the speaker down (6 s; at most 60) - attacks
//   against a prone creature (Elusive); "!save <ability> <dc>" rolls that save
//   for the speaker against a 2024 DC (the save wrapper: Stroke of Luck, Indomitable
//   Might ...); "!reflex <dc> <damage>" a Reflex-halved hit through the engine's
//   GetReflexAdjustedDamage, as an area spell's (Evasion), as fire damage.
// - #96 (owner, 2026-10-31: "add !skill and end rage on !test"; B7: "Can't
//   test b7"): "!skill <skill> <dc>" rolls a 2024 skill check for the speaker -
//   d20 + the skill's 2024 total, the one every check reads - and says which
//   ability counted (Strength while raging for Primal Knowledge's skills). A
//   profile that rebuilds the character ends an active Rage first.
// - #102 (owner, 2026-10-31: "fix both"): a rebuilt character's quickbar
//   buttons go back to their slots (Rage moved at every rebuild), and it starts
//   rested - ForceRest, every use back as after a Long Rest (the Rage uses
//   spent went through the rebuild) - without moving the rest clock.
// - #103 (owner, 2026-10-31: "it should be emptied and only filled up with
//   what's necessary"): a profile that builds a character or gives items
//   empties the inventory and the equipped slots first - plot items, the
//   creature slots and gold kept. "!time" (owner: "For Q5, where's the
//   clock?") says the game's hour and date.
// - #104 (owner, 2026-10-31: "add !fear"; BZ2 Mindless Rage): "!fear [charm]
//   [seconds]" - the speaker Frightened (or Charmed) by the nearest enemy (by
//   itself when none is near) for 30 s (at most 120): the engine's own effect,
//   as a spell's, which CN5 makes the 2024 Frightened (no flight). A Rage
//   entered under it ends it; one under way turns it away (immune).
// - 0.50.5 (owner: "add a !level command"): "!level <n> [class]" - the
//   engine's own level-ups up to level n in the class (the first class when
//   none is named; another one multiclasses), as !test's `level` makes them:
//   only added, never taken away; abilities and items untouched.
// - #156 (owner, 2026-11-10: "yes, open the issue and pass it to animation"): the Test Grounds (n5test.mod, the
//   animation session's tools/testmodule) - "!go <field | hall | dark>" jumps to that area's cast mark (a
//   waypoint tagged n5test_cast_<name>); "!reset" removes the area's creatures (in another module only the
//   test's own: !spawn's, the bench's) and jumps back to the area's mark.

#include <windows.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "cantrip_effects.h"
#include "chat.h"
#include "config.h"
#include "creature.h"
#include "data_serving.h"
#include "dice.h"
#include "ee_layout.h"
#include "effects.h"
#include "engine.h"
#include "game_clock.h"
#include "hooks.h"
#include "log.h"
#include "clock_panel.h"
#include "mastery.h"
#include "player_text.h"
#include "saves.h"
#include "spell_impact.h"
#include "rules/abilities.h"
#include "rules/class_features.h"
#include "rules/feats2024.h"
#include "rules/nwn_conversion.h"
#include "rules/progression.h"
#include "rules/spells2024.h"
#include "prepare_spells.h"
#include "rules/test_profile.h"
#include "rules/weapons.h"

void SetTestAbilityScores(void* creature, const int scores[6]);  // rules_abilities.cpp
void ForgetQuickbarPlacements(void* creature);                    // rules_quickbar.cpp
void RememberQuickbarForRebuild(void* creature);                  // rules_quickbar.cpp (#102)
void EndRageOnRebuild(void* creature);                            // rules_barbarian.cpp (#96)
void EndFamiliarOnRebuild(void* creature);                        // rules_familiar.cpp (#39 L4-42)
std::string SetWizardSchoolForTest(void* creature, void* stats, int school);  // rules_features.cpp (#47 1c)
bool SkillTotal2024(void* creature, int nwn_skill, int* total, int* ability_modifier,
                    bool* rage_strength);                         // rules_skills.cpp (#96)

std::vector<std::string> LosCommand(void* creature, const std::string& args);  // los_command.cpp (#166)
std::vector<std::string> MaskProofCommand(void* creature, const std::string& args);  // mask_proof.cpp (#184's spike)
std::vector<std::string> BeamProofCommand(void* creature, const std::string& args);  // beam_proof.cpp (#186's spike)
void BoostTestCreatureById(uint32_t id, bool ally);  // rules_debug.cpp (0.72.1 / 0.73.1: the test hit point floor)
void GiveCounterspellUses(uint32_t creature_id, int uses);  // rules_spells2024.cpp (#39 level 3 build 1b)
void ClearLongRestWait(void* creature);              // rules_rest.cpp (#135: a test's rest starts no wait)

namespace {

bool IsResRef(const std::string& text) {
  if (text.empty() || text.size() > 16) return false;
  for (char c : text) {
    if (!isalnum(static_cast<unsigned char>(c)) && c != '_') return false;
  }
  return true;
}

std::string Lower(std::string text) {
  for (char& c : text) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
  return text;
}

std::string Trim(const std::string& text) {
  const size_t first = text.find_first_not_of(' ');
  if (first == std::string::npos) return "";
  return text.substr(first, text.find_last_not_of(' ') - first + 1);
}

std::vector<std::string> GiveCommand(void* creature, const std::string& args) {
  std::string blueprint = args, count_text;
  const size_t space = args.find(' ');
  if (space != std::string::npos) {
    blueprint = args.substr(0, space);
    count_text = args.substr(space + 1);
  }
  blueprint = Lower(blueprint);
  if (!IsResRef(blueprint)) {
    return {"nwn5e: !give <item blueprint> [stack] - e.g. !give nw_ashto001 (Tower Shield), nw_wswgs001 "
            "(Greatsword), nw_wplss001 (Spear), nw_wamar001 20 (20 arrows)."};
  }
  int count = count_text.empty() ? 1 : atoi(count_text.c_str());
  if (count < 1) count = 1;
  if (count > 99) count = 99;
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  const std::string code = "object o = CreateItemOnObject(\"" + blueprint + "\", OBJECT_SELF, " +
                           std::to_string(count) +
                           "); if (GetIsObjectValid(o)) SendMessageToPC(OBJECT_SELF, \"nwn5e: given \" + GetName(o) + "
                           "\".\"); else SendMessageToPC(OBJECT_SELF, \"nwn5e: no item blueprint \\\"" +
                           blueprint + "\\\".\");";
  RunScriptChunk(code.c_str(), id);
  Log("give: 0x%08X asked for %s x%d", id, blueprint.c_str(), count);
  return {};
}

// A player text inside a script's string literal.
std::string ScriptLiteral(const std::string& text) {
  std::string out;
  for (char c : text) {
    if (c == '\\' || c == '"') out += '\\';
    out += c;
  }
  return out;
}

// !spawn <blueprint> [ally | neutral] [dr] [away] [counter] (rules::ParseSpawnOptions) - neutral: the commoners'
// faction, not hostile (0.97.4); dr: damage reduction 10/+5 (Monk part 1: Empowered Strikes gets through it, a Monk
// 5's fists don't); away (#170): the same spot 5 m ahead, its back to you - a stealth test starts outside its vision
// cone; counter (#39 level 3 build 1b): three Counterspells of its own. #39 level 3's kept bodies (Revivify B): loot -
// 25 GP, a Potion of Cure Light Wounds and a longsword it holds, all droppable, so its Remains bag has something in
// it; dies - an ordinary death 2 s after it appears (its body kept like any NPC's); gone - its OnDeath is n5_kb_gone
// (rules_body_keeping.cpp), which destroys its body as it dies, a module's own clean-up.
std::vector<std::string> SpawnCommand(void* creature, const std::string& args) {
  std::string blueprint = args, rest;
  const size_t space = args.find(' ');
  if (space != std::string::npos) {
    blueprint = args.substr(0, space);
    rest = args.substr(space + 1);
  }
  blueprint = Lower(blueprint);
  rules::SpawnOptions options;
  if (!IsResRef(blueprint) || !rules::ParseSpawnOptions(rest, &options)) {
    return {PlayerText("test_commands.spawn_usage")};
  }
  const bool ally = options.ally;
  const bool neutral = options.neutral;
  const bool reduction = options.reduction;
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  // 0.99.14 (#156; the owner's run in the Test Grounds, 2026-11-10: of three ally orcs only the first joined - the
  // module allows one henchman - and the others stayed in their hostile faction, though the chat said "your
  // henchman"): the module's henchman cap is raised to make room (as !dying henchman does), and a creature
  // that still doesn't join is removed, with a message, instead of left there hostile.
  std::string join = ally      ? "int n = 1; while (GetIsObjectValid(GetHenchman(OBJECT_SELF, n))) n++; "
                                 "if (GetMaxHenchmen() < n) SetMaxHenchmen(n); "
                                 "ChangeFaction(o, OBJECT_SELF); AddHenchman(OBJECT_SELF, o); "
                     // 0.99.107 (#174, DH-1: "nor by being commanded to do so"): a monster's own scripts ignore
                     // a player's shouts (nw_c2_default4) - the ally gets the stock henchman scripts and their setup.
                                 "SetEventScript(o, 5000, \"x0_ch_hen_heart\"); SetEventScript(o, 5001, \"x0_ch_hen_percep\"); "
                                 "SetEventScript(o, 5002, \"x0_ch_hen_spell\"); SetEventScript(o, 5003, \"x0_ch_hen_attack\"); "
                                 "SetEventScript(o, 5004, \"x0_ch_hen_damage\"); SetEventScript(o, 5005, \"x0_ch_hen_distrb\"); "
                                 "SetEventScript(o, 5006, \"x0_ch_hen_combat\"); SetEventScript(o, 5007, \"x0_ch_hen_conv\"); "
                                 "SetEventScript(o, 5009, \"x0_ch_hen_rest\"); SetEventScript(o, 5010, \"x0_ch_hen_death\"); "
                                 "SetEventScript(o, 5011, \"x0_ch_hen_usrdef\"); SetEventScript(o, 5012, \"x0_ch_hen_block\"); "
                                 "ExecuteScript(\"x0_ch_hen_spawn\", o); "
                                 "SetLocalInt(OBJECT_SELF, \"nwn5e_test_joined\", GetMaster(o) == OBJECT_SELF); "
                     // 0.99.43 (L4-13: a neutral wolf attacked - the owner's Alchemist's Fire at a neutral orc
                     // had turned the whole commoners' faction hostile to them): the commoners neutral again.
                     : neutral ? "if (GetStandardFactionReputation(STANDARD_FACTION_COMMONER, OBJECT_SELF) <= 10) { "
                                 "SetStandardFactionReputation(STANDARD_FACTION_COMMONER, 50, OBJECT_SELF); "
                                 "SendMessageToPC(OBJECT_SELF, \"nwn5e: the commoners had turned hostile to you (one "
                                 "was attacked) - neutral again.\"); } "
                                 "ChangeToStandardFaction(o, STANDARD_FACTION_COMMONER); "
                               : "ChangeToStandardFaction(o, STANDARD_FACTION_HOSTILE); ";
  if (reduction) {
    join += "ApplyEffectToObject(DURATION_TYPE_PERMANENT, SupernaturalEffect(EffectDamageReduction(10, "
            "DAMAGE_POWER_PLUS_FIVE)), o); ";
  }
  if (options.loot) {
    join += "GiveGoldToCreature(o, 25); object kp = CreateItemOnObject(\"nw_it_mpotion001\", o); "
            "SetDroppableFlag(kp, TRUE); object kw = CreateItemOnObject(\"nw_wswls001\", o); SetDroppableFlag(kw, TRUE); "
            "AssignCommand(o, ActionEquipItem(kw, INVENTORY_SLOT_RIGHTHAND)); ";
  }
  if (options.gone) join += "SetEventScript(o, 5010, \"n5_kb_gone\"); ";
  if (options.dies && !options.corpse) {
    join += "AssignCommand(o, DelayCommand(2.0, ApplyEffectToObject(DURATION_TYPE_INSTANT, EffectDeath(), o))); ";
  }
  const std::string code =
      "DeleteLocalString(OBJECT_SELF, \"nwn5e_spawned\"); "
      "float f = GetFacing(OBJECT_SELF); vector p = GetPosition(OBJECT_SELF) + AngleToVector(f) * 5.0; "
      "object o = CreateObject(OBJECT_TYPE_CREATURE, \"" + blueprint + "\", Location(GetArea(OBJECT_SELF), p, f + " +
      std::to_string(rules::SpawnTurnDegrees(options)) + ".0)); "
      "if (GetIsObjectValid(o)) { SetLocalString(OBJECT_SELF, \"nwn5e_spawned\", ObjectToString(o)); "
      "SetLocalInt(o, \"nwn5e_test_spawn\", 1); " + join +  // #156: !reset finds it in any module
      (ally ? "if (GetMaster(o) != OBJECT_SELF) { SendMessageToPC(OBJECT_SELF, \"nwn5e: \" + GetName(o) + "
              "\" could not join you as a henchman - removed.\"); DeleteLocalString(OBJECT_SELF, \"nwn5e_spawned\"); "
              "DestroyObject(o); } else "
            : "") +
      "SendMessageToPC(OBJECT_SELF, \"nwn5e: spawned \" + GetName(o) + \"" +
      (ally ? " (your henchman)" : neutral ? " (not hostile - the commoners' faction)" : " (hostile)") +
      (reduction ? ", damage reduction 10/+5" : "") +
      (options.away ? ScriptLiteral(PlayerText("test_commands.spawn_away")) : std::string()) +
      (options.counter ? ScriptLiteral(PlayerText("test_commands.spawn_counter")) : std::string()) +
      (options.loot ? ScriptLiteral(PlayerText("test_commands.spawn_loot")) : std::string()) +
      (options.gone ? ScriptLiteral(PlayerText("test_commands.spawn_gone")) : std::string()) +
      (options.dies && !options.corpse ? ScriptLiteral(PlayerText("test_commands.spawn_dies")) : std::string()) +
      ".\"); } else SendMessageToPC(OBJECT_SELF, \"nwn5e: no creature blueprint \\\"" + blueprint + "\\\".\");";
  if (ally) engine::SetLocalInt(creature, "nwn5e_test_joined", -1);
  RunScriptChunk(code.c_str(), id);
  const int joined = ally ? engine::GetLocalInt(creature, "nwn5e_test_joined") : -1;
  Log("spawn: 0x%08X asked for %s%s%s%s%s%s%s%s", id, blueprint.c_str(), ally ? " (ally)" : neutral ? " (neutral)" : "",
      reduction ? " (DR 10/+5)" : "", options.away ? " (away: its back to you)" : "",
      options.loot ? " (loot: 25 GP, a potion, a longsword)" : "", options.gone ? " (gone: its OnDeath destroys it)" : "",
      options.dies && !options.corpse ? " (dies in 2 s)" : "",
      joined == 1 ? " - joined as a henchman" : joined == 0 ? " - could not join (removed)" : "");
  // 0.72.1: the spawned creature gets the test hit point floor at once ([debug] creature_min_hp) - a grenade's patch
  // makes neither an attack roll nor a save; 0.73.1: an ally too.
  const std::string spawned = engine::GetLocalString(creature, "nwn5e_spawned");
  if (!spawned.empty()) BoostTestCreatureById(static_cast<uint32_t>(strtoul(spawned.c_str(), nullptr, 16)), ally);
  if (!spawned.empty() && options.counter) {
    GiveCounterspellUses(static_cast<uint32_t>(strtoul(spawned.c_str(), nullptr, 16)), 3);
  }
  // #39 level 3 build 2: a corpse for Revivify - killed now (after the hit point floor), its body kept, raiseable and
  // selectable when dead (SetIsDestroyable FALSE, TRUE, TRUE: an ordinary NPC body decays in 5 s and can't be clicked).
  if (!spawned.empty() && options.corpse) {
    const uint32_t body = static_cast<uint32_t>(strtoul(spawned.c_str(), nullptr, 16));
    RunScriptChunk("SetIsDestroyable(FALSE, TRUE, TRUE); "
                   "ApplyEffectToObject(DURATION_TYPE_INSTANT, EffectDeath(), OBJECT_SELF);",
                   body);
    Log("spawn: 0x%08X - its spawn 0x%08X killed, its body kept (raiseable, selectable when dead)", id, body);
    return {PlayerText("test_commands.spawn_corpse")};
  }
  return {};
}

// #156 (owner, 2026-11-10: "yes, open the issue and pass it to animation"; the shapes from the animation session,
// which builds the module): the Test Grounds (n5test.mod, tools/testmodule) mark each area's spot with a waypoint
// tagged n5test_cast_<name> - field, hall, dark. "!go <name>" jumps the speaker to it, facing its way, from anywhere
// in the module; in another module it says so - or in a saved game of an older Test Grounds (0.99.159, CV3-5b: a save
// keeps its own copy of the areas, so a mark added later isn't in it).
std::vector<std::string> GoCommand(void* creature, const std::string& args) {
  const std::string tag = rules::CastMarkTag(args);
  if (tag.empty()) return {"nwn5e: !go <field | hall | dark> - to that area's cast mark in the Test Grounds (n5test)."};
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  const std::string code =
      "object w = GetWaypointByTag(\"" + tag + "\"); SetLocalInt(OBJECT_SELF, \"nwn5e_test_go\", GetIsObjectValid(w)); "
      "if (GetIsObjectValid(w)) { ClearAllActions(TRUE); JumpToLocation(GetLocation(w)); "
      "SendMessageToPC(OBJECT_SELF, \"nwn5e: to " + tag + ".\"); } "
      "else SendMessageToPC(OBJECT_SELF, \"nwn5e: no " + tag + " here - not the Test Grounds, or a game saved before "
      "that mark was added: start a New Game of the Test Grounds.\");";
  engine::SetLocalInt(creature, "nwn5e_test_go", -1);
  RunScriptChunk(code.c_str(), id);
  Log("test: 0x%08X !go %s: %s", id, tag.c_str(),
      engine::GetLocalInt(creature, "nwn5e_test_go") == 1
          ? "jumps there"
          : "no such waypoint (not the Test Grounds, or a game saved before the mark was added)");
  return {};
}

// "!reset" (#156): the speaker's area cleared of creatures, then back to its cast mark (the nearest waypoint tagged
// n5test_cast_*). In the Test Grounds (the area has a mark) every creature goes that isn't a player character or a
// player's associate - the bench's n5sb_target spawns, !spawn's, anything else. Elsewhere only a test's own go (a
// !spawn creature - nwn5e_test_spawn on it, an ally too - or one tagged n5sb_target): a story module's people stay.
// (My call: a stray !reset in a campaign mustn't empty a town.)
// #152 (0.99.78; owner, 2026-11-18, on MI-32: "the corpse isn't cleaned up"): an illusion's image (Minor Illusion's or
// Silent Image's, tagged n5c_image - a corpse or a treasure is a placeable) goes too, in any area: a cast's leftover,
// not a module's. Not counted with the creatures; the log has how many.
std::vector<std::string> ResetCommand(void* creature, const std::string& args) {
  if (!Trim(args).empty()) return {"nwn5e: !reset - no arguments: the area's test creatures removed, back to its cast mark."};
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  const std::string code =
      "object a = GetArea(OBJECT_SELF); object mark = OBJECT_INVALID; float best = 0.0; int n = 0; int images = 0; "
      "object o = GetFirstObjectInArea(a); "
      "while (GetIsObjectValid(o)) { "
      "if (GetObjectType(o) == OBJECT_TYPE_WAYPOINT && GetStringLeft(GetTag(o), 12) == \"n5test_cast_\") { "
      "float d = GetDistanceBetween(OBJECT_SELF, o); if (!GetIsObjectValid(mark) || d < best) { mark = o; best = d; } } "
      "o = GetNextObjectInArea(a); } "
      "int grounds = GetIsObjectValid(mark); "
      "o = GetFirstObjectInArea(a); "
      "while (GetIsObjectValid(o)) { "
      "if (GetTag(o) == \"n5c_image\") { SetPlotFlag(o, FALSE); DestroyObject(o); images++; } "
      "else if (GetObjectType(o) == OBJECT_TYPE_CREATURE && !GetIsPC(o)) { "
      "int test = GetLocalInt(o, \"nwn5e_test_spawn\") || GetTag(o) == \"n5sb_target\"; "
      "if (test || (grounds && !GetIsPC(GetMaster(o)))) { "
      "object m = GetMaster(o); if (GetIsObjectValid(m)) RemoveHenchman(m, o); "
      "SetPlotFlag(o, FALSE); SetImmortal(o, FALSE); AssignCommand(o, SetIsDestroyable(TRUE, FALSE, FALSE)); "
      // #152 (0.99.73): marked at once - its destroy waits 0.2 s, and a Minor Illusion reaction queued on it is
      // dropped (rules_utility_cantrips.cpp ReactorCalled) instead of running in between.
      "SetLocalInt(o, \"nwn5e_test_removed\", 1); "
      "DestroyObject(o, 0.2); n++; } } "
      "o = GetNextObjectInArea(a); } "
      "SetLocalInt(OBJECT_SELF, \"nwn5e_test_reset\", n); SetLocalInt(OBJECT_SELF, \"nwn5e_test_reset_mark\", grounds); "
      "SetLocalInt(OBJECT_SELF, \"nwn5e_test_reset_images\", images); "
      "if (grounds) { ClearAllActions(TRUE); JumpToLocation(GetLocation(mark)); "
      "SendMessageToPC(OBJECT_SELF, \"nwn5e: reset - \" + IntToString(n) + \" creature(s) removed; back at \" + "
      "GetTag(mark) + \".\"); } "
      "else SendMessageToPC(OBJECT_SELF, \"nwn5e: reset - \" + IntToString(n) + \" test creature(s) removed (from "
      "!spawn or the bench); no cast mark in this area, so the rest stay (not the Test Grounds).\");";
  engine::SetLocalInt(creature, "nwn5e_test_reset", -1);
  RunScriptChunk(code.c_str(), id);
  const int mark = engine::GetLocalInt(creature, "nwn5e_test_reset_mark");
  Log("test: 0x%08X !reset: %d creature(s) removed, %d illusion image(s), %s", id,
      engine::GetLocalInt(creature, "nwn5e_test_reset"), engine::GetLocalInt(creature, "nwn5e_test_reset_images"),
      mark == 1 ? "back to the area's cast mark" : "no cast mark in the area (only test spawns removed)");
  return {};
}

std::vector<std::string> ProneCommand(void* creature, const std::string& args) {
  int seconds = atoi(Trim(args).c_str());
  if (seconds <= 0) seconds = 6;
  if (seconds > 60) seconds = 60;
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  char code[200];
  sprintf_s(code, "ApplyEffectToObject(DURATION_TYPE_TEMPORARY, EffectKnockdown(), OBJECT_SELF, %d.0);", seconds);
  RunScriptChunk(code, id);
  Log("test: 0x%08X knocked down for %d s (!prone)", id, seconds);
  return {"nwn5e: you are knocked down for " + std::to_string(seconds) + " s (!prone) - attack rolls against you "
          "from within 5 ft have Advantage, unless something says otherwise (Elusive)."};
}

std::vector<std::string> SaveCommand(void* creature, const std::string& args) {
  const std::string text = Lower(Trim(args));
  const size_t space = text.find(' ');
  const std::optional<rules::Ability> ability =
      space == std::string::npos ? std::nullopt : rules::ParseAbility(text.substr(0, space).c_str());
  const int dc = space == std::string::npos ? 0 : atoi(text.substr(space + 1).c_str());
  if (!ability || dc <= 0 || dc > 60) return {"nwn5e: !save <str | dex | con | int | wis | cha> <dc> - e.g. !save dex 25"};
  using SaveRollFn = uint8_t (*)(void* creature, uint8_t save, uint16_t dc, uint8_t type, uint32_t versus,
                                 int feedback, uint16_t feat, int from_combat);
  static const auto save_roll = reinterpret_cast<SaveRollFn>(EngineExport(ee::kSavingThrowRoll));
  if (!save_roll) return {"nwn5e: no save roll export."};
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  const uint8_t slot = *ability == rules::Ability::kDexterity ? ee::kSaveReflex
                       : *ability == rules::Ability::kStrength || *ability == rules::Ability::kConstitution
                           ? ee::kSaveFortitude
                           : ee::kSaveWill;
  RememberSaveDc2024(id, dc);  // a 2024 DC: not converted
  SetForcedSaveAbility(*ability);
  const uint8_t result = save_roll(creature, slot, static_cast<uint16_t>(dc), 0, id, 1, 0, 0);
  SetForcedSaveAbility(std::nullopt);
  const std::string name = rules::AbilityName(*ability);
  Log("test: 0x%08X %s save DC %d (!save): %s", id, name.c_str(), dc,
      result == 0 ? "failed" : result == 2 ? "immune" : "made");
  return {"nwn5e: test " + name + " save, DC " + std::to_string(dc) + ": " +
          (result == 0 ? "failed" : result == 2 ? "immune" : "made") + "."};
}

// #96: "!skill <skill> <dc>" - a 2024 skill check for the speaker against a DC.
std::vector<std::string> SkillCommand(void* creature, const std::string& args) {
  rules::Skill2024 skill = rules::Skill2024::kAthletics;
  int dc = 0;
  if (!rules::ParseSkillCheckArgs(args, &skill, &dc)) {
    return {"nwn5e: !skill <skill> <dc> - a 2024 skill and a DC 1..60, e.g. !skill intimidation 15 or !skill "
            "sleight of hand 12"};
  }
  const int row = rules::SkillsPageRow(skill);
  int total = 0, modifier = 0;
  bool rage_strength = false;
  if (row < 0 || !SkillTotal2024(creature, row, &total, &modifier, &rage_strength)) {
    return {"nwn5e: !skill rolls the 2024 skills - they are off (skills=faithful in nwn5e.ini)."};
  }
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  int d20 = RollEngineDice(1, 20);
  std::string advantage;
  if (BoomingVoiceAdvantage(creature, row)) {  // #39 build 4a: Booming Voice - Advantage on Intimidation
    const int other = RollEngineDice(1, 20);
    advantage = " (Booming Voice: advantage, " + std::to_string(other < d20 ? other : d20) + " dropped)";
    if (other > d20) d20 = other;
  }
  const int guidance = GuidanceCheckBonus(creature, row);  // #39 build 2
  const int result = d20 + total + guidance;
  const std::string plus = (guidance > 0 ? " + Guidance " + std::to_string(guidance) : std::string()) + advantage;
  const bool success = result >= dc;
  const std::string name = rules::Skill2024Name(skill);
  const std::string ability = rage_strength ? std::string("Strength, by Primal Knowledge while raging")
                                            : std::string(rules::AbilityName(rules::AbilityFor(skill)));
  char text[256];
  sprintf_s(text, "nwn5e: test %s check, DC %d: d20 %d %+d%s = %d (%s %+d) - %s.", name.c_str(), dc, d20, total,
            plus.c_str(), result, ability.c_str(), modifier, success ? "success" : "failure");
  Log("test: 0x%08X %s check DC %d (!skill): d20 %d %+d%s = %d (%s %+d): %s", id, name.c_str(), dc, d20, total,
      plus.c_str(), result, ability.c_str(), modifier, success ? "success" : "failure");
  return {text};
}

std::vector<std::string> ReflexCommand(void* creature, const std::string& args) {
  const std::string text = Trim(args);
  const size_t space = text.find(' ');
  const int dc = atoi(text.c_str());
  const int damage = space == std::string::npos ? 0 : atoi(text.substr(space + 1).c_str());
  if (dc <= 0 || dc > 60 || damage <= 0 || damage > 500) {
    return {"nwn5e: !reflex <dc> <damage> - a Reflex-halved fire hit on you, as an area spell's (e.g. !reflex 15 20)"};
  }
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  RememberSaveDc2024(id, dc);  // a 2024 DC: not converted
  char code[600];
  sprintf_s(code,
            "int d = GetReflexAdjustedDamage(%d, OBJECT_SELF, %d, SAVING_THROW_TYPE_FIRE, OBJECT_SELF);"
            " SetLocalInt(OBJECT_SELF, \"nwn5e_test_reflex\", d);"
            " SendMessageToPC(OBJECT_SELF, \"nwn5e: test Reflex hit - %d fire damage, DC %d: you take \" +"
            " IntToString(d) + \".\");"
            " if (d > 0) ApplyEffectToObject(DURATION_TYPE_INSTANT, EffectDamage(d, DAMAGE_TYPE_FIRE), OBJECT_SELF);",
            damage, dc, damage, dc);
  engine::SetLocalInt(creature, "nwn5e_test_reflex", -1);
  RunScriptChunk(code, id);
  Log("test: 0x%08X a Reflex-halved hit, %d damage DC %d (!reflex): %d taken", id, damage, dc,
      engine::GetLocalInt(creature, "nwn5e_test_reflex"));
  return {};
}

// A feat named by its number or by one of nwn5e's names; -1 when unknown.
int FeatByName(const std::string& text) {
  const std::string name = Lower(Trim(text));
  if (name.empty()) return -1;
  if (isdigit(static_cast<unsigned char>(name[0]))) return atoi(name.c_str());
  static const struct {
    const char* name;
    int feat;
  } kNames[] = {
      {"alert", rules::kFeatAlert},
      {"savage attacker", rules::kFeatSavageAttacker},
      {"skilled", rules::kFeatSkilled},
      {"archery", rules::kFeatFightingStyleArchery},
      {"defense", rules::kFeatFightingStyleDefense},
      {"great weapon fighting", rules::kFeatFightingStyleGreatWeapon},
      {"two-weapon fighting", rules::kFeatFightingStyleTwoWeapon},
      {"two weapon fighting", rules::kFeatFightingStyleTwoWeapon},
  };
  for (const auto& entry : kNames) {
    if (name == entry.name) return entry.feat;
  }
  if (name.rfind("asi ", 0) == 0) {
    const int n = atoi(name.c_str() + 4);
    return n >= 1 && n <= rules::kAsiFeatCount ? rules::kAsiFeatFirst + n - 1 : -1;
  }
  if (name.rfind("mastery ", 0) == 0) {
    const int weapon = rules::NwnWeaponFromName(name.substr(8));
    return weapon >= 0 ? rules::WeaponMasteryFeat(weapon) : -1;
  }
  return -1;
}

std::vector<std::string> FeatCommand(void* creature, const std::string& args) {
  const std::string usage =
      "nwn5e: !feat add <feat> / !feat remove <feat> - a feat number or: alert, savage attacker, skilled, archery, "
      "defense, great weapon fighting, two-weapon fighting, asi 1..7, mastery <weapon> (testing: no checks).";
  void* stats = StatsOf(creature);
  const std::string lower = Lower(Trim(args));
  const bool add = lower.rfind("add ", 0) == 0, remove = lower.rfind("remove ", 0) == 0;
  if (!stats || (!add && !remove)) return {usage};
  const std::string what = Trim(Trim(args).substr(add ? 4 : 7));
  const int feat = FeatByName(what);
  if (feat < 0) return {"nwn5e: unknown feat \"" + what + "\". " + usage};
  const bool had = engine::HasFeat(stats, feat);
  const char* result = nullptr;
  if (add) {
    result = had ? "already known" : engine::AddFeat(stats, feat) ? "added" : "could not be added";
  } else {
    if (had) engine::RemoveFeat(stats, feat);
    result = had ? "removed" : "not known";
  }
  char code[400];
  sprintf_s(code,
            "SendMessageToPC(OBJECT_SELF, \"nwn5e: feat \" + GetStringByStrRef(StringToInt(Get2DAString(\"feat\", "
            "\"FEAT\", %d))) + \" (%d) %s.\");",
            feat, feat, result);
  const uint32_t id = ObjectIdOf(stats);
  RunScriptChunk(code, id);
  Log("feat command: 0x%08X %s feat %d - %s", id, add ? "add" : "remove", feat, result);
  return {};
}

// --- !export --------------------------------------------------------------------
// C6's chapter-export check: the character saved to the vault the way a
// campaign's chapter change does (ExportSingleCharacter); start a new game
// with it and its records come back from its own database.
std::vector<std::string> ExportCommand(void* creature, const std::string&) {
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  RunScriptChunk("ExportSingleCharacter(OBJECT_SELF); SendMessageToPC(OBJECT_SELF, \"nwn5e: exported to the vault as "
                 "a chapter change does - start a new game with this character to check what it keeps.\");",
                 id);
  Log("export: 0x%08X exported (ExportSingleCharacter)", id);
  return {};
}

// --- !test --------------------------------------------------------------------

std::wstring DllDirectory() {
  HMODULE module = nullptr;
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                     reinterpret_cast<LPCWSTR>(&DllDirectory), &module);
  wchar_t path[MAX_PATH] = {};
  GetModuleFileNameW(module, path, MAX_PATH);
  std::wstring directory = path;
  const size_t slash = directory.find_last_of(L"\\/");
  return slash == std::wstring::npos ? L"." : directory.substr(0, slash);
}

bool ReadTextFile(const std::wstring& path, std::string* text) {
  FILE* file = nullptr;
  if (_wfopen_s(&file, path.c_str(), L"rb") != 0 || !file) return false;
  char buffer[4096];
  size_t read = 0;
  while ((read = fread(buffer, 1, sizeof(buffer), file)) > 0) text->append(buffer, read);
  fclose(file);
  return true;
}

int ClassLevel(void* stats, int nwn_class) {
  int levels = 0;
  for (const rules::NwnClassSlot& slot : ReadClassSlots(stats)) {
    if (slot.nwn_class_id == nwn_class) levels += slot.levels;
  }
  return levels;
}

int TotalLevel(void* stats) {
  int levels = 0;
  for (const rules::NwnClassSlot& slot : ReadClassSlots(stats)) levels += slot.levels;
  return levels;
}

const char* const kClassNames[] = {"Barbarian", "Bard",    "Cleric", "Druid",    "Fighter", "Monk",
                                   "Paladin",   "Ranger",  "Rogue",  "Sorcerer", "Wizard"};
const char* const kRaceNames[] = {"Dwarf", "Elf", "Gnome", "Halfling", "Half-Elf", "Half-Orc", "Human"};

// The automatic feats (List 3) of a class's feat table (classes.2da
// FeatsTable; the served table, so faithful's changes count) up to `level`.
std::vector<int> AutomaticClassFeats(int nwn_class, int level) {
  const std::vector<std::string> tables = GameTableColumn("classes", "FeatsTable");
  if (nwn_class < 0 || nwn_class >= static_cast<int>(tables.size()) || tables[nwn_class].empty()) return {};
  const std::string table = Lower(tables[nwn_class]);
  const std::vector<std::string> feats = GameTableColumn(table.c_str(), "FeatIndex");
  const std::vector<std::string> lists = GameTableColumn(table.c_str(), "List");
  const std::vector<std::string> levels = GameTableColumn(table.c_str(), "GrantedOnLevel");
  std::vector<int> out;
  for (size_t i = 0; i < feats.size() && i < lists.size() && i < levels.size(); ++i) {
    if (feats[i].empty() || lists[i] != "3") continue;
    const int granted = atoi(levels[i].c_str());
    if (granted >= 1 && granted <= level) out.push_back(atoi(feats[i].c_str()));
  }
  return out;
}

const char* ClassName(int nwn_class) {
  return nwn_class >= 0 && nwn_class < static_cast<int>(sizeof(kClassNames) / sizeof(kClassNames[0]))
             ? kClassNames[nwn_class]
             : "another class";
}

// The XP raised to `xp` (never lowered) through the engine's own SetExperience - not the SetXP script command,
// which CM1 reads in NWN's table (rules_progression: a script's NWN threshold for another level sets that level),
// and a 2024 threshold can be an NWN one: level 13's 120,000 is NWN's level 16 (0.58.2; the owner's log,
// 2026-10-30: "script SetXP 120000 -> 195000" - a Fighter 13 with level 16's XP). Only the script command's
// call is converted, so this call passes as it is.
void RaiseXp(void* stats, uint32_t xp) {
  using SetExperienceFn = void (*)(void* stats, uint32_t xp, int level_changes);
  static const auto set_experience = reinterpret_cast<SetExperienceFn>(EngineExport(ee::kSetExperience));
  if (!stats || Field<uint32_t>(stats, ee::kStatsExperience) >= xp) return;
  if (set_experience) {
    set_experience(stats, xp, 1);
  } else {
    SetField<uint32_t>(stats, ee::kStatsExperience, xp);
  }
}

// The engine's own level-ups in `nwn_class` up to `level` in it (the XP for the
// new total first); the chat line saying what it reached.
std::string AddLevels(void* stats, int nwn_class, int level) {
  const uint32_t id = ObjectIdOf(stats);
  const int had = ClassLevel(stats, nwn_class);
  const int add = level - had;
  if (add > 0) {
    const int total = TotalLevel(stats) + add;
    const uint32_t xp = g_config.progression == rules::RuleVariant::kFaithful ? rules::FaithfulXpForLevel(total)
                                                                              : rules::NwnXpForLevel(total);
    RaiseXp(stats, xp);
    char code[300];
    sprintf_s(code, "int i; for (i = 0; i < %d; i++) if (!LevelUpHenchman(OBJECT_SELF, %d, TRUE)) break;", add,
              nwn_class);
    RunScriptChunk(code, id);  // the automatic level-ups take the 2024 feats (rules_feats.cpp)
  }
  return std::string("  class: ") + ClassName(nwn_class) + " " + std::to_string(ClassLevel(stats, nwn_class)) +
         (add <= 0 ? " (already there)"
          : had == 0 && TotalLevel(stats) > level ? " (a new class: multiclassed)"
                                                  : " (" + std::to_string(add) + " levels added)");
}

// The level history: a level taken in a class the character no longer has
// becomes `to`'s. Returns how many levels changed.
int RewriteLevelHistory(void* stats, int to) {
  using GetLevelStatsFn = void* (*)(void* stats, uint8_t index);
  static const auto get_level_stats = reinterpret_cast<GetLevelStatsFn>(EngineExport(ee::kGetLevelStats));
  if (!get_level_stats) return 0;
  const std::vector<rules::NwnClassSlot> slots = ReadClassSlots(stats);
  int changed = 0;
  for (int i = 0; i < 60; ++i) {
    void* level = get_level_stats(stats, static_cast<uint8_t>(i));
    if (!level) break;
    const int nwn_class = Field<uint8_t>(level, ee::kLevelStatsClass);
    bool held = false;
    for (const rules::NwnClassSlot& slot : slots) held = held || slot.nwn_class_id == nwn_class;
    if (held) continue;
    SetField<uint8_t>(level, ee::kLevelStatsClass, static_cast<uint8_t>(to));
    ++changed;
  }
  return changed;
}

// The Fighting Style feats taken away when no class has the Fighting Style
// feature; "" when none was there or one is allowed.
std::string DropFightingStyles(void* stats) {
  for (const rules::NwnClassSlot& slot : ReadClassSlots(stats)) {
    const auto character_class = rules::ClassFromNwnId(slot.nwn_class_id);
    if (character_class && rules::HasFightingStyleFeature2024(*character_class, slot.levels)) return {};
  }
  static const char* const kStyleNames[] = {"Archery", "Defense", "Great Weapon Fighting", "Two-Weapon Fighting"};
  std::string removed;
  for (int feat = rules::kFeatFightingStyleArchery; feat <= rules::kFeatFightingStyleTwoWeapon; ++feat) {
    if (!engine::HasFeat(stats, feat)) continue;
    engine::RemoveFeat(stats, feat);
    removed += (removed.empty() ? "" : ", ") + std::string(kStyleNames[feat - rules::kFeatFightingStyleArchery]);
  }
  if (removed.empty()) return {};
  Log("test: 0x%08X Fighting Style removed (no class with the Fighting Style feature): %s", ObjectIdOf(stats),
      removed.c_str());
  return "  fighting style removed (no Fighter, Paladin 2 or Ranger 2): " + removed;
}

// swap_class: the first class becomes `to`, its level kept; the automatic feats follow.
std::string SwapFirstClass(void* stats, int to) {
  using SetClassFn = void (*)(void* stats, uint8_t slot, uint8_t nwn_class);
  static const auto set_class = reinterpret_cast<SetClassFn>(EngineExport(ee::kSetClass));
  const std::vector<rules::NwnClassSlot> slots = ReadClassSlots(stats);
  if (slots.empty() || !set_class) return "  swap_class: no class to swap (or no SetClass in this build)";
  const int from = slots[0].nwn_class_id, level = slots[0].levels;
  if (from == to) {  // swapped before: the level history may still be the old class's (0.22.11)
    const int repaired = RewriteLevelHistory(stats, to);
    if (repaired) Log("test: 0x%08X level history: %d levels now %d", ObjectIdOf(stats), repaired, to);
    return std::string("  swap_class: already a ") + ClassName(to) +
           (repaired ? " - its level history repaired (" + std::to_string(repaired) + " levels)" : "");
  }
  const std::vector<int> old_feats = AutomaticClassFeats(from, level);
  const std::vector<int> new_feats = AutomaticClassFeats(to, level);
  set_class(stats, 0, static_cast<uint8_t>(to));
  int removed = 0, added = 0;
  for (int feat : old_feats) {
    bool kept = false;
    for (int f : new_feats) kept = kept || f == feat;
    if (!kept && engine::HasFeat(stats, feat)) {
      engine::RemoveFeat(stats, feat);
      ++removed;
    }
  }
  for (int feat : new_feats) {
    if (!engine::HasFeat(stats, feat) && engine::AddFeat(stats, feat)) ++added;
  }
  const int history = RewriteLevelHistory(stats, to);
  Log("test: 0x%08X first class %d -> %d at level %d (automatic feats -%d +%d, %d levels of history)",
      ObjectIdOf(stats), from, to, level, removed, added, history);
  return std::string("  class swapped: ") + ClassName(from) + " " + std::to_string(level) + " -> " + ClassName(to) +
         " " + std::to_string(level) + " (automatic feats: " + std::to_string(removed) + " removed, " +
         std::to_string(added) + " added" + (slots.size() > 1 ? "; only the first class" : "") + ")";
}

std::vector<std::string> LevelCommand(void* creature, const std::string& args) {
  void* stats = StatsOf(creature);
  if (!stats) return {};
  const std::string text = Lower(Trim(args));
  const size_t space = text.find(' ');
  const int level = atoi(text.c_str());
  int nwn_class = -1;
  if (space != std::string::npos) {
    const std::string name = Trim(text.substr(space + 1));
    for (int i = 0; i < static_cast<int>(sizeof(kClassNames) / sizeof(kClassNames[0])); ++i) {
      if (Lower(kClassNames[i]) == name) nwn_class = i;
    }
    if (nwn_class < 0) {
      return {"nwn5e: no class \"" + name + "\" - barbarian, bard, cleric, druid, fighter, monk, paladin, ranger, "
              "rogue, sorcerer or wizard."};
    }
  } else {
    const std::vector<rules::NwnClassSlot> slots = ReadClassSlots(stats);
    if (!slots.empty()) nwn_class = slots[0].nwn_class_id;
  }
  if (level < 1 || level > 40 || nwn_class < 0) {
    return {"nwn5e: !level <n> [class] - levels up to n in the class (your first class when none is named), e.g. "
            "!level 20 or !level 3 fighter. Levels are only added."};
  }
  const int had = ClassLevel(stats, nwn_class);
  if (had >= level) {
    return {"nwn5e: you are already " + std::string(ClassName(nwn_class)) + " " + std::to_string(had) +
            " - levels are only added, never taken away."};
  }
  const std::string line = AddLevels(stats, nwn_class, level);
  Log("test: 0x%08X !level %d %s:%s", ObjectIdOf(stats), level, ClassName(nwn_class), line.c_str());
  return {"nwn5e: !level -" + line.substr(1)};
}

// #104: "!fear [charm] [seconds]" - the speaker Frightened or Charmed by the nearest enemy, for a while.
std::vector<std::string> FearCommand(void* creature, const std::string& args) {
  bool charm = false;
  int seconds = rules::kTestFearSeconds;
  if (!rules::ParseFearArgs(args, &charm, &seconds)) {
    return {"nwn5e: !fear [charm] [seconds] - you Frightened (or Charmed) by the nearest enemy, 30 s (at most 120), "
            "e.g. !fear or !fear charm 60"};
  }
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  const char* what = charm ? "Charmed" : "Frightened";
  char code[1000];
  sprintf_s(code,
            "object pc = OBJECT_SELF; object src = GetNearestCreature(CREATURE_TYPE_REPUTATION, REPUTATION_TYPE_ENEMY);"
            " if (!GetIsObjectValid(src)) src = pc;"
            " string by = GetName(src); if (src == pc) by = \"yourself (no enemy near)\";"
            " AssignCommand(src, ApplyEffectToObject(DURATION_TYPE_TEMPORARY, %s, pc, %d.0));"
            " SendMessageToPC(pc, \"nwn5e: test - you are %s by \" + by + \" for %d s (!fear). Entering a Rage ends it"
            " (Mindless Rage, Barbarian 6+); while raging you're immune.\");",
            charm ? "EffectCharmed()" : "EffectFrightened()", seconds, what, seconds);
  RunScriptChunk(code, id);
  Log("test: 0x%08X %s for %d s by the nearest enemy, else itself (!fear)", id, what, seconds);
  return {};
}

// #39 2a build 2c (0.99.27): "!castat <spell row> [self]" - the nearest other creature (within 30 m) casts that
// spell at you, or with self at itself, known or not (a cheat cast, instant): Entangle on you to try its Escape,
// Invisibility on an enemy for Faerie Fire's outline. #39 level 3 build 1b: "!castat <row> slot" - cast from its own
// spells (its slot or use spent, the whole cast played: Counterspell's moment), told how many it has before.
// The owner's CS tests (2026-11-24): a hostile caster's own AI cleared the order (nw_drowmage005 cast Ultravision,
// Darkness, Invisibility Sphere - its end-of-round script's ClearAllActions and its own casts). Its actions are locked
// until the cast is made: SetCommandable FALSE after the order (ClearAllActions does nothing while the object's +0xEC
// commandable flag is 0, 0x140490BA3, nor does a script's cast order, 0x1405118FC), TRUE again by an action queued
// after the cast - and by a delayed command 12 s on, should the cast never run.
std::vector<std::string> CastFromSlotAt(void* creature, int row) {
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  char code[1200];
  sprintf_s(code,
            "object pc = OBJECT_SELF; object c = GetNearestCreature(CREATURE_TYPE_IS_ALIVE, TRUE, pc, 1);"
            " SetLocalString(pc, \"n5t_cast_by\", \"\"); SetLocalInt(pc, \"n5t_cast_left\", 0);"
            " if (!GetIsObjectValid(c) || GetDistanceBetween(pc, c) > 30.0) return;"
            " SetLocalString(pc, \"n5t_cast_by\", GetName(c)); int n = GetHasSpell(%d, c);"
            " SetLocalInt(pc, \"n5t_cast_left\", n); if (n <= 0) return;"
            " SetCommandable(TRUE, c);"
            " AssignCommand(c, ClearAllActions(TRUE));"
            " AssignCommand(c, ActionCastSpellAtObject(%d, pc, METAMAGIC_ANY, FALSE, 0, PROJECTILE_PATH_TYPE_DEFAULT, FALSE));"
            " AssignCommand(c, ActionDoCommand(SetCommandable(TRUE)));"
            " AssignCommand(c, SetCommandable(FALSE));"
            " DelayCommand(12.0, SetCommandable(TRUE, c));",
            row, row);
  RunScriptChunk(code, id);
  const std::string by = engine::GetLocalString(creature, "n5t_cast_by");
  const int left = engine::GetLocalInt(creature, "n5t_cast_left");
  Log("test: 0x%08X !castat %d slot - %s, %d of it before (cast from its own spells; its actions locked until the cast "
      "is made, at most 12 s)", id, row, by.empty() ? "no creature within 30 m" : by.c_str(), left);
  if (by.empty()) return {PlayerText("test_commands.castat_slot_nobody")};
  const std::string spell = SpellNameOf(row);
  if (left <= 0) return {PlayerText("test_commands.castat_slot_none", {{"name", by}, {"spell", spell}})};
  return {PlayerText("test_commands.castat_slot", {{"name", by}, {"spell", spell}, {"left", std::to_string(left)}})};
}

// #39 level 3 build 2: "!castat <row> dead" - the nearest living creature (within 30 m) casts it, known or not (a cheat
// cast), at the nearest dead one within 30 m of you: an NPC's Revivify on a body (!spawn ... corpse).
std::vector<std::string> CastAtDead(void* creature, int row) {
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  char code[900];
  sprintf_s(code,
            "object pc = OBJECT_SELF; SetLocalString(pc, \"n5t_cast_by\", \"\"); SetLocalString(pc, \"n5t_cast_at\", \"\");"
            " object c = GetNearestCreature(CREATURE_TYPE_IS_ALIVE, TRUE, pc, 1);"
            " object t = GetNearestCreature(CREATURE_TYPE_IS_ALIVE, FALSE, pc, 1);"
            " if (!GetIsObjectValid(c) || GetDistanceBetween(pc, c) > 30.0) return;"
            " SetLocalString(pc, \"n5t_cast_by\", GetName(c));"
            " if (!GetIsObjectValid(t) || GetDistanceBetween(pc, t) > 30.0) return;"
            " SetLocalString(pc, \"n5t_cast_at\", GetName(t));"
            " AssignCommand(c, ClearAllActions(TRUE));"
            " AssignCommand(c, ActionCastSpellAtObject(%d, t, METAMAGIC_ANY, TRUE, 0, PROJECTILE_PATH_TYPE_DEFAULT, FALSE));",
            row);
  RunScriptChunk(code, id);
  const std::string by = engine::GetLocalString(creature, "n5t_cast_by");
  const std::string at = engine::GetLocalString(creature, "n5t_cast_at");
  Log("test: 0x%08X !castat %d dead - %s casts it at %s", id, row, by.empty() ? "no living creature within 30 m" : by.c_str(),
      at.empty() ? "no dead creature within 30 m" : at.c_str());
  if (by.empty()) return {PlayerText("test_commands.castat_slot_nobody")};
  if (at.empty()) return {PlayerText("test_commands.castat_dead_none")};
  return {PlayerText("test_commands.castat_dead", {{"name", by}, {"spell", SpellNameOf(row)}, {"body", at}})};
}

std::vector<std::string> CastAtCommand(void* creature, const std::string& args) {
  int row = -1;
  char word[16] = {};
  const int read = sscanf_s(args.c_str(), "%d %15s", &row, word, static_cast<unsigned>(sizeof(word)));
  if (read < 1 || row < 0 || row > 4000) {
    return {"nwn5e: !castat <spell row> [self] - the nearest other creature casts that spell at you (self: at itself), "
            "e.g. !castat 53 (Entangle on you), !castat 90 self (Invisibility on itself)"};
  }
  const bool self = read == 2 && std::string(word) == "self";
  if (read == 2 && std::string(word) == "slot") return CastFromSlotAt(creature, row);
  if (read == 2 && std::string(word) == "dead") return CastAtDead(creature, row);
  // 0.99.30 (L3-8): a smite's cast only arms it - the caster then attacks you, so its hit lands on you, not on a
  // henchman it was fighting.
  const bool smite = !self && rules::IsSmiteSpell(row);
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  char code[1200];
  sprintf_s(code,
            "object pc = OBJECT_SELF; object c = GetNearestCreature(CREATURE_TYPE_IS_ALIVE, TRUE, pc, 1);"
            " if (!GetIsObjectValid(c) || GetDistanceBetween(pc, c) > 30.0) { SendMessageToPC(pc, \"nwn5e: !castat - no "
            "creature within 30 m.\"); return; }"
            " object t = %s; string at = \"you\"; if (t == c) at = \"itself\";"
            " AssignCommand(c, ClearAllActions(TRUE));"
            " AssignCommand(c, ActionCastSpellAtObject(%d, t, METAMAGIC_ANY, TRUE, 0, PROJECTILE_PATH_TYPE_DEFAULT, TRUE));"
            "%s"
            " SendMessageToPC(pc, \"nwn5e: test - \" + GetName(c) + \" casts spell %d at \" + at + \"%s (!castat).\");",
            self ? "c" : "pc", row, smite ? " AssignCommand(c, ActionAttack(pc));" : "", row,
            smite ? ", then attacks you with it armed" : "");
  RunScriptChunk(code, id);
  Log("test: 0x%08X !castat %d%s - the nearest creature casts it%s", id, row, self ? " self" : "",
      smite ? ", then attacks you" : "");
  return {};
}

// #39 level 3 build 2: "!weather rain | snow | clear | area" - your area's weather (SetWeather; area: back to its own
// chances), and what Call Lightning reads of it: an interior always reads clear (GetWeather).
std::vector<std::string> WeatherCommand(void* creature, const std::string& args) {
  const std::string word = Lower(Trim(args));
  const char* value = word == "rain"    ? "WEATHER_RAIN"
                      : word == "snow"  ? "WEATHER_SNOW"
                      : word == "clear" ? "WEATHER_CLEAR"
                      : word == "area"  ? "WEATHER_USE_AREA_SETTINGS"
                                        : nullptr;
  if (!value) return {PlayerText("test_commands.weather_usage")};
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  char code[480];
  sprintf_s(code,
            "object a = GetArea(OBJECT_SELF); SetWeather(a, %s); SetLocalInt(OBJECT_SELF, \"n5t_weather\", GetWeather(a));"
            " SetLocalInt(OBJECT_SELF, \"n5t_interior\", GetIsAreaInterior(a));"
            " SetLocalInt(OBJECT_SELF, \"n5t_above\", GetIsAreaAboveGround(a) == AREA_ABOVEGROUND);",
            value);
  RunScriptChunk(code, id);
  const int weather = engine::GetLocalInt(creature, "n5t_weather");
  const bool interior = engine::GetLocalInt(creature, "n5t_interior") != 0;
  const bool above = engine::GetLocalInt(creature, "n5t_above") != 0;
  const bool storm = rules::OutdoorsInAStorm(interior, above, weather);
  Log("test: 0x%08X !weather %s - the area's weather now %d (interior %d, above ground %d): %s", id, word.c_str(),
      weather, interior, above, storm ? "a storm for Call Lightning" : "no storm for Call Lightning");
  return {PlayerText(storm ? "test_commands.weather_storm" : "test_commands.weather_no_storm",
                     {{"weather", weather == 1 ? "rain" : weather == 2 ? "snow" : "clear"}})};
}

// #4 (0.99.40): "!petrify" - the nearest other creature (within 30 m) Petrified for 60 s, no save: to try
// Petrified's Resistance to all damage.
std::vector<std::string> PetrifyCommand(void* creature, const std::string& args) {
  (void)args;
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  RunScriptChunk(
      "object pc = OBJECT_SELF; object t = GetNearestCreature(CREATURE_TYPE_IS_ALIVE, TRUE, pc, 1);"
      " if (!GetIsObjectValid(t) || GetDistanceBetween(pc, t) > 30.0) { SendMessageToPC(pc, \"nwn5e: !petrify - no "
      "creature within 30 m.\"); return; }"
      " ApplyEffectToObject(DURATION_TYPE_TEMPORARY, EffectPetrify(), t, 60.0);"
      " SendMessageToPC(pc, \"nwn5e: test - \" + GetName(t) + \" is Petrified for 60 s (!petrify): Resistance "
      "to all damage.\");",
      id);
  Log("test: 0x%08X !petrify - the nearest creature Petrified for 60 s", id);
  return {};
}

// #38 (0.87.0): "!gold [amount]" - your gold, or set to `amount` (0 to 1,000,000; the material components'
// costs tested without hunting for gold).
std::vector<std::string> GoldCommand(void* creature, const std::string& args) {
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  int gold = -1;
  if (!rules::ParseGoldAmount(args, &gold)) {
    return {"nwn5e: !gold [amount] - your gold, or set to 0 to 1000000 GP (e.g. !gold 500)"};
  }
  if (gold >= 0) {
    char code[256];
    sprintf_s(code,
              "int g = GetGold(OBJECT_SELF); int n = %d; if (n > g) GiveGoldToCreature(OBJECT_SELF, n - g); "
              "else if (n < g) TakeGoldFromCreature(g - n, OBJECT_SELF, TRUE);",
              gold);
    RunScriptChunk(code, id);
    Log("test: 0x%08X gold set to %d (!gold)", id, gold);
    return {"nwn5e: your gold is now " + std::to_string(gold) + " GP."};
  }
  RunScriptChunk("SetLocalInt(OBJECT_SELF, \"nwn5e_test_gold\", GetGold(OBJECT_SELF));", id);
  const int have = engine::GetLocalInt(creature, "nwn5e_test_gold");
  return {"nwn5e: you have " + std::to_string(have) + " GP (!gold <amount> sets it)."};
}

// #103: "!time" - the game's hour and date (the rest clock's rows). #135: "!time <hours>" moves the clock that many
// hours (1-48; the 16-hour wait between Long Rests, tested without waiting), as the rest clock does.
std::vector<std::string> TimeCommand(void* creature, const std::string& args) {
  const uint32_t id = ObjectIdOf(StatsOf(creature));
  int move = 0;
  if (!rules::ParseClockHours(args, &move)) {
    return {"nwn5e: !time [hours] - the game time, or the clock moved 1 to 48 hours (e.g. !time 16)"};
  }
  if (move > 0 && GamePaused()) {
    // 0.99.43 (L4-12: the owner's !time 25 typed while paused moved nothing): the engine keeps the paused time.
    Log("test: 0x%08X !time %d refused - the game is paused", id, move);
    return {"nwn5e: the clock can't move while the game is paused - unpause, then type !time " + std::to_string(move) +
            " again."};
  }
  if (move > 0) {
    char code[256];
    sprintf_s(code,
              "DelayCommand(0.0, SetTime(GetTimeHour() + %d, GetTimeMinute(), GetTimeSecond(), GetTimeMillisecond()));",
              move);
    RunScriptChunk(code, id);
    Log("test: 0x%08X the clock moved %d hours (!time)", id, move);
    return {"nwn5e: the clock moves " + std::to_string(move) + " hours (!time again to see it)."};
  }
  RunScriptChunk("SetLocalInt(OBJECT_SELF, \"nwn5e_test_hour\", GetTimeHour());"
                 " SetLocalInt(OBJECT_SELF, \"nwn5e_test_minute\", GetTimeMinute());"
                 " SetLocalInt(OBJECT_SELF, \"nwn5e_test_day\", GetCalendarDay());"
                 " SetLocalInt(OBJECT_SELF, \"nwn5e_test_month\", GetCalendarMonth());"
                 " SetLocalInt(OBJECT_SELF, \"nwn5e_test_year\", GetCalendarYear());",
                 id);
  const int hour = engine::GetLocalInt(creature, "nwn5e_test_hour");
  const int minute = engine::GetLocalInt(creature, "nwn5e_test_minute");
  const int day = engine::GetLocalInt(creature, "nwn5e_test_day");
  const int month = engine::GetLocalInt(creature, "nwn5e_test_month");
  const int year = engine::GetLocalInt(creature, "nwn5e_test_year");
  RunScriptChunk("DeleteLocalInt(OBJECT_SELF, \"nwn5e_test_hour\"); DeleteLocalInt(OBJECT_SELF, \"nwn5e_test_minute\");"
                 " DeleteLocalInt(OBJECT_SELF, \"nwn5e_test_day\"); DeleteLocalInt(OBJECT_SELF, \"nwn5e_test_month\");"
                 " DeleteLocalInt(OBJECT_SELF, \"nwn5e_test_year\");",
                 id);
  char text[160];
  sprintf_s(text, "nwn5e: game time - hour %d (minute %d), day %d of month %d, year %d.", hour, minute, day, month,
            year);
  Log("test: 0x%08X game time hour %d minute %d, day %d month %d year %d (!time)", id, hour, minute, day, month, year);
  return {text};
}

// --- !test profiles (#82) -------------------------------------------------

// #103: the inventory and the equipped slots emptied before a profile's items -
// plot items (a campaign's quest items), the creature slots (a module's PC
// skin, claws) and gold kept. The line to show.
std::string EmptyInventoryForTest(void* creature, uint32_t id) {
  engine::SetLocalInt(creature, "nwn5e_test_emptied", -1);
  RunScriptChunk(
      "int n = 0; object o = GetFirstItemInInventory(OBJECT_SELF);"
      " while (GetIsObjectValid(o)) { if (!GetPlotFlag(o)) { DestroyObject(o); n++; }"
      " o = GetNextItemInInventory(OBJECT_SELF); }"
      " int i; for (i = 0; i <= INVENTORY_SLOT_BOLTS; i++) { object e = GetItemInSlot(i, OBJECT_SELF);"
      " if (GetIsObjectValid(e) && !GetPlotFlag(e)) { DestroyObject(e); n++; } }"
      " SetLocalInt(OBJECT_SELF, \"nwn5e_test_emptied\", n);",
      id);
  const int emptied = engine::GetLocalInt(creature, "nwn5e_test_emptied");
  RunScriptChunk("DeleteLocalInt(OBJECT_SELF, \"nwn5e_test_emptied\");", id);
  Log("test: 0x%08X inventory emptied for the profile's items: %d item(s) (plot items, creature slots and gold kept)",
      id, emptied);
  return "  inventory: emptied (" + std::to_string(emptied) + " item(s); plot items and gold kept), then the profile's";
}

// #102: a rebuilt character rested, as after a Long Rest - ForceRest, whose end
// every use pool listens to (rest.h) - with the rest clock held still. #135: and
// no 16-hour wait after it (the profile's own Rest may follow at once).
std::string RestAfterRebuild(uint32_t id) {
  const bool clock = g_config.rest_clock;
  g_config.rest_clock = false;
  RunScriptChunk("ForceRest(OBJECT_SELF);", id);
  g_config.rest_clock = clock;
  ClearLongRestWait(CreatureById(id));
  Log("test: 0x%08X rested after the rebuild (ForceRest): every use, hit points and spells back", id);
  return "  rested: every use, hit points and spells back (as after a Long Rest)";
}

// A profile that builds a character starts from level 1: the line to show.
std::string ResetToLevelOne(void* stats, uint32_t id) {
  const int before = TotalLevel(stats);
  if (before <= 1) return "  level: 1 (a fresh start)";
  const uint32_t xp = Field<uint32_t>(stats, ee::kStatsExperience);
  RunScriptChunk("SetXP(OBJECT_SELF, 0);", id);
  const int after = TotalLevel(stats);
  if (after > 1) {
    SetField<uint32_t>(stats, ee::kStatsExperience, xp);  // no level lost: its XP back
    Log("test: 0x%08X reset to level 1 failed - still level %d after SetXP 0 (XP %u put back)", id, after, xp);
    return "  level: couldn't go down from " + std::to_string(before) + " (still " + std::to_string(after) +
           ") - the profile only adds levels";
  }
  Log("test: 0x%08X reset from level %d to 1 (SetXP 0)", id, before);
  return "  level: " + std::to_string(before) + " -> 1 (a fresh start), then the profile's";
}

// The switches a profile may set (rules::TestSwitchRange: their ranges), as
// g_config holds them. Their ini values are kept at start-up and put back by
// every !test <profile> before its own.
struct SwitchField {
  const char* name;
  int (*get)();
  void (*set)(int);
};

const SwitchField kSwitchFields[] = {
    {"attack_trace", [] { return g_config.debug_attack_trace ? 1 : 0; },
     [](int value) { g_config.debug_attack_trace = value != 0; }},
    {"attacks_per_round", [] { return g_config.debug_attacks_per_round; },
     [](int value) { g_config.debug_attacks_per_round = value; }},
    {"creature_hp_multiplier", [] { return g_config.debug_creature_hp_multiplier; },
     [](int value) { g_config.debug_creature_hp_multiplier = value; }},
    // #105: the HUD clock's spot while it's fitted over the compass (GUI units from the right / bottom edge).
    {"clock_x", [] { return ClockOffsetsForTests().from_right; },
     [](int value) { ClockOffsetsForTests().from_right = value; }},
    {"clock_y", [] { return ClockOffsetsForTests().from_bottom; },
     [](int value) { ClockOffsetsForTests().from_bottom = value; }},
    {"creature_min_hp", [] { return g_config.debug_creature_min_hp; },
     [](int value) { g_config.debug_creature_min_hp = value; }},
    // #130: the flask patches' house rule ([house_rules] flask_patches; read at each throw).
    {"flask_patches", [] { return g_config.flask_patches ? 1 : 0; },
     [](int value) { g_config.flask_patches = value != 0; }},
    // #39 level 3 build 2: the costly components' house rule ([house_rules] free_material_components; read at each
    // order) - 0 for a test of Revivify's 300 GP diamond, without an ini edit.
    {"free_material_components", [] { return g_config.free_material_components ? 1 : 0; },
     [](int value) { g_config.free_material_components = value != 0; }},
    // #11, 0.58.8: the push slides' times (no ini keys: their values here are the built-in ones).
    {"push_slide_delay_ms", [] { return PushSlideTimesForTests().fall_slide_delay_ms; },
     [](int value) { PushSlideTimesForTests().fall_slide_delay_ms = value; }},
    {"push_slide_ms", [] { return PushSlideTimesForTests().fall_slide_ms; },
     [](int value) { PushSlideTimesForTests().fall_slide_ms = value; }},
    {"rest_clock", [] { return g_config.rest_clock ? 1 : 0; }, [](int value) { g_config.rest_clock = value != 0; }},
    {"shove_slide_ms", [] { return PushSlideTimesForTests().shove_slide_ms; },
     [](int value) { PushSlideTimesForTests().shove_slide_ms = value; }},
};
constexpr size_t kSwitchCount = sizeof(kSwitchFields) / sizeof(kSwitchFields[0]);
int g_ini_switches[kSwitchCount] = {};

// Every switch back to its ini value, then the profile's: the lines to show.
std::vector<std::string> ApplySwitches(uint32_t id, const std::vector<rules::TestSwitch>& wanted) {
  std::string set, back;
  for (size_t i = 0; i < kSwitchCount; ++i) {
    int value = g_ini_switches[i];
    bool from_profile = false;
    for (const rules::TestSwitch& test_switch : wanted) {
      if (test_switch.name == kSwitchFields[i].name) {
        value = test_switch.value;
        from_profile = true;
      }
    }
    const std::string text = std::string(kSwitchFields[i].name) + "=" + std::to_string(value);
    if (from_profile) {
      set += (set.empty() ? "" : ", ") + text;
    } else if (kSwitchFields[i].get() != value) {
      back += (back.empty() ? "" : ", ") + text;
    }
    kSwitchFields[i].set(value);
  }
  std::vector<std::string> lines;
  if (!set.empty()) {
    lines.push_back("  switches for this session: " + set + " (the ini's come back with the next !test <profile>)");
  }
  if (!back.empty()) lines.push_back("  switches back to the ini's: " + back);
  if (!set.empty() || !back.empty()) {
    Log("test: 0x%08X switches set %s; back to the ini's %s", id, set.empty() ? "none" : set.c_str(),
        back.empty() ? "none" : back.c_str());
  }
  return lines;
}

// "!test" alone: the profiles in data\tests, each with its `name` line.
std::vector<std::string> ListProfiles() {
  const std::wstring folder = DllDirectory() + L"\\data\\tests";
  std::vector<std::pair<std::string, std::string>> profiles;  // (profile, what it is for)
  WIN32_FIND_DATAW found;
  HANDLE handle = FindFirstFileW((folder + L"\\*.txt").c_str(), &found);
  if (handle != INVALID_HANDLE_VALUE) {
    do {
      const std::wstring file = found.cFileName;
      if (file.size() <= 4 || _wcsicmp(file.c_str() + file.size() - 4, L".txt") != 0) continue;
      std::string profile;
      for (wchar_t c : file.substr(0, file.size() - 4)) profile += c < 128 ? static_cast<char>(c) : '?';
      profile = Lower(profile);
      if (!rules::IsTestProfileName(profile)) continue;
      std::string text;
      ReadTextFile(folder + L"\\" + file, &text);
      profiles.push_back({profile, rules::ParseTestProfile(text).name});
    } while (FindNextFileW(handle, &found));
    FindClose(handle);
  }
  if (profiles.empty()) return {"nwn5e: !test - no profiles in data\\tests next to nwn5e.dll."};
  std::sort(profiles.begin(), profiles.end());
  std::vector<std::string> lines = {"nwn5e: !test <profile> - sets you up for a test (data\\tests\\<profile>.txt):"};
  for (const auto& profile : profiles) {
    lines.push_back("  " + profile.first + (profile.second.empty() ? "" : " - " + profile.second));
  }
  return lines;
}

std::vector<std::string> TestCommand(void* creature, const std::string& args) {
  void* stats = StatsOf(creature);
  if (!stats) return {};
  const std::string name = Lower(Trim(args));
  if (name.empty()) return ListProfiles();
  if (!rules::IsTestProfileName(name)) {
    return {"nwn5e: !test <profile> - letters, digits, '-' and '_' (!test alone lists the profiles)."};
  }
  const std::wstring path = DllDirectory() + L"\\data\\tests\\" + std::wstring(name.begin(), name.end()) + L".txt";
  std::string text;
  if (!ReadTextFile(path, &text)) {
    return {"nwn5e: !test - no profile \"" + name + "\" (data\\tests\\" + name + ".txt); !test alone lists them."};
  }
  const rules::TestProfile profile = rules::ParseTestProfile(text);
  if (!profile.errors.empty()) {
    std::vector<std::string> lines = {"nwn5e: !test " + name + " - data\\tests\\" + name +
                                      ".txt has errors, nothing applied:"};
    for (const std::string& error : profile.errors) lines.push_back("  " + error);
    return lines;
  }
  const uint32_t id = ObjectIdOf(stats);
  std::vector<std::string> lines = {"nwn5e: !test " + name +
                                    (profile.name.empty() ? std::string() : " - " + profile.name)};
  // 1. Species: the race and its model.
  if (profile.race >= 0) {
    SetField<uint16_t>(stats, ee::kStatsRace, static_cast<uint16_t>(profile.race));
    RunScriptChunk(("SetCreatureAppearanceType(OBJECT_SELF, " + std::to_string(profile.race) + ");").c_str(), id);
    // The size the weapon, perception and shove rules read (a gnome's or a halfling's is Small).
    SetField<int32_t>(creature, ee::kCreatureSize,
                      profile.race == 2 || profile.race == 3 ? ee::kCreatureSizeSmall : ee::kCreatureSizeMedium);
    lines.push_back(std::string("  species: ") + kRaceNames[profile.race]);
  }
  // 1a. A profile that builds a character starts from level 1, and out of a Rage (#96).
  if (rules::TestProfileBuildsCharacter(profile)) {
    RememberQuickbarForRebuild(creature);  // #102: its buttons back in their slots after the rebuild
    EndRageOnRebuild(creature);
    EndFamiliarOnRebuild(creature);
    lines.push_back(ResetToLevelOne(stats, id));
  }
  // 1a'. The profile's scores before the levels: a new class needs 13 in its main ability (CM2).
  if (profile.has_abilities) SetTestAbilityScores(creature, profile.abilities);
  // 1b. The first class swapped (before the levels, which may then add some in it).
  if (profile.swap_class >= 0) lines.push_back(SwapFirstClass(stats, profile.swap_class));
  // 2. Level: the XP for it, then the engine's own level-ups in the class.
  if (profile.nwn_class >= 0 && profile.level > 0) lines.push_back(AddLevels(stats, profile.nwn_class, profile.level));
  // 2a. More classes (`levels`), each up to its level.
  for (const rules::TestLevels& more : profile.levels) lines.push_back(AddLevels(stats, more.nwn_class, more.level));
  // 2b. Experience only: the level-up screen makes the levels.
  if (profile.xp > 0) {
    RaiseXp(stats, static_cast<uint32_t>(profile.xp));
    lines.push_back("  xp: " + std::to_string(profile.xp) + " (level up on the level-up screen)");
  }
  // 2b'. #47 1c: a built character's Wizard a generalist with no school kept - or the profile's specialist (the
  // feature sync makes it a generalist in faithful).
  if (rules::TestProfileBuildsCharacter(profile)) {
    const std::string school = SetWizardSchoolForTest(creature, stats, profile.school > 0 ? profile.school : 0);
    if (profile.school > 0) lines.push_back(school);
  }
  // 2c. A Fighting Style without a class that has the feature (one left from a swapped Fighter) goes.
  const std::string styles = DropFightingStyles(stats);
  if (!styles.empty()) lines.push_back(styles);
  // 3. Ability scores (through the ability sync) - again, after the levels' own increases.
  if (profile.has_abilities) {
    SetTestAbilityScores(creature, profile.abilities);
    char scores[80];
    sprintf_s(scores, "  abilities: Str %d Dex %d Con %d Int %d Wis %d Cha %d", profile.abilities[0],
              profile.abilities[1], profile.abilities[2], profile.abilities[3], profile.abilities[4],
              profile.abilities[5]);
    lines.push_back(scores);
  }
  // 4. Feats.
  std::string added, unknown;
  for (const std::string& name : profile.feats) {
    const int feat = FeatByName(name);
    if (feat < 0) {
      unknown += (unknown.empty() ? "" : ", ") + name;
      continue;
    }
    if (!engine::HasFeat(stats, feat)) engine::AddFeat(stats, feat);
    added += (added.empty() ? "" : ", ") + name;
  }
  if (!added.empty()) lines.push_back("  feats: " + added);
  if (!unknown.empty()) lines.push_back("  unknown feats (skipped): " + unknown);
  // 4b. The inventory emptied first (#103), so a profile run again doesn't pile up its items.
  if (rules::TestProfileEmptiesInventory(profile)) lines.push_back(EmptyInventoryForTest(creature, id));
  // 5. Items, equipped where asked: each in its own slot (#109; the tools session, for #108's !test anims - a
  // cloak went to the right hand) - armour to the chest, a cloak, helmet, boots, gloves or bracers, belt,
  // amulet to theirs, a ring to the right hand's (the next to the left), arrows / bolts / bullets to theirs,
  // shields and "offhand" to the left hand, the rest to the right.
  RunScriptChunk("DeleteLocalInt(OBJECT_SELF, \"nwn5e_test_ring\");", id);
  for (const rules::TestItem& item : profile.items) {
    char code[1600];
    sprintf_s(code,
              "object o = CreateItemOnObject(\"%s\", OBJECT_SELF, %d);"
              " if (!GetIsObjectValid(o)) { SendMessageToPC(OBJECT_SELF, \"nwn5e: !test - no item blueprint %s\"); return; }"
              " if (%d) { int b = GetBaseItemType(o); int slot = INVENTORY_SLOT_RIGHTHAND;"
              " if (b == BASE_ITEM_ARMOR) slot = INVENTORY_SLOT_CHEST;"
              " else if (b == BASE_ITEM_CLOAK) slot = INVENTORY_SLOT_CLOAK;"
              " else if (b == BASE_ITEM_HELMET) slot = INVENTORY_SLOT_HEAD;"
              " else if (b == BASE_ITEM_BOOTS) slot = INVENTORY_SLOT_BOOTS;"
              " else if (b == BASE_ITEM_GLOVES || b == BASE_ITEM_BRACER) slot = INVENTORY_SLOT_ARMS;"
              " else if (b == BASE_ITEM_BELT) slot = INVENTORY_SLOT_BELT;"
              " else if (b == BASE_ITEM_AMULET) slot = INVENTORY_SLOT_NECK;"
              " else if (b == BASE_ITEM_RING) { if (GetLocalInt(OBJECT_SELF, \"nwn5e_test_ring\")) slot = INVENTORY_SLOT_LEFTRING;"
              " else { slot = INVENTORY_SLOT_RIGHTRING; SetLocalInt(OBJECT_SELF, \"nwn5e_test_ring\", 1); } }"
              " else if (b == BASE_ITEM_ARROW) slot = INVENTORY_SLOT_ARROWS;"
              " else if (b == BASE_ITEM_BOLT) slot = INVENTORY_SLOT_BOLTS;"
              " else if (b == BASE_ITEM_BULLET) slot = INVENTORY_SLOT_BULLETS;"
              " else if (%d || b == BASE_ITEM_SMALLSHIELD || b == BASE_ITEM_LARGESHIELD || b == BASE_ITEM_TOWERSHIELD)"
              " slot = INVENTORY_SLOT_LEFTHAND;"
              " AssignCommand(OBJECT_SELF, ActionEquipItem(o, slot)); }",
              item.blueprint.c_str(), item.stack, item.blueprint.c_str(), item.equip ? 1 : 0, item.offhand ? 1 : 0);
    RunScriptChunk(code, id);
  }
  RunScriptChunk("DeleteLocalInt(OBJECT_SELF, \"nwn5e_test_ring\");", id);
  if (!profile.items.empty()) {
    std::string names;
    for (const rules::TestItem& item : profile.items) {
      names += (names.empty() ? "" : ", ") + item.blueprint + (item.stack > 1 ? " x" + std::to_string(item.stack) : "") +
               (item.equip ? " (equipped)" : "");
    }
    lines.push_back("  items: " + names);
  }
  // 5b. A built character's quickbar: nwn5e's actions placed afresh, on empty slots.
  if (rules::TestProfileBuildsCharacter(profile)) {
    ForgetQuickbarPlacements(creature);
    lines.push_back("  quickbar: nwn5e's class actions go back on empty slots; an old class's come off in a few "
                    "seconds");
  }
  // 6. Test switches for this session: the ini's values back, then the profile's.
  for (const std::string& line : ApplySwitches(id, profile.switches)) lines.push_back(line);
  // 6a. A built 2024 caster's lists start empty, the Prepare spells window opening (#36; 0.75.1) - or set to the
  // profile's spells, the window shut (#169).
  if (rules::TestProfileBuildsCharacter(profile)) {
    for (const std::string& line : PrepareSpellsReset(creature, profile.spells, profile.spellbook, profile.savant)) {
      lines.push_back(line);
    }
  }
  // 6b. A built character starts rested (#102) - and with the profile's spells set, that rest opens no window
  // (#169, 0.99.71: its RestDone did, 0.1 s after the lists were set).
  if (rules::TestProfileBuildsCharacter(profile)) {
    lines.push_back(RestAfterRebuild(id));
    if (!profile.spells.empty() || !profile.spellbook.empty()) PrepareSpellsKeepShut(creature);
  }
  // 7. What the profile can't do itself.
  for (const std::string& note : profile.notes) lines.push_back("  note: " + note);
  Log("test: 0x%08X applied data\\tests\\%s.txt (%s)", id, name.c_str(), profile.name.c_str());
  return lines;
}

}  // namespace

void InstallTestCommands() {
  if (!g_config.debug_test_commands) return;
  for (size_t i = 0; i < kSwitchCount; ++i) {
    g_ini_switches[i] = kSwitchFields[i].get();
    int low = 0, high = 0;
    if (!rules::TestSwitchRange(kSwitchFields[i].name, &low, &high)) {
      Log("note: !test switch %s has no range in rules::TestSwitchRange (a profile can't set it)",
          kSwitchFields[i].name);
    }
  }
  AddChatCommand("!give", &GiveCommand);
  AddChatCommand("!feat", &FeatCommand);
  AddChatCommand("!test", &TestCommand);
  AddChatCommand("!export", &ExportCommand);
  AddChatCommand("!spawn", &SpawnCommand);
  AddChatCommand("!prone", &ProneCommand);
  AddChatCommand("!save", &SaveCommand);
  AddChatCommand("!skill", &SkillCommand);
  AddChatCommand("!time", &TimeCommand);
  AddChatCommand("!gold", &GoldCommand);
  AddChatCommand("!fear", &FearCommand);
  AddChatCommand("!castat", &CastAtCommand);  // #39 2a build 2c
  AddChatCommand("!weather", &WeatherCommand);  // #39 level 3 build 2
  AddChatCommand("!petrify", &PetrifyCommand);  // #4
  AddChatCommand("!reflex", &ReflexCommand);
  AddChatCommand("!level", &LevelCommand);
  AddChatCommand("!go", &GoCommand);        // #156
  AddChatCommand("!reset", &ResetCommand);  // #156
  AddChatCommand("!los", &LosCommand);      // #166's research step
  AddChatCommand("!maskproof", &MaskProofCommand);  // #184's spike (it says so while [debug] mask_proof is off)
  AddChatCommand("!beamproof", &BeamProofCommand);  // #186's spike (it says so while [debug] beam_proof is off)
  Log("config: [debug] test_commands=1 - !test [profile] (data\\tests), !give <blueprint>, !feat add / remove <feat>, "
      "!export, !spawn <blueprint> [ally | neutral] [counter] [corpse], !prone [s], !save <ability> <dc>, !skill <skill> <dc>, !reflex <dc> <damage>, "
      "!level <n> [class], !time [hours], !fear [charm] [s], !go <field | hall | dark | cover_...>, !reset, !los [tag], "
      "!castat <spell row> [self | slot | dead], !weather <rain | snow | clear | area>, !petrify, !maskproof [off] (with mask_proof=1), !beamproof (with beam_proof=1)");
}
