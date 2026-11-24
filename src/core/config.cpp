#include "config.h"

#include <windows.h>
#include <stdio.h>

#include "log.h"

Config g_config;

namespace {

bool ReadBool(const wchar_t* ini, const wchar_t* key, bool fallback, const wchar_t* section = L"rules") {
  return GetPrivateProfileIntW(section, key, fallback ? 1 : 0, ini) != 0;
}

// A faithful / nwn / off key (PLAN.md "Modes"); empty or missing -> fallback.
rules::RuleVariant ReadVariant(const wchar_t* ini, const wchar_t* key, rules::RuleVariant fallback) {
  wchar_t wide[32] = {};
  GetPrivateProfileStringW(L"rules", key, L"", wide, 32, ini);
  char text[32] = {};
  for (int i = 0; i < 31 && wide[i]; ++i) text[i] = wide[i] < 128 ? static_cast<char>(wide[i]) : '?';
  return rules::ParseRuleVariant(text, fallback);
}

const char* VariantName(rules::RuleVariant variant) {
  switch (variant) {
    case rules::RuleVariant::kFaithful:
      return "faithful";
    case rules::RuleVariant::kNwn:
      return "nwn";
    default:
      return "off";
  }
}

}  // namespace

wchar_t g_ini_path[MAX_PATH] = L"";

const wchar_t* ConfigPath() { return g_ini_path; }

void ConfigLoad(const wchar_t* directory) {
  wchar_t ini[MAX_PATH];
  swprintf_s(ini, L"%s\\nwn5e.ini", directory);
  wcscpy_s(g_ini_path, ini);
  g_config.mode = ReadVariant(ini, L"mode", g_config.mode);
  g_config.crit_nat20_only = ReadBool(ini, L"crit_nat20_only", g_config.crit_nat20_only);
  g_config.crit_no_confirmation = ReadBool(ini, L"crit_no_confirmation", g_config.crit_no_confirmation);
  g_config.crit_double_damage = ReadBool(ini, L"crit_double_damage", g_config.crit_double_damage);
  g_config.crit_dice_only = ReadBool(ini, L"crit_dice_only", g_config.crit_dice_only);
  g_config.crits_against_players = ReadBool(ini, L"crits_against_players", g_config.crits_against_players);
  g_config.log_attacks = ReadBool(ini, L"log_attacks", g_config.log_attacks);
  g_config.attack_proficiency = ReadBool(ini, L"attack_proficiency", g_config.attack_proficiency);
  g_config.creature_ac_by_cr = ReadBool(ini, L"creature_ac_by_cr", g_config.creature_ac_by_cr);
  g_config.extra_attack = ReadBool(ini, L"extra_attack", g_config.extra_attack);
  g_config.advantage_disadvantage = ReadBool(ini, L"advantage_disadvantage", g_config.advantage_disadvantage);
  g_config.retarget_remaining_attacks =
      ReadBool(ini, L"retarget_remaining_attacks", g_config.retarget_remaining_attacks);
  g_config.ranged_retarget_range = GetPrivateProfileIntW(L"rules", L"ranged_retarget_range", 40, ini);
  g_config.npc_bonus_repeat_base =
      GetPrivateProfileIntW(L"rules", L"npc_bonus_repeat_base", g_config.npc_bonus_repeat_base, ini);  // #39 2 1b
  g_config.npc_bonus_repeat_per_mod =
      GetPrivateProfileIntW(L"rules", L"npc_bonus_repeat_per_mod", g_config.npc_bonus_repeat_per_mod, ini);
  g_config.racial_combat_bonuses = ReadVariant(ini, L"racial_combat_bonuses", g_config.mode);
  g_config.two_weapon_fighting = ReadVariant(ini, L"two_weapon_fighting", g_config.mode);
  g_config.two_handed_strength = ReadVariant(ini, L"two_handed_strength", g_config.mode);
  g_config.opportunity_attacks = ReadVariant(ini, L"opportunity_attacks", g_config.mode);
  g_config.conditions = ReadVariant(ini, L"conditions", g_config.mode);
  g_config.weapon_mastery = ReadVariant(ini, L"weapon_mastery", g_config.mode);
  g_config.saves = ReadVariant(ini, L"saves", g_config.mode);
  g_config.skills = ReadVariant(ini, L"skills", g_config.mode);
  g_config.perception = ReadVariant(ini, L"perception", g_config.mode);
  g_config.hiding_needs_15 = ReadBool(ini, L"hiding_needs_15", g_config.hiding_needs_15);
  g_config.found_up_close = ReadBool(ini, L"found_up_close", g_config.found_up_close);
  g_config.alert_creatures_search = ReadBool(ini, L"alert_creatures_search", g_config.alert_creatures_search);
  g_config.hiders_need_search = ReadBool(ini, L"hiders_need_search", g_config.hiders_need_search);
  g_config.vision_cone = GetPrivateProfileIntW(L"rules", L"vision_cone", g_config.vision_cone, ini);
  g_config.cone_walls = ReadBool(ini, L"cone_walls", g_config.cone_walls);
  g_config.cone_light = ReadBool(ini, L"cone_light", g_config.cone_light);
  g_config.cover_objects = ReadBool(ini, L"cover_objects", g_config.cover_objects);
  g_config.cover_tiles = ReadBool(ini, L"cover_tiles", g_config.cover_tiles);
  g_config.spell_mask = ReadBool(ini, L"spell_mask", g_config.spell_mask);
  g_config.attack_ends_hiding = ReadBool(ini, L"attack_ends_hiding", g_config.attack_ends_hiding);
  g_config.emergency_search = ReadBool(ini, L"emergency_search", g_config.emergency_search);
  g_config.emergency_search_glance_ms =
      GetPrivateProfileIntW(L"rules", L"emergency_search_glance_ms", g_config.emergency_search_glance_ms, ini);
  g_config.emergency_search_alert_metres =
      GetPrivateProfileIntW(L"rules", L"emergency_search_alert_metres", g_config.emergency_search_alert_metres, ini);
  g_config.emergency_search_fade_seconds =
      GetPrivateProfileIntW(L"rules", L"emergency_search_fade_seconds", g_config.emergency_search_fade_seconds, ini);
  g_config.search_cone = GetPrivateProfileIntW(L"rules", L"search_cone", g_config.search_cone, ini);
  g_config.search_glance_min_degrees =
      GetPrivateProfileIntW(L"rules", L"search_glance_min_degrees", g_config.search_glance_min_degrees, ini);
  g_config.search_glance_max_degrees =
      GetPrivateProfileIntW(L"rules", L"search_glance_max_degrees", g_config.search_glance_max_degrees, ini);
  g_config.search_glance_min_ms =
      GetPrivateProfileIntW(L"rules", L"search_glance_min_ms", g_config.search_glance_min_ms, ini);
  g_config.search_glance_max_ms =
      GetPrivateProfileIntW(L"rules", L"search_glance_max_ms", g_config.search_glance_max_ms, ini);
  g_config.idle_look = ReadBool(ini, L"idle_look", g_config.idle_look);
  g_config.idle_look_min_seconds =
      GetPrivateProfileIntW(L"rules", L"idle_look_min_seconds", g_config.idle_look_min_seconds, ini);
  g_config.idle_look_max_seconds =
      GetPrivateProfileIntW(L"rules", L"idle_look_max_seconds", g_config.idle_look_max_seconds, ini);
  g_config.idle_look_min_degrees =
      GetPrivateProfileIntW(L"rules", L"idle_look_min_degrees", g_config.idle_look_min_degrees, ini);
  g_config.idle_look_max_degrees =
      GetPrivateProfileIntW(L"rules", L"idle_look_max_degrees", g_config.idle_look_max_degrees, ini);
  g_config.idle_look_hold = GetPrivateProfileIntW(L"rules", L"idle_look_hold", g_config.idle_look_hold, ini);
  g_config.found_ends_hiding = ReadBool(ini, L"found_ends_hiding", g_config.found_ends_hiding);
  g_config.stealth_light = ReadBool(ini, L"stealth_light", g_config.stealth_light);
  g_config.stealth_ghost = ReadBool(ini, L"stealth_ghost", g_config.stealth_ghost);
  g_config.stealth_outline = ReadBool(ini, L"stealth_outline", g_config.stealth_outline);
  g_config.light_gem = ReadBool(ini, L"light_gem", g_config.light_gem);
  g_config.henchmen_follow_stealth = ReadBool(ini, L"henchmen_follow_stealth", g_config.henchmen_follow_stealth);
  g_config.light_sources = ReadBool(ini, L"light_sources", g_config.light_sources);
  g_config.map_light = GetPrivateProfileIntW(L"rules", L"map_light", g_config.map_light, ini);
  g_config.fill_follows_lights = ReadBool(ini, L"fill_follows_lights", g_config.fill_follows_lights);
  g_config.torch_flame_up = ReadBool(ini, L"torch_flame_up", g_config.torch_flame_up);
  g_config.torch_flame_life_ms = GetPrivateProfileIntW(L"rules", L"torch_flame_life_ms", g_config.torch_flame_life_ms, ini);
  g_config.torch_flame_rise = GetPrivateProfileIntW(L"rules", L"torch_flame_rise", g_config.torch_flame_rise, ini);
  g_config.map_tile_dim = ReadBool(ini, L"map_tile_dim", g_config.map_tile_dim);
  g_config.spell_attacks = ReadVariant(ini, L"spell_attacks", g_config.mode);
  g_config.concentration = ReadVariant(ini, L"concentration", g_config.mode);
  g_config.knockdown = ReadVariant(ini, L"knockdown", g_config.mode);
  g_config.initiative = ReadVariant(ini, L"initiative", g_config.mode);
  g_config.nwn_only_skills = ReadVariant(ini, L"nwn_only_skills", g_config.mode);
  g_config.progression = ReadVariant(ini, L"progression", g_config.mode);
  g_config.multiclass = ReadVariant(ini, L"multiclass", g_config.mode);
  g_config.alignment = ReadVariant(ini, L"alignment", g_config.mode);
  g_config.hit_points = ReadVariant(ini, L"hit_points", g_config.mode);
  g_config.feat_cadence = ReadVariant(ini, L"feat_cadence", g_config.mode);
  g_config.ability_scores = ReadVariant(ini, L"ability_scores", g_config.mode);
  g_config.class_features = ReadVariant(ini, L"class_features", g_config.mode);
  g_config.species = ReadVariant(ini, L"species", g_config.mode);
  g_config.feats = ReadVariant(ini, L"feats", g_config.mode);
  g_config.starting_equipment = ReadVariant(ini, L"starting_equipment", g_config.mode);
  g_config.size = ReadVariant(ini, L"size", g_config.mode);
  g_config.carrying = ReadVariant(ini, L"carrying", g_config.mode);
  g_config.armor = ReadVariant(ini, L"armor", g_config.mode);
  g_config.quickbar = ReadVariant(ini, L"quickbar", g_config.mode);
  g_config.finesse = ReadVariant(ini, L"finesse", g_config.mode);
  g_config.rests = ReadVariant(ini, L"rests", g_config.mode);
  g_config.actions = ReadVariant(ini, L"actions", g_config.mode);
  // The house rules (#130): [house_rules], each off by default; Help's first key, in [rules], still read.
  g_config.help_house_rule = ReadBool(ini, L"help_house_rule", g_config.help_house_rule);       // #56
  g_config.help_house_rule = ReadBool(ini, L"help", g_config.help_house_rule, L"house_rules");  // #130
  g_config.flask_patches = ReadBool(ini, L"flask_patches", g_config.flask_patches, L"house_rules");
  g_config.long_rest_any_time = ReadBool(ini, L"long_rest_any_time", g_config.long_rest_any_time, L"house_rules");
  g_config.free_material_components =
      ReadBool(ini, L"free_material_components", g_config.free_material_components, L"house_rules");  // #38
  g_config.summon_creature = ReadBool(ini, L"summon_creature", g_config.summon_creature, L"house_rules");  // #39
  g_config.plot_dressing_breakable =
      ReadBool(ini, L"plot_dressing_breakable", g_config.plot_dressing_breakable, L"house_rules");  // #172
  g_config.areas_fill_around = ReadBool(ini, L"areas_fill_around", g_config.areas_fill_around, L"house_rules");  // #184
  g_config.grenades = ReadVariant(ini, L"grenades", g_config.mode);                         // #124
  g_config.spellcasting = ReadVariant(ini, L"spellcasting", g_config.mode);                 // #36
  g_config.rest_clock = ReadBool(ini, L"rest_clock", g_config.rest_clock);
  g_config.dying = ReadVariant(ini, L"dying", g_config.mode);
  g_config.death_save_aura_vfx =
      GetPrivateProfileIntW(L"rules", L"death_save_aura_vfx", g_config.death_save_aura_vfx, ini);
  g_config.death_save_stable_vfx =
      GetPrivateProfileIntW(L"rules", L"death_save_stable_vfx", g_config.death_save_stable_vfx, ini);
  g_config.death_save_success_vfx =
      GetPrivateProfileIntW(L"rules", L"death_save_success_vfx", g_config.death_save_success_vfx, ini);
  g_config.death_save_failure_vfx =
      GetPrivateProfileIntW(L"rules", L"death_save_failure_vfx", g_config.death_save_failure_vfx, ini);
  g_config.death_save_nat1_vfx =
      GetPrivateProfileIntW(L"rules", L"death_save_nat1_vfx", g_config.death_save_nat1_vfx, ini);
  g_config.death_save_nat20_vfx =
      GetPrivateProfileIntW(L"rules", L"death_save_nat20_vfx", g_config.death_save_nat20_vfx, ini);
  g_config.death_save_marker = ReadBool(ini, L"death_save_marker", g_config.death_save_marker);
  g_config.exhaustion_look = ReadBool(ini, L"exhaustion_look", g_config.exhaustion_look);
  g_config.low_hp_bleed = ReadBool(ini, L"low_hp_bleed", g_config.low_hp_bleed);
  g_config.bleed_percent = GetPrivateProfileIntW(L"rules", L"bleed_percent", g_config.bleed_percent, ini);
  g_config.animation_recipes = ReadBool(ini, L"animation_recipes", g_config.animation_recipes);
  g_config.stealth_crouch = ReadBool(ini, L"stealth_crouch", g_config.stealth_crouch);
  g_config.drive_backward_fix = ReadBool(ini, L"drive_backward_fix", g_config.drive_backward_fix);
  g_config.stuck_layer_fix = ReadBool(ini, L"stuck_layer_fix", g_config.stuck_layer_fix);
  g_config.radial_hide_self_feats = ReadBool(ini, L"radial_hide_self_feats", g_config.radial_hide_self_feats);
  g_config.radial = ReadVariant(ini, L"radial", g_config.mode);  // #126
  g_config.radial_retarget = ReadBool(ini, L"radial_retarget", g_config.radial_retarget);
  g_config.stealth_marker = ReadBool(ini, L"stealth_marker", g_config.stealth_marker);
  g_config.stealth_rings = GetPrivateProfileIntW(L"rules", L"stealth_rings", g_config.stealth_rings, ini);
  g_config.heard_investigates = ReadBool(ini, L"heard_investigates", g_config.heard_investigates);
  g_config.short_rest_vfx = GetPrivateProfileIntW(L"rules", L"short_rest_vfx", g_config.short_rest_vfx, ini);
  g_config.short_rest_vfx_scale =
      GetPrivateProfileIntW(L"rules", L"short_rest_vfx_scale", g_config.short_rest_vfx_scale, ini);
  g_config.served_data = ReadBool(ini, L"served_data", g_config.served_data);
  g_config.resume_attack_after_potion =
      ReadBool(ini, L"resume_attack_after_potion", g_config.resume_attack_after_potion);
  g_config.debug_every_hit_crits = ReadBool(ini, L"every_hit_crits", g_config.debug_every_hit_crits, L"debug");
  g_config.debug_combat_breakdown = ReadBool(ini, L"combat_breakdown", g_config.debug_combat_breakdown, L"debug");
  g_config.debug_attacks_per_round = GetPrivateProfileIntW(L"debug", L"attacks_per_round", 0, ini);
  g_config.debug_creature_ac = GetPrivateProfileIntW(L"debug", L"creature_ac", 0, ini);
  g_config.debug_creature_hp_multiplier = GetPrivateProfileIntW(L"debug", L"creature_hp_multiplier", 0, ini);
  g_config.debug_creature_min_hp = GetPrivateProfileIntW(L"debug", L"creature_min_hp", 0, ini);
  g_config.debug_attack_trace = ReadBool(ini, L"attack_trace", g_config.debug_attack_trace, L"debug");
  g_config.debug_players_poisoned = ReadBool(ini, L"players_poisoned", g_config.debug_players_poisoned, L"debug");
  g_config.debug_served_data_probe =
      ReadBool(ini, L"served_data_probe", g_config.debug_served_data_probe, L"debug");
  g_config.debug_nui_test = ReadBool(ini, L"nui_test", g_config.debug_nui_test, L"debug");
  g_config.debug_client_nui_test = ReadBool(ini, L"client_nui_test", g_config.debug_client_nui_test, L"debug");
  // test_commands (give_command: its earlier name, still read).
  g_config.debug_test_commands = ReadBool(ini, L"test_commands", g_config.debug_test_commands, L"debug") ||
                                 ReadBool(ini, L"give_command", false, L"debug");
  g_config.debug_mask_proof = ReadBool(ini, L"mask_proof", g_config.debug_mask_proof, L"debug");
  g_config.debug_beam_proof = ReadBool(ini, L"beam_proof", g_config.debug_beam_proof, L"debug");
  Log("config: mode=%s crit_nat20_only=%d crit_no_confirmation=%d crit_double_damage=%d crit_dice_only=%d "
      "crits_against_players=%d log_attacks=%d",
      VariantName(g_config.mode), g_config.crit_nat20_only, g_config.crit_no_confirmation,
      g_config.crit_double_damage, g_config.crit_dice_only, g_config.crits_against_players, g_config.log_attacks);
  Log("config: attack_proficiency=%d creature_ac_by_cr=%d extra_attack=%d advantage_disadvantage=%d",
      g_config.attack_proficiency, g_config.creature_ac_by_cr, g_config.extra_attack,
      g_config.advantage_disadvantage);
  Log("config: retarget_remaining_attacks=%d ranged_retarget_range=%d m", g_config.retarget_remaining_attacks,
      g_config.ranged_retarget_range);
  Log("config: opportunity_attacks=%s resume_attack_after_potion=%d conditions=%s weapon_mastery=%s",
      VariantName(g_config.opportunity_attacks), g_config.resume_attack_after_potion,
      VariantName(g_config.conditions), VariantName(g_config.weapon_mastery));
  Log("config: racial_combat_bonuses=%s two_weapon_fighting=%s two_handed_strength=%s",
      VariantName(g_config.racial_combat_bonuses), VariantName(g_config.two_weapon_fighting),
      VariantName(g_config.two_handed_strength));
  Log("config: saves=%s skills=%s perception=%s spell_attacks=%s concentration=%s knockdown=%s initiative=%s "
      "nwn_only_skills=%s",
      VariantName(g_config.saves), VariantName(g_config.skills), VariantName(g_config.perception),
      VariantName(g_config.spell_attacks), VariantName(g_config.concentration), VariantName(g_config.knockdown),
      VariantName(g_config.initiative), VariantName(g_config.nwn_only_skills));
  Log("config: progression=%s multiclass=%s alignment=%s hit_points=%s feat_cadence=%s ability_scores=%s "
      "class_features=%s species=%s feats=%s starting_equipment=%s size=%s finesse=%s rests=%s rest_clock=%d "
      "dying=%s served_data=%d armor=%s quickbar=%s actions=%s grenades=%s",
      VariantName(g_config.progression), VariantName(g_config.multiclass), VariantName(g_config.alignment),
      VariantName(g_config.hit_points), VariantName(g_config.feat_cadence), VariantName(g_config.ability_scores),
      VariantName(g_config.class_features), VariantName(g_config.species), VariantName(g_config.feats),
      VariantName(g_config.starting_equipment), VariantName(g_config.size), VariantName(g_config.finesse),
      VariantName(g_config.rests), g_config.rest_clock, VariantName(g_config.dying), g_config.served_data,
      VariantName(g_config.armor), VariantName(g_config.quickbar), VariantName(g_config.actions),
      VariantName(g_config.grenades));
  Log("config: house rules: help=%d flask_patches=%d long_rest_any_time=%d free_material_components=%d "
      "summon_creature=%d plot_dressing_breakable=%d areas_fill_around=%d",
      g_config.help_house_rule, g_config.flask_patches, g_config.long_rest_any_time,
      g_config.free_material_components, g_config.summon_creature, g_config.plot_dressing_breakable,
      g_config.areas_fill_around);
  Log("config: spellcasting=%s radial=%s", VariantName(g_config.spellcasting), VariantName(g_config.radial));
  if (g_config.perception == rules::RuleVariant::kFaithful) {
    Log("config: hiding_needs_15=%d found_up_close=%d alert_creatures_search=%d hiders_need_search=%d vision_cone=%d "
        "cone_walls=%d found_ends_hiding=%d cover_objects=%d spell_mask=%d attack_ends_hiding=%d emergency_search=%d (%d "
        "ms, %d m, %d s)",
        g_config.hiding_needs_15, g_config.found_up_close, g_config.alert_creatures_search, g_config.hiders_need_search,
        g_config.vision_cone, g_config.cone_walls, g_config.found_ends_hiding, g_config.cover_objects, g_config.spell_mask,
        g_config.attack_ends_hiding, g_config.emergency_search, g_config.emergency_search_glance_ms,
        g_config.emergency_search_alert_metres, g_config.emergency_search_fade_seconds);
  }
  if (g_config.debug_players_poisoned) {
    Log("config: [debug] players_poisoned=1 - player characters count as poisoned for ability checks");
  }
  if (g_config.debug_every_hit_crits) Log("config: [debug] every_hit_crits=1 - every hit is a critical");
  if (g_config.debug_nui_test) Log("config: [debug] nui_test=1 - the NUI test window opens on arrival");
  if (g_config.debug_mask_proof) {
    Log("config: [debug] mask_proof=1 - !maskproof (with test_commands=1): the particle mask's proof (#184's spike)");
  }
  if (g_config.debug_beam_proof) {
    Log("config: [debug] beam_proof=1 - !beamproof (with test_commands=1): nwn5e's own beam model (#186's spike)");
  }
  if (g_config.debug_client_nui_test) Log("config: [debug] client_nui_test=1 - the client test window opens on the main menu");
  if (g_config.debug_combat_breakdown) Log("config: [debug] combat_breakdown=1 - the engine's own attack breakdown");
  if (g_config.debug_attacks_per_round > 0) {
    Log("config: [debug] attacks_per_round=%d - player characters make this many main-hand attacks",
        g_config.debug_attacks_per_round);
  }
  if (g_config.debug_creature_ac > 0) {
    Log("config: [debug] creature_ac=%d - every non-player creature has this AC", g_config.debug_creature_ac);
  }
  if (g_config.debug_creature_hp_multiplier > 1 || g_config.debug_creature_min_hp > 0) {
    Log("config: [debug] creature_hp_multiplier=%d creature_min_hp=%d - applied when your party first attacks a "
        "creature", g_config.debug_creature_hp_multiplier, g_config.debug_creature_min_hp);
  }
  if (g_config.debug_attack_trace) Log("config: [debug] attack_trace=1 - round setup and PC attack rolls logged");
}
