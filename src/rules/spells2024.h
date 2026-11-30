#pragma once

#include <stdint.h>

#include <string>
#include <vector>

#include "rules/cover.h"
#include "rules/grapple.h"  // FeetToMetres
#include "rules/saves.h"

// #39 Part 2a (owner, 2026-11-09: "go A, level by level", then "A on all, but mark featherfall for later removal"),
// `spellcasting` faithful: SRD 5.2.1's levelled spells, cast by core/rules_spells2024.cpp. Build 1a: the level 1
// damage and healing spells - Burning Hands, Magic Missile, Guiding Bolt, Inflict Wounds, Ray of Sickness, Cure
// Wounds, False Life, Dissonant Whispers, Thunderwave, Ice Knife. Their numbers, their areas and their upcasting.
// Build 1b (owner, 2026-11-09: "go for 1b"): Healing Word (a Bonus Action spell that spends a slot), Chromatic Orb
// (a damage-type menu, its orb leaping on matching dice), Heroism (Concentration: Temporary Hit Points each turn).
// Build 2a (owner, 2026-11-10: "go for build 2"): the buffs - Bless, Bane, Shield of Faith, Mage Armor, Divine
// Favor, Protection from Evil and Good, Sanctuary, Expeditious Retreat, Longstrider, Hunter's Mark.
// Build 2b (owner, 2026-11-12: "2a accepted, go for 2b"): conditions on creatures - Command, Charm Person, Animal
// Friendship, Hideous Laughter, Color Spray, Sleep.
// Build 2c (owner, 2026-11-12: "2b accepted, go for 2c"): the areas - Entangle, Grease, Faerie Fire, Fog Cloud.
// Build 3 (owner, 2026-11-12: "2c accepted, go for 3"): reactions and smites - Shield, Feather Fall, Divine Smite,
// Searing Smite, Ensnaring Strike.

namespace rules {

enum class SpellEffect2024 {
  kSpellAttack,         // a spell attack: its dice on a hit, twice the dice on a Critical Hit
  kSave,                // a saving throw: its dice on a failure; half (rounded down) on a success if `half_on_save`
  kDarts,               // Magic Missile: darts that always hit, each its own damage
  kHealing,             // Hit Points regained: its dice + the spellcasting ability modifier
  kTemporaryHitPoints,  // False Life: its dice + `flat`
  kBuff,                // Heroism: no roll
  kCondition,           // build 2b: a condition on creatures - a save, no damage
  kArea,                // build 2c: an area that lasts (its creatures' saves at the cast, its terrain after)
  kReaction,            // build 3: taken by its trigger (Shield), or a visual and a line (Feather Fall)
  kSmite,               // build 3: armed by the cast, paid and delivered by the next qualifying hit
  kUtility,             // build 4: detection and utility - its own effect, no damage
};

enum class SpellShape2024 {
  kOne,             // one creature
  kCone,            // a Cone from the caster toward the point aimed at, `feet` long
  kCubeFromCaster,  // a Cube with one face on the caster, toward the point aimed at, `feet` on a side
  kSphere,          // a Sphere centred on the point aimed at, `feet` its radius (Sleep)
  kSquare,          // a square on the ground centred on the point aimed at, `feet` on a side (a Cube's: its floor)
  kLine,            // a Line from the caster toward the point aimed at, `feet` long (level 3's Lightning Bolt)
  kEmanation,       // an Emanation round the caster, `feet` from it, moving with it (level 3's Spirit Guardians)
};

struct Spell2024 {
  int row = -1;              // spells.2da
  const char* name = "";
  const char* script = "";   // its ImpactScript (core/rules_spells2024.cpp runs it)
  int level = 1;
  SpellEffect2024 effect = SpellEffect2024::kSave;
  bool melee = false;        // a Touch spell
  Ability save = Ability::kDexterity;
  bool half_on_save = false;
  int dice = 0;              // per target (Magic Missile: per dart)
  int die = 0;
  int flat = 0;              // + flat (Magic Missile's dart, False Life)
  int upcast_dice = 0;       // dice more for each slot level above `level`
  int upcast_flat = 0;       // False Life: 5 more for each slot level above 1
  uint32_t damage_type = 0;  // the engine's damage type (cantrips.h's constants; 0: none)
  SpellShape2024 shape = SpellShape2024::kOne;
  int feet = 0;              // the area's size
  bool bonus_action = false;  // cast with a Bonus Action (Healing Word)
  bool ritual = false;        // build 4: the Ritual tag (Q1 A: a Ritual out of combat, no slot)
};

// The spells built (ascending by row) and one by its row (null: not one of them).
const std::vector<Spell2024>& Spells2024();
const Spell2024* Spell2024Of(int row);

// The new rows (spells.if_spells2024.level1.txt).
constexpr int kGuidingBolt = 1147;
constexpr int kRayOfSickness = 1148;
constexpr int kFalseLife = 1149;
constexpr int kDissonantWhispers = 1150;
// NWN's rows rewritten.
constexpr int kBurningHands = 10;
constexpr int kCureWounds = 32;     // NWN's Cure Light Wounds
constexpr int kMagicMissile = 107;
constexpr int kInflictWounds = 432;  // NWN's Inflict Light Wounds
constexpr int kThunderwave = 436;    // NWN's Balagarn's Iron Horn
constexpr int kIceKnife = 543;       // NWN's Ice Dagger
constexpr int kNwnShield = 417;      // NWN's Shield (until build 3): no Magic Missile damage while it lasts
// Build 1b.
constexpr int kHealingWord = 1151;
constexpr int kHealingWordBonus = 1152;  // its Bonus Action: the row its feat casts (no class lists)
constexpr int kFeatHealingWord = 1555;   // the feat carrying it (feat.2da SPELLID 1152)
constexpr int kChromaticOrb = 1153;      // its six types, 1154-1159: cantrips.h's choice menus
constexpr int kChromaticOrbAcid = 1154;
constexpr int kChromaticOrbCold = 1155;
constexpr int kChromaticOrbFire = 1156;
constexpr int kChromaticOrbLightning = 1157;
constexpr int kChromaticOrbPoison = 1158;
constexpr int kChromaticOrbThunder = 1159;
constexpr int kHeroism = 1160;
constexpr int kHealingWordFeet = 60;
constexpr int kChromaticOrbLeapFeet = 30;
// nwn5e: an upcast Heroism's extra creatures - the friends this close to you ("a willing creature you touch").
constexpr int kHeroismReachFeet = 10;

// The slot level a cast spends: the one chosen (0: the spell's own), never below the spell's own, at most 9.
int CastSlotLevel(int spell_level, int chosen);
// The dice at a slot level: `dice`, and `per_level` more for each slot level above the spell's.
int DiceAtSlot(int dice, int per_level, int spell_level, int slot_level);
int SpellDiceAt(const Spell2024& spell, int slot_level);
// A Critical Hit rolls the attack's damage dice twice.
int CriticalDice(int dice, bool critical);
// The damage after a save: all of it on a failure; on a success half (rounded down) or none.
int DamageAfterSave(int damage, bool saved, bool half_on_save);
// Magic Missile: three darts, one more for each slot level above 1.
int MagicMissileDarts(int slot_level);
// False Life: the 2d4 roll + 4, and 5 more for each slot level above 1.
int FalseLifeTemporaryHitPoints(int roll, int slot_level);
// Temporary Hit Points don't stack: new ones replace those you have only when there are more of them.
bool TemporaryHitPointsReplace(int current, int offered);
// Ice Knife: the shard's 1d10 Piercing on a hit, then its explosion - the target and each creature within 5 feet,
// a Dexterity save or 2d6 Cold (nothing on a success), 1d6 more for each slot level above 1.
constexpr int kIceKnifeExplosionDie = 6;
constexpr int kIceKnifeExplosionFeet = 5;
int IceKnifeExplosionDice(int slot_level);
// Build 2a.
constexpr int kBless = 6;
constexpr int kBane = 449;
constexpr int kShieldOfFaith = 450;
constexpr int kMageArmor = 102;
constexpr int kDivineFavor = 414;
constexpr int kProtectionFromEvilAndGood = 321;  // NWN's Protection from Alignment, one spell now
constexpr int kSanctuary = 154;
constexpr int kExpeditiousRetreat = 456;
constexpr int kLongstrider = 1161;
constexpr int kHuntersMark = 1162;
// The Bonus Action spells' rows their feats cast, and two Bonus Actions while a spell lasts.
constexpr int kShieldOfFaithBonus = 1163;
constexpr int kDivineFavorBonus = 1164;
constexpr int kSanctuaryBonus = 1165;
constexpr int kExpeditiousRetreatBonus = 1166;
constexpr int kHuntersMarkBonus = 1167;
constexpr int kExpeditiousRetreatDash = 1168;  // Expeditious Retreat's Dash, a Bonus Action each turn
constexpr int kHuntersMarkMove = 1169;         // Hunter's Mark moved to a new creature
constexpr int kFeatShieldOfFaith = 1556;
constexpr int kFeatDivineFavor = 1557;
constexpr int kFeatSanctuary = 1558;
constexpr int kFeatExpeditiousRetreat = 1559;
constexpr int kFeatHuntersMark = 1560;
constexpr int kFeatExpeditiousDash = 1561;
constexpr int kFeatHuntersMarkMove = 1562;

// A spell cast with a Bonus Action that spends a slot (Healing Word's way, build 1b): its order becomes the use of
// `feat`, which casts `bonus_row` (instant, one Bonus Action a round); the order's slot is spent by the script.
struct BonusActionSpell {
  int spell = -1;      // the row on the class lists
  int bonus_row = -1;  // the row its feat casts
  int feat = -1;
  int feet = 0;        // its range (0: Self)
  const char* name = "";
};
const std::vector<BonusActionSpell>& BonusActionSpells();
// By its row or its feat's row (null: none).
const BonusActionSpell* BonusActionSpellOf(int row);
// The feats of those spells and of the Bonus Actions they give while they last (Expeditious Retreat's Dash,
// Hunter's Mark's move) - each a Bonus Action (action_economy.h); "" / false for any other feat.
bool IsSlotSpellBonusFeat(int feat);
const char* SlotSpellBonusFeatName(int feat);

// Bless and Bane: 1d4 added to (Bane: taken from) attack rolls and saving throws; three creatures, one more for
// each slot level above 1 (nwn5e: the nearest to the spot aimed at, within 30 feet of you).
constexpr int kBlessDie = 4;
constexpr int kBlessFeet = 30;
int BlessTargets(int slot_level);
// Shield of Faith: +2 AC. Mage Armor: a base AC of 13 + Dexterity while no armour is worn.
constexpr int kShieldOfFaithAc = 2;
int MageArmorBaseAc(int dexterity_modifier);
// Divine Favor: a weapon hit's extra 1d4 Radiant. Hunter's Mark: an attack roll's hit on the quarry, 1d6 Force.
// A Critical Hit rolls them twice.
constexpr int kDivineFavorDie = 4;
constexpr int kHuntersMarkDie = 6;
// Hunter's Mark's Concentration: 1 hour; 8 hours with a level 3-4 slot, 24 with a level 5+ one.
int HuntersMarkHours(int slot_level);
// Longstrider: +10 feet of Speed; one creature, one more for each slot level above 1.
constexpr int kLongstriderFeet = 10;
int LongstriderTargets(int slot_level);
// Protection from Evil and Good: the creature types it wards against (NWN's racial types: Aberration, Elemental,
// Fey, Outsider - a Celestial or a Fiend -, Undead).
bool WardedAgainstRacialType(int nwn_racial_type);
// Sanctuary ends when the warded creature makes an attack roll. NWN keeps a player attacking its target until it
// is given another order, so a player's Sanctuary on itself mid-fight ended at its next swing (the owner's L2-7,
// 2026-11-10). #39 build 2a (owner, 2026-11-11: "go with A for sanctuary"): a player's Sanctuary on
// itself stops its attacks; a click on an enemy attacks again (and ends it). On someone else - a henchman, whose
// AI decides - or cast by a henchman: nothing stopped.
bool SanctuaryStopsOwnAttacks(bool on_caster, bool caster_is_player);
// Hunter's Mark: Move used (0.99.22; owner, 2026-11-12: "give rangers an option to keep it armed"): its quarry down - the
// mark moves; still standing - with the Ranger's option on and another creature picked it's armed (it goes once
// the quarry drops, that round's Bonus Action), else refused (SRD 5.2: the mark moves only once the target drops).
enum class MarkMove { kMove, kArm, kRefuse };
MarkMove HuntersMarkMoveNow(bool quarry_down, bool keep_armed, bool other_creature_picked);

// Build 2b: conditions on creatures.
constexpr int kCharmPerson = 16;
constexpr int kCharmPersonOrAnimal = 17;  // NWN's: off the faithful lists (Charm Person, Animal Friendship)
constexpr int kColorSpray = 24;
constexpr int kSleep = 165;
constexpr int kHideousLaughter = 457;  // NWN's Tasha's Hideous Laughter (level 2 there)
// The level 1 list switch (rules/level_lists.h): NWN's level 1 Ray of Enfeeblement is SRD 5.2.1's level 2, the
// Wizard's (and the Warlock's) - NWN's script until level 2's pass.
constexpr int kRayOfEnfeeblement = 143;
constexpr int kCommand = 1170;         // its four words, 1171-1174: cantrips.h's choice menus
constexpr int kCommandDrop = 1171;
constexpr int kCommandFlee = 1172;
constexpr int kCommandGrovel = 1173;
constexpr int kCommandHalt = 1174;
constexpr int kAnimalFriendship = 1175;
// Command: a failed Wisdom save and the target follows the word on its next turn (nwn5e: the next round) - Drop
// (what it holds goes into its inventory, its AI arms itself again: owner, 2026-11-12: "go with B for Q1 and A for Q2. A for Q2 could be the same help action, just renamed",
// Q1 B; then its turn ends), Flee (its turn spent moving away from you), Grovel (Prone, then its turn ends), Halt
// (no move, no action). The master cast with no word chosen (an item's): Halt.
enum class CommandWord { kDrop, kFlee, kGrovel, kHalt };
CommandWord CommandWordOf(int row);
const char* CommandWordName(CommandWord word);
// Command, Charm Person, Animal Friendship, Hideous Laughter: one creature, one more for each slot level above 1
// (nwn5e: the one aimed at, then the enemies nearest it within range).
int ConditionSpellTargets(int slot_level);
// Their ranges in feet (Color Spray 0: its Cone from you).
int ConditionSpellRangeFeet(int row);
// Their durations: in rounds (6 s) for a minute or less - Command 1 (its next turn), Color Spray 2 (to the end of
// your next turn, the cantrips' reading), Hideous Laughter and Sleep 10 - else in hours (NWN's game hours, as Mage
// Armor's 8): Charm Person 1, Animal Friendship 24. 0: not one of them, or not in that unit.
int ConditionSpellRounds(int row);
int ConditionSpellHours(int row);
// Charm Person: a Humanoid (NWN's racial types: the seven player races, goblinoids, orcs, reptilians); Animal
// Friendship: a Beast (animals, beasts, vermin). The others: any creature.
bool IsHumanoidRacialType(int nwn_racial_type);
bool IsBeastRacialType(int nwn_racial_type);
bool ConditionSpellTargetFits(int row, int nwn_racial_type);
// Charm Person's save has Advantage if you or your allies are fighting it (nwn5e: an enemy, while you or it is in
// combat).
bool CharmSaveAdvantage(bool enemy, bool fighting);
// Hideous Laughter: a save at the end of each of its turns and each time it takes damage - that one with Advantage.
bool LaughterSaveAdvantage(bool after_damage);
// Sleep: a failed save - Incapacitated until the end of its next turn, then the save again: a failure Unconscious
// for the duration, a success awake. Damage, or someone within 5 feet taking an action to shake it (Rouse, the
// Help action renamed - owner, 2026-11-12: "go with B for Q1 and A for Q2. A for Q2 could be the same help action, just renamed",
// Q2 A), ends it on that creature. Creatures that don't sleep (elves) or are immune to Exhaustion (Constructs,
// Elementals, Oozes, Undead) succeed - and NWN's sleep immunity.
enum class SleepStage { kIncapacitated, kUnconscious, kAwake };
SleepStage SleepAfterSecondSave(bool saved);
bool SleepUnaffectedRacialType(int nwn_racial_type);
// 0.99.24 (the owner's L2b run, 2026-11-12: an upcast Hideous Laughter knocked down the orc Charm Person had just
// charmed): who an upcast's extra creatures and Sleep's creatures of your choice are picked from - your enemies, not
// one you've charmed (Friendly to you; NWN's enemy test doesn't know it).
bool PickedAgainst(bool enemy, bool charmed_by_caster);

// Build 2c: the areas (owner, 2026-11-12: "All recommended except Q3, go for B").
constexpr int kEntangle = 53;
constexpr int kGrease = 66;
constexpr int kFaerieFire = 1176;        // its colours, 1177-1179: cantrips.h's choice menus (Q4 A)
constexpr int kFaerieFireBlue = 1177;
constexpr int kFaerieFireGreen = 1178;
constexpr int kFaerieFireViolet = 1179;
constexpr int kFogCloud = 1180;
constexpr int kEscape = 1181;            // the Escape action's row (Q1 A)
constexpr int kFeatEscape = 1563;
// Entangle: each creature in its square at the cast but you, a Strength save or Restrained until the spell ends; an
// action's Strength (Athletics) check against your spell save DC frees it (Q1 A: the Escape action; an NPC tries once
// a round in place of its attacks). Grease: a Dexterity save or Prone when it appears, on entering and at the end of
// a turn there. Both are Difficult Terrain - every foot of movement costs one more: nwn5e, half Speed inside. The
// Escape check is the Grapple's (grapple.h: EscapeSucceeds, d20 + the bonus against the DC), with Athletics alone.
float DifficultTerrainFactor(float factor, bool inside);
// Faerie Fire's light (Q4 A): blue, green or violet - the master cast with none chosen (an item's): blue.
enum class FaerieColour { kBlue, kGreen, kViolet };
FaerieColour FaerieColourOf(int row);
const char* FaerieColourName(FaerieColour colour);
// Faerie Fire's outline (Q3 B): an outlined creature can't benefit from Invisible - its invisibility is suppressed
// while it's outlined and comes back for the time it had left (-1: a permanent one, back for good; 0: it ran out).
int InvisibilityLeftSeconds(int left_when_suppressed, int seconds_suppressed);
// Fog Cloud: a 20-foot-radius Sphere, 20 feet more for each slot level above 1.
int FogCloudRadiusFeet(int slot_level);
// The areas' ranges in feet: Entangle 90, Grease and Faerie Fire 60, Fog Cloud 120.
int AreaSpellRangeFeet(int row);

// Build 3: reactions and smites (owner, 2026-11-12: "go with A on all").
constexpr int kShield = kNwnShield;     // NWN's Shield 417, SRD 5.2.1's now
constexpr int kFeatherFall = 1182;      // a visual and a line - NWN has no falling (#153)
constexpr int kDivineSmite = 1183;
constexpr int kSearingSmite = 1184;
constexpr int kEnsnaringStrike = 1185;
// Shield: a Reaction when you're hit by an attack roll (or targeted by Magic Missile) - +5 AC until the start of
// your next turn, the triggering attack included. nwn5e: taken when it would turn the hit - never a natural 20.
constexpr int kShieldAc = 5;
bool ShieldTurnsHit(int total, int armor_class, bool natural_twenty);
// The smites (Q1 A): armed by the cast for nothing; the next qualifying hit, while you have the armed slot's level
// and the Bonus Action, spends both and delivers it. Divine Smite and Searing Smite ride a melee weapon or an
// Unarmed Strike; Ensnaring Strike any weapon (an Unarmed Strike isn't one).
bool SmiteRidesOn(int row, bool ranged, bool unarmed);
// Divine Smite: 2d8 Radiant, 1d8 more on a Fiend or an Undead and for each slot level above 1.
bool FiendOrUndead(int nwn_racial_type, bool evil);
int DivineSmiteDice(int slot_level, bool fiend_or_undead);
// Searing Smite: 1d6 Fire on the hit and at the start of each of its turns (a Constitution save ends it); Ensnaring
// Strike: Restrained on a failed Strength save - Advantage if Large or larger - and 1d6 Piercing at the start of each
// of its turns. Each 1d6 more for each slot level above 1.
int SearingSmiteDice(int slot_level);
int EnsnaringStrikeDice(int slot_level);
bool EnsnaringSaveAdvantage(int nwn_creature_size);
// The smites. A smite's cast only arms it (Q1 A): the spell is cast on the hit, so a Concentration smite's
// Concentration begins there, never at the arming cast (0.99.30, L3-8).
bool IsSmiteSpell(int row);
// #162 G (owner, 2026-11-13: "go with G, B and D for #162"): an armed smite's icon on the effect bar -
// effecticons 225-227 (data/rows/effecticons.if_spells2024.txt), the game's own icons; 0 for any other spell.
constexpr int kSmiteArmedIconFirst = 225;
constexpr int kSmiteArmedIconLast = 227;
int SmiteArmedIconRow(int row);

// Build 4a (owner, 2026-11-15: "go for build 4"; 2026-11-16: "I accepted your recommendations, except for Q4 ...
// Keep it in the roleplay list"): detection and utility. New rows; Identify is NWN's row, rewritten.
constexpr int kAlarm = 1186;
constexpr int kAlarmAudible = 1187;
constexpr int kAlarmMental = 1188;
constexpr int kComprehendLanguages = 1189;
constexpr int kCreateOrDestroyWater = 1190;
constexpr int kCreateWater = 1191;
constexpr int kDestroyWater = 1192;
constexpr int kDetectEvilAndGood = 1193;
constexpr int kDetectMagic = 1194;
constexpr int kDetectPoisonAndDisease = 1195;
constexpr int kGoodberry = 1196;
constexpr int kGoodberryEat = 1197;  // the berries' power (their Cast Spell property): on no class list
constexpr int kIllusoryScript = 1198;
constexpr int kPurifyFoodAndDrink = 1199;
constexpr int kSpeakWithAnimals = 1200;
constexpr int kUnseenServant = 1201;
constexpr int kIdentify = 86;  // NWN's row, rewritten (its +Lore gone)

// Build 4b (owner, 2026-11-16: "yes, 4a accepted. go for 4b"): Disguise Self and Silent Image, real (Q4 A,
// 2026-11-09); Find Familiar waits for its picks. New rows; each menu's rows on no class list.
constexpr int kDisguiseSelf = 1202;
constexpr int kDisguiseDwarf = 1203;
constexpr int kDisguiseElf = 1204;
constexpr int kDisguiseGnome = 1205;
constexpr int kDisguiseHalfling = 1206;
constexpr int kDisguiseHuman = 1207;
constexpr int kDisguiseOrc = 1208;
constexpr int kSilentImage = 1209;
constexpr int kSilentImageTreasure = 1210;
constexpr int kSilentImageCorpse = 1211;
constexpr int kSilentImageHumanoid = 1212;
constexpr int kSilentImageCreature = 1213;
constexpr int kSilentImageLarge = 1214;
constexpr int kSilentImageMove = 1215;  // its Move: a Magic action while concentrating, no slot

// Rituals (Q1 A, #38's "A for now" revisited): a prepared spell with the Ritual tag can be cast as a Ritual - no
// spell slot (so never above its level), 10 minutes longer. nwn5e: a class's cast out of combat, while the
// character's switch is on (!options, on by default); in combat it takes a slot as usual.
constexpr int kRitualMinutes = 10;
bool IsRitualSpell(int row);  // the row, or its menu's master, has the tag
bool CastAsRitual(bool ritual_spell, bool switch_on, bool in_combat, bool class_cast);
int CastingMinutes(int row);                    // 1: Alarm, Identify, Illusory Script; 0: an Action
int RitualCastingMinutes(int casting_minutes);  // its casting time + 10

// Alarm: a ward (a 20-foot Cube) for 8 hours; a creature not designated (nwn5e: the caster's party) entering it
// alerts - Audible (a handbell heard within 60 feet) or Mental (the caster, waking it).
constexpr int kAlarmCubeFeet = 20;
constexpr int kAlarmHours = 8;
constexpr int kAlarmAudibleFeet = 60;
constexpr int kAlarmBellSeconds = 10;  // the handbell's sound lasts 10 seconds
enum class AlarmMode { kNone, kAudible, kMental };
AlarmMode AlarmModeOf(int row);

// Create or Destroy Water: Create's rain in a 30-foot Cube puts out exposed flames there; Destroy's ends the fog
// there. The Cube 5 feet more for each slot level above 1.
enum class WaterMode { kNone, kCreate, kDestroy };
WaterMode WaterModeOf(int row);
int WaterCubeFeet(int slot_level);

// The Detects: 10 minutes' Concentration; what each senses within 30 feet, in sight (1 foot of stone blocks it),
// glows and is named (Q3 A, 2026-11-09).
constexpr int kDetectFeet = 30;
constexpr int kDetectMinutes = 10;
bool IsDetectSpell(int row);
// Detect Evil and Good: an Aberration, Celestial, Elemental, Fey, Fiend or Undead (Protection from Evil and Good's
// types) - the kind named; nullptr: not sensed. NWN's Outsider (`nwn_good_evil`: ALIGNMENT_GOOD 4, ALIGNMENT_EVIL
// 5): a Fiend if evil, a Celestial if good.
const char* DetectEvilAndGoodKind(int nwn_racial_type, int nwn_good_evil);
// A spell's school by spells.2da's School letter (Detect Magic names it); nullptr for none.
const char* SpellSchoolName(char letter);
// Detect Poison and Disease (0.99.43; L4-9, the giant spider's bite): what a weapon's item property tells it. NWN
// keeps a poison or a disease two ways - a weapon's On Hit (itemprops 48: 19 poison, 20 disease) and a creature
// weapon's On Monster Hit (72: 6 poison, 2 disease). `natural`: a creature's own weapon (a bite, a claw). nullptr:
// nothing it senses.
constexpr int kItemPropertyOnHit = 48;
constexpr int kItemPropertyOnMonsterHit = 72;
const char* PoisonSenseKind(int item_property, int subtype, bool natural);
// Detect Magic's aura shows only on what the caster sees (SRD 5.2: "any visible creature or object") - nothing in
// a Fog Cloud (Heavily Obscured) or from inside one, no creature unseen (0.99.43, L4-2). Detect Evil and Good and
// Detect Poison and Disease sense locations, seen or not.
bool DetectNeedsSight(int row);

// Goodberry: ten berries for 24 hours, each eaten (a Bonus Action) for 1 Hit Point.
constexpr int kGoodberryCount = 10;
constexpr int kGoodberryHours = 24;
constexpr int kGoodberryHitPoints = 1;

// Q2 A (Comprehend Languages, Illusory Script, Purify Food and Drink, Speak with Animals) and Unseen Servant (Q4):
// no NWN use - castable, a line, and an effect on the caster for its duration that a module can read
// (GetHasSpellEffect(row)): its minutes, 0 for none (instantaneous, or on writing, not on the caster).
int UtilityEffectMinutes(int row);

// The Wizard's alone of the arcane spells NWN's one Wiz_Sorc column shares: not the Sorcerer's. Build 4a's Alarm,
// Identify, Illusory Script and Unseen Servant, 4c's Find Familiar; the level 1 list switch (0.99.53): SRD 5.2.1's
// Hideous Laughter, Longstrider, Protection from Evil and Good and (level 2) Ray of Enfeeblement too. A choice
// spell's variants follow their master (Alarm's two, Find Familiar's forms and kinds).
bool WizardOnlySpell(int row);
// Its class-list rows (each a master: spells_page.cpp's GetSpellLevel answers the Sorcerer none for them).
const std::vector<int>& WizardOnlyRows();

// Disguise Self: another species' look for an hour (its menu - the 2024 species NWN has a player model for):
// NWN's appearance - 0 Dwarf, 1 Elf, 2 Gnome, 3 Halfling, 6 Human, 5 for an Orc (the Half-Orc's model); -1 for
// any other row (the master: no species picked).
constexpr int kDisguiseSelfHours = 1;
int DisguiseAppearanceOf(int row);
// A player model's head, p<gender><race><phenotype>_head<NNN> ("pmd0_head001"): the disguise keeps the head
// when the new species' model has it, else head 1. "" for an appearance that isn't a player model.
std::string PlayerHeadModel(bool female, int nwn_appearance, int phenotype, int head);
// 0.99.50 (owner, 2026-11-16: "disguice self should give a random appearance of the selected species, random clothing
// as well, probably can be picked from the options available at character creation"; "go with A"): its random look.
// A player model's name start ("pmh0_"; "" for none) - its head and armour parts are that and part and number.
std::string PlayerModelPrefix(bool female, int nwn_appearance, int phenotype);
// Skin and hair among the game's own people of the species (its blueprints' colours, with the common natural ones);
// empty for an appearance that isn't a player model.
const std::vector<int>& DisguiseSkinColours(int nwn_appearance);
const std::vector<int>& DisguiseHairColours(int nwn_appearance);
// The worn outfit's pieces it re-skins (ITEM_APPR_ARMOR_MODEL_*): a piece's parts table and model name, and its other
// side's (-1 for none) - the two sides alike. The torso keeps its armour value (parts_chest's ACBONUS), so the AC
// doesn't change; the robe stays.
struct ArmourPiece {
  int index = 0;
  int mirror = -1;
  const char* table = "";
  const char* model = "";
};
const std::vector<ArmourPiece>& DisguiseArmourPieces();
constexpr int kArmourTorso = 7;  // ITEM_APPR_ARMOR_MODEL_TORSO
// Silent Image: an image no larger than a 15-foot Cube within 60 feet, for 10 minutes (Concentration). Its Move
// (a Magic action) takes it to any spot within range - 60 feet of the caster.
constexpr int kSilentImageSeconds = 600;
constexpr int kSilentImageRangeFeet = 60;
bool SilentImageMoveAllowed(float feet_from_caster);
// A menu row cast for no slot (Silent Image's Move): its radial entry opens no slot levels.
bool IsNoSlotOption(int row);
// 0.99.47 (L4-27, owner: "how do I move the illusion? I don't see the option" - a levelled spell's slotless leaf
// isn't shown): Silent Image's Move is a feat, as Hunter's Mark's is - granted while the image lasts, casting its
// Move row (1215) with the Action (feat.2da ReqAction 1), in the spell's menu and the quickbar. The feat of a menu
// row taken as a feat (0: none).
constexpr int kFeatSilentImageMove = 1564;
int ChoiceOptionFeat(int row);

// Build 4c (owner, 2026-11-16: "go with your recommendations for find familiar, excep allow the player to pick
// alignment too"): Find Familiar (rules/find_familiar.h) - its eight forms (its menu, each a Ritual), and its
// familiar's Dismiss and Recall: feats casting rows 1225 / 1226 (a Magic action each), in its menu while held.
constexpr int kFindFamiliar = 1216;
constexpr int kFamiliarBat = 1217;
constexpr int kFamiliarCat = 1218;
constexpr int kFamiliarHawk = 1219;
constexpr int kFamiliarLizard = 1220;
constexpr int kFamiliarRat = 1221;
constexpr int kFamiliarRaven = 1222;
constexpr int kFamiliarSpider = 1223;
constexpr int kFamiliarWeasel = 1224;
constexpr int kFamiliarDismiss = 1225;
constexpr int kFamiliarRecall = 1226;
constexpr int kFeatFamiliarDismiss = 1565;
constexpr int kFeatFamiliarRecall = 1566;
bool IsFamiliarFormRow(int row);
// 0.99.49 (owner, 2026-11-16: "The type of familiar should be an option between type and level, not in !options"):
// each form's Celestial, Fey and Fiend - rows 1227-1250 (Bat Celestial, Bat Fey, Bat Fiend, Cat Celestial ...), in
// its menu under the form, each opening its slot levels.
constexpr int kFamiliarVariantFirst = 1227;
constexpr int kFamiliarVariantLast = 1250;
// Build 4d (owner, 2026-11-16: "go with the henchman disk"): Floating Disk - the Wizard's, a Ritual; its disk a
// henchman (rules/floating_disk.h, core/rules_floating_disk.cpp).
constexpr int kFloatingDisk = 1251;
int FamiliarVariantRow(int form_row, int kind);  // kind 1 Celestial, 2 Fey, 3 Fiend; 0 for none
bool IsFamiliarCastRow(int row);                 // a form's or a form-and-kind's row: Find Familiar cast
constexpr int kRouseFeet = 5;

// Chromatic Orb: two or more of its d8s alike - the orb leaps to another creature within 30 feet of the target (a
// new attack roll, a new damage roll), at most as many times as the slot's level, each creature once a casting.
bool HasMatchingDice(const std::vector<int>& rolls);
int ChromaticOrbLeaps(int slot_level);
// Heroism: one creature, one more for each slot level above 1; Temporary Hit Points equal to the spellcasting
// ability modifier (none below 1) at the start of each of its turns.
int HeroismTargets(int slot_level);
int HeroismTemporaryHitPoints(int modifier);
// SRD 5.2.1, One Spell with a Spell Slot per Turn: a turn is the creature's round - the same one when none of its
// rounds ended since and less than a round's time (6 s, out of combat) went by.
bool SameTurn(uint32_t rounds_then, uint32_t rounds_now, long long ms_since);
// Dissonant Whispers: a failed save spends the target's Reaction moving away - as far as its Speed (nwn5e: 30
// feet, everyone's) takes it.
constexpr int kDissonantWhispersFleeFeet = 30;

// The areas, from the caster toward the point it aims at: a creature `along` metres ahead and `side` metres to the
// side is in it when part of it is (`slack`: its own half-width).
bool InCone(float along, float side, float length, float slack);
bool InCubeFromCaster(float along, float side, float edge, float slack);

// ===== #39 Part 2, level 2 (owner, 2026-11-18: "A to all and we'll see the details of each as we build"; build 1:
// "A for all, except Q3", Scorching Ray's target window #171 apart). Build 1a, damage and healing (SRD 5.2.1):
// - Acid Arrow (NWN's Melf's Acid Arrow, rewritten; the Wizard's alone): a ranged spell attack, 4d4 Acid on a hit and
//   2d4 Acid at the end of the target's next turn; a miss, half the first roll only; both 1d4 more a slot level.
// - Shatter (NWN's Sound Burst, rewritten; Bard, Sorcerer, Wizard): every creature in a 10-foot-radius Sphere, a
//   Constitution save for half of 3d8 Thunder (a Construct with Disadvantage); objects in it not worn or carried
//   take the damage too; 1d8 more a slot level.
// - Mind Spike (Sorcerer, Warlock, Wizard; S only): a Wisdom save for half of 3d8 Psychic; a failure, Concentration
//   up to an hour: it can't hide from you, and Invisible gives it nothing against you; 1d8 more a slot level.
// - Shining Smite (Paladin): build 3's smite - armed by the cast, the next melee weapon or Unarmed Strike hit pays
//   (2d6 Radiant, 1d6 more a slot level); Concentration up to a minute: the target sheds light, attack rolls against
//   it have Advantage, and it can't benefit from Invisible.
// - Prayer of Healing (Cleric, Paladin): 10 minutes to cast; up to five creatures of your choice within 30 feet get
//   a Short Rest's benefits and regain 2d8 Hit Points (1d8 more a slot level), once each between Long Rests.
constexpr int kAcidArrow = 115;        // NWN's Melf's Acid Arrow
constexpr int kShatter = 167;          // NWN's Sound Burst
constexpr int kMindSpike = 1252;
constexpr int kShiningSmite = 1253;
constexpr int kPrayerOfHealing = 1254;
constexpr int kShiningSmiteArmedIcon = 236;  // effecticons.if_spells2024.txt: its armed icon (#162 G)
constexpr int kShatterFeet = 10;
constexpr int kMindSpikeMinutes = 60;
constexpr int kShiningSmiteMinutes = 1;
constexpr int kPrayerOfHealingFeet = 30;
constexpr int kPrayerOfHealingTargets = 5;
constexpr int kPrayerOfHealingMinutes = 10;
// #171 (owner, 2026-11-18: Q3 B, the target window): Scorching Ray (Sorcerer, Wizard) - three rays at one target or
// several, each its own ranged spell attack, 2d6 Fire; one ray more a slot level above 2 (rules::TargetRowsFor), not
// more dice. A ray can light an unlit fire light instead (owner: "for style points").
constexpr int kScorchingRay = 1255;
// Acid Arrow: a miss splashes for half the initial damage (rounded down); the acid at the end of the target's next
// turn, 2d4 and 1d4 more a slot level above 2.
int AcidArrowMissDamage(int initial_roll);
int AcidArrowLaterDice(int slot_level);
// Shining Smite's dice on the hit: 2d6, 1d6 more a slot level above 2.
int ShiningSmiteDice(int slot_level);
// Shatter: a Construct (racialtypes.2da 10) makes its save with Disadvantage.
bool ShatterSaveDisadvantage(int nwn_racial_type);
// An armed smite's icon on the effect bar: Divine, Searing, Ensnaring (225-227), Shining (236).
bool IsSmiteArmedIcon(int icon_row);
// Prayer of Healing's creatures: of those within its 30 feet, the ones not prayed for since their last Long Rest,
// the caster first, then the nearest - five at most. `metres` and `prayed` side by side with `ids`; `caster` one of
// them (or not).
struct PrayerCandidate {
  uint32_t id = 0;
  float metres = 0.0f;
  bool prayed = false;  // already had it since its last Long Rest
};
std::vector<uint32_t> PrayerOfHealingTargetsOf(uint32_t caster, std::vector<PrayerCandidate> candidates);

// ===== Level 2, build 1b (owner, 2026-11-22: "start it"; the build's brief decided 2026-11-18 - Q1 A, Q2 A, Q4 A, and
// level 2's Q1 A), SRD 5.2.1:
// - Spiritual Weapon (Cleric; a Bonus Action, 60 feet, Concentration up to 1 minute): a spectral force at a creature
//   and a melee spell attack at once - 1d8 + the spellcasting ability modifier Force on a hit; on your later turns a
//   Bonus Action (Spiritual Weapon: Strike, the quickbar and the radial) moves it up to 20 feet and strikes a
//   creature within 5 feet of it again. 1d8 more a slot level above 2.
// - Flame Blade (Druid, Sorcerer; a Bonus Action, Self, Concentration up to 10 minutes): a fiery blade in your hand (Q1
//   A: an equipped blade - your attacks with it the spell's, one a round, the Magic action) - a melee spell attack,
//   3d6 + the spellcasting ability modifier Fire; Bright Light 10 feet, Dim 10 more. Let go of it, it disappears; a
//   Bonus Action (Flame Blade: Evoke) brings it back. 1d6 more a slot level above 2.
// - Dragon's Breath (Sorcerer, Wizard; a Bonus Action, Touch, Concentration up to 1 minute): a willing creature (Q2
//   A: any - a player's breath a quickbar action, a henchman's by its AI) and a type from the menu - Acid, Cold, Fire,
//   Lightning or Poison; until the spell ends it can exhale a 15-foot Cone (a Magic action): a Dexterity save, 3d6 of
//   the type, half on a success. 1d6 more a slot level above 2.
// - Heat Metal (Bard, Druid; an Action, 60 feet, Concentration up to 1 minute): a creature's metal weapon, else its
//   Medium or Heavy metal armour (Q4 A), glows red-hot - 2d8 Fire to the one holding or wearing it, then a
//   Constitution save: a failure drops the weapon (into its inventory; armour can't be dropped), and one that doesn't
//   drop it has Disadvantage on attack rolls and ability checks until the start of your next turn. On your later
//   turns a Bonus Action (Heat Metal: Again, the quickbar) deals it again while it's within range. 1d8 more a slot
//   level above 2.
constexpr int kSpiritualWeapon = 1256;
constexpr int kSpiritualWeaponBonus = 1257;   // its Bonus Action: the row its feat casts
constexpr int kSpiritualWeaponStrike = 1258;  // its later strike (feat 1568, a Bonus Action, no slot)
constexpr int kFlameBlade = 1259;
constexpr int kFlameBladeBonus = 1260;
constexpr int kFlameBladeEvoke = 1261;        // the blade evoked again (feat 1570, a Bonus Action, no slot)
constexpr int kDragonsBreath = 1262;          // its five types, 1263-1267: cantrips.h's choice menus
constexpr int kDragonsBreathAcid = 1263;
constexpr int kDragonsBreathCold = 1264;
constexpr int kDragonsBreathFire = 1265;
constexpr int kDragonsBreathLightning = 1266;
constexpr int kDragonsBreathPoison = 1267;
constexpr int kDragonsBreathBonus = 1268;     // its Bonus Action (any type: the order's)
constexpr int kDragonsBreathExhaleFirst = 1269;  // the exhale, a row per type (Acid, Cold, Fire, Lightning, Poison)
constexpr int kDragonsBreathExhaleLast = 1273;
constexpr int kHeatMetal = 1274;
constexpr int kHeatMetalAgain = 1275;         // its damage again (feat 1577, a Bonus Action, no slot)
constexpr int kFeatSpiritualWeapon = 1567;
constexpr int kFeatSpiritualWeaponStrike = 1568;
constexpr int kFeatFlameBlade = 1569;
constexpr int kFeatFlameBladeEvoke = 1570;
constexpr int kFeatDragonsBreath = 1571;
constexpr int kFeatDragonsBreathExhaleFirst = 1572;  // a feat per type, casting its exhale row (a Magic action)
constexpr int kFeatDragonsBreathExhaleLast = 1576;
constexpr int kFeatHeatMetalAgain = 1577;
constexpr int kSpiritualWeaponFeet = 60;
constexpr int kSpiritualWeaponMoveFeet = 20;
constexpr int kSpiritualWeaponReachFeet = 5;
constexpr int kSpiritualWeaponMinutes = 1;
constexpr int kFlameBladeMinutes = 10;
constexpr int kDragonsBreathMinutes = 1;
constexpr int kDragonsBreathConeFeet = 15;
constexpr int kDragonsBreathTouchFeet = 5;  // nwn5e: "a creature you touch" - within 5 feet
constexpr int kHeatMetalFeet = 60;
constexpr int kHeatMetalMinutes = 1;
// Spiritual Weapon's later strike: the force moves up to 20 feet and strikes a creature within 5 feet of it - a
// creature at most 25 feet (7.62 m, plus `slack`: its own half-width) from where the force was.
bool SpiritualWeaponReaches(float metres_from_force, float slack);
// Option C (owner, 2026-11-22: "if you can build it faithfuly, then yes, C"): the force a visible, inert floating
// weapon that stays where it is. A Strike, measured from where the force is now (`metres` in the plane; `slack` the
// target's half-width): at a creature within 25 feet - the force moves to within 5 feet of it and strikes; at a spot
// within 20 feet - it only moves there; farther - refused, nothing spent.
enum class ForceOrder { kStrike, kMove, kTooFar };
ForceOrder SpiritualWeaponOrder(bool at_creature, float metres, float slack);
// Where the force stops to strike a creature: `stand_off` metres short of it on the line from the force (4 feet,
// inside the 5 feet's reach) - where it is when it's that close already. Returns the metres it moves.
constexpr int kSpiritualWeaponStandOffFeet = 4;
float SpiritualWeaponStrikePoint(float force_x, float force_y, float target_x, float target_y, float stand_off,
                                 float* x, float* y);
// How long its move takes - 4 m a second (nothing to move: no time); its flight's landing is waited for that long and
// more (SpiritualWeaponLandingMs).
constexpr float kSpiritualWeaponMetresPerSecond = 4.0f;
float SpiritualWeaponMoveSeconds(float metres);
// The force's look (owner, 2026-11-22: "A, make the draft look"): an effect on an invisible marker, not a creature -
// visualeffects.2da 4180 its idle (on the marker), 4181 its flight's (the look agent's), 4182 its swing (an instant
// effect at its spot, turned toward the creature); its flight spells.2da 1279's projectile (n5_swp_fly), cast by the
// old marker at the new spot, the new marker made where it lands (the row's impact).
constexpr int kSpiritualWeaponFlight = 1279;
constexpr int kSpiritWeaponIdleVfx = 4180;
constexpr int kSpiritWeaponFlyVfx = 4181;
constexpr int kSpiritWeaponStrikeVfx = 4182;
// A move this long or longer flies; a shorter one leaves the force where it is (a strike swings from there).
constexpr float kSpiritualWeaponLeastFlightMetres = 0.1f;
bool SpiritualWeaponFlies(float metres);
// How long a flight's landing (its projectile's impact) is waited for before it's made anyway: 1.5 s and the move's
// time (SpiritualWeaponMoveSeconds).
constexpr int kSpiritualWeaponLandingSlackMs = 1500;
int SpiritualWeaponLandingMs(float metres);
// The facing from (x, y) toward (to_x, to_y): NWN's degrees, anticlockwise from east, 0 to 360 (0: the same point) -
// the marker's (its idle's way) and the swing's.
float SpiritualWeaponFacing(float x, float y, float to_x, float to_y);
// The cast: at a creature (not yourself) the force appears beside it and strikes at once; at a spot it appears there.
bool SpiritualWeaponStrikesAtOnce(bool at_creature, bool at_caster);
// Dragon's Breath: a row's type - a type's row, its exhale row or (none chosen: the master, its Bonus Action's row, an
// item's) Fire; 0 for a row that isn't Dragon's Breath's.
bool IsDragonsBreathRow(int row);  // the spell, a type, its Bonus Action's row (not an exhale)
uint32_t DragonsBreathType(int row);
// The exhale row and its feat for a type (-1: not one of the five).
int DragonsBreathExhaleRow(uint32_t damage_type);
int DragonsBreathExhaleFeat(uint32_t damage_type);
bool IsDragonsBreathExhaleRow(int row);
bool IsDragonsBreathExhaleFeat(int feat);
// Heat Metal: what it heats on a creature - its weapon (a manufactured metal one, the main hand's first), else its
// Medium or Heavy metal armour (NWN's tiers 4-8: Scale Mail, Chain Mail, Splint, Half Plate, Plate); kNone: nothing to
// heat (the cast is refused, nothing spent).
enum class HeatedObject { kNone, kRightHand, kLeftHand, kArmour, kShield };
bool MetalWeaponBaseItem(int base_item);  // baseitems.2da: metal blades, heads and points - no wood, bows or slings
bool MetalArmourTier(int nwn_base_ac);
HeatedObject HeatMetalObject(int right_hand_base_item, int left_hand_base_item, int armour_tier);
// After its damage (none dealt: nothing): a failed save drops a weapon; one that doesn't drop the object (a success,
// or armour, which can't be dropped) - Disadvantage on attack rolls and ability checks until the start of your next
// turn.
enum class HeatOutcome { kNothing, kDrops, kDisadvantage };
HeatOutcome HeatMetalOutcome(HeatedObject object, int damage, bool save_failed);
// The menu (owner, 2026-11-22: "A for the menu"; SRD 5.2.1: "Choose a manufactured metal object, such as a metal weapon
// or a suit of Heavy or Medium metal armor"): Weapon 1276, Shield 1277, Armour 1278 (Master 1274), each with its slot
// levels, and Heat Metal: Again (1275) beside them while it lasts. The master cast with no choice (an NPC's, an
// item's): its weapon, else its armour, else its shield.
constexpr int kHeatMetalWeapon = 1276;
constexpr int kHeatMetalShield = 1277;
constexpr int kHeatMetalArmour = 1278;
enum class HeatChoice { kAny, kWeapon, kShield, kArmour };
HeatChoice HeatMetalChoiceOf(int row);
// NWN's shields (baseitems.2da 14 small, 56 large, 57 tower): all taken as metal (NWN keeps no material) - heatable.
bool MetalShieldBaseItem(int base_item);
// The chosen object on a creature: Weapon - a metal weapon in the main hand, else the off hand; Shield - a shield in the
// off hand; Armour - Medium or Heavy metal armour; kNone: it has none (refused before anything is spent).
HeatedObject HeatMetalObjectFor(HeatChoice choice, int right_hand_base_item, int left_hand_base_item, int armour_tier);
// After its weapon fell (owner, 2026-11-22: "A with the pickup step plus intelligence flavour"), on its next turn: it
// draws another weapon it carries; with none, one of Intelligence 8 or more leaves the red-hot weapon on the ground
// while the spell lasts (fighting unarmed, or with its natural weapons); any other picks it up and fights on - in
// contact again. Once the spell is over, anyone picks it up.
enum class AfterDrop { kDrawOther, kPickUp, kLeave };
constexpr int kHeatMetalWaryIntelligence = 8;
AfterDrop HeatMetalAfterDrop(bool carries_other_weapon, int intelligence, bool spell_lasts);
// Heat Metal's look (owner, 2026-11-24, S2-25c: "can it get a red hue? we don't need a light on the axe, just a change
// of its color"): the heated object itself red-hot while the spell lasts, no light and no flames - the game's own tint
// on its model (heat_look.cpp). Where it shows, from where the object is: in the main hand, in the off hand (a shield
// too), worn (armour), on the ground; nowhere in a pack, gone, or in another area than the caster's.
enum class HeatLook { kNone, kMainHand, kOffHand, kWorn, kGround };
HeatLook HeatMetalLook(HeatedObject held, bool on_ground, bool same_area);
// The model it shows on: a weapon's or a shield's own (one model, in the hand or on the ground); armour has none - worn,
// the wearer's body model (its armour pieces: the head, the held items and the cloak are models of their own) and its
// robe, the model attached to the body by that name.
bool HeatLookOnItem(HeatLook look);
constexpr const char* kHeatLookRobe = "robe";
// The tint over a model's own colour shift and illumination (RGB): the shift times kHeatShift (its light reddened),
// the illumination plus kHeatGlow (a glow its texture takes: the bright metal glows the most), kept to 0..1 and 0..2.
struct HeatTint {
  float shift[3];
  float glow[3];
};
constexpr float kHeatShift[3] = {1.0f, 0.5f, 0.3f};
constexpr float kHeatGlow[3] = {0.85f, 0.25f, 0.03f};
HeatTint HeatTintOver(const float base_shift[3], const float base_glow[3]);
// Armour's metal red-hot (owner, 2026-11-24: "armor: 1. try B"): a body part's ten colour layers in NWN's PLT order -
// skin, hair, metal 1 and 2, cloth 1 and 2, leather 1 and 2, tattoo 1 and 2 - each a row of the palettes' atlas, 256
// rows to a palette (the first metal palette's band is its metal 1 row's). Both metal layers take the first metal
// palette's red-hot row (pal_armor01 row 24, a glowing red-orange: the second metal palette has none); skin, hair,
// cloth, leather and tattoos keep theirs.
constexpr int kPltLayers = 10;
constexpr int kPltMetal1 = 2;
constexpr int kPltMetal2 = 3;
constexpr int kPltPaletteRows = 256;
constexpr int kHeatMetalRow = 24;
void HeatMetalColours(uint16_t colours[kPltLayers]);
// Heat Metal's sizzle (owner, 2026-11-24: "the only change it needs is the addition of a sizzling sound while the
// armor/shield/weapon is being worn or handled and has the heta metal effect on it"): a looping sound while the object
// is red-hot - from the one holding or wearing it, or where it lies on the ground; none when it isn't red-hot (in a
// pack, the spell over, another area than the caster's). Then (the owner, 2026-11-24, on 0.99.147: "the sizzling sound
// isn't very "sizzly". How can I customize that? And cadd a little bit of smoke coming out of the equipment affected by
// the heat metal?") a little smoke with it: one lasting effect - a wisp of smoke, its sound looping (SoundDuration) - in
// four visualeffects rows (data/rows/visualeffects.sizzle.txt, made by tools/data/heat/build.js from the VFX Bench draft
// tools/data/vfx/n5_heat_sizzle.vfx), one per place the object can be: the chest (armour), the right hand (a weapon in
// the main hand), the left hand (a shield or the off hand's) and where a dropped one lies (an invisible object there).
enum class HeatSizzle { kNone, kOnHolder, kAtItem };
HeatSizzle HeatMetalSizzle(HeatLook look);
constexpr int kHeatSizzleVfx = 1593;        // NWN5E_HEAT_SIZZLE: the chest (n5_heat_sizzle)
constexpr int kHeatSizzleVfxRight = 1594;   // NWN5E_HEAT_SIZZLE_R: the right hand (n5_heat_sizzle_r)
constexpr int kHeatSizzleVfxLeft = 1595;    // NWN5E_HEAT_SIZZLE_L: the left hand (n5_heat_sizzle_l)
constexpr int kHeatSizzleVfxGround = 1596;  // NWN5E_HEAT_SIZZLE_GROUND: the object where it lies (n5_heat_sizzle)
// The row for a look; -1 for none.
int HeatMetalSizzleVfx(HeatLook look);
// A weapon a hand can hold (baseitems.2da): the metal ones, and the bows, crossbows, club, quarterstaff, sling, darts
// and whip; not ammunition, shields or creature weapons.
bool WeaponBaseItem(int base_item);
// Heat Metal's save only when the creature took damage from it (owner, 2026-11-22: "fix it"; SRD 5.2.1: "If a
// creature is holding or wearing the object and takes the damage from it, the creature must succeed on a Constitution
// saving throw"). `heard`: the hit points and temporary ones the engine's damage handler took (OnApplyDamage, -1: not
// heard); `lost`: the hit points (and temporary ones) gone between before and after it. Immune, or all of it absorbed:
// 0 - no save, no drop, no Disadvantage; Resistance still leaves some taken.
int DamageTakenOf(int heard, int lost);

// The owner's build 1b answers (2026-11-22), 1: an NPC caster's own Bonus Action repeats - Spiritual Weapon's Strike
// (moving the force), Heat Metal: Again - happen by chance each round they could ("make it a probability dependent on
// their int/wis, whichever one is highest"): `base`% + `per_mod`% for each point of the higher of its Intelligence and
// Wisdom modifiers, kept from 10% to 95% ([rules] npc_bonus_repeat_base 50, npc_bonus_repeat_per_mod 10: 10 is 50%,
// 16 is 80%, 6 is 30%). Its Bonus Action is spent only when it happens.
constexpr int kNpcBonusRepeatLeast = 10;
constexpr int kNpcBonusRepeatMost = 95;
int NpcBonusRepeatChance(int intelligence, int wisdom, int base, int per_mod);
bool NpcBonusRepeats(int chance, int d100);  // the d100 (1-100) at or under the chance
// The owner's CL-7 (2026-11-24: "didn't manage to get casted on again"): when an NPC caster's repeat is asked - once
// a round of its own. A combat round of its that ended since the last ask (`rounds_now` past `rounds_then`) asks once
// half a round (3 s of game time) has gone by since it; with no round of its ending (an archer that's never fought
// back: CL-7's orc attacked every 5 s and no round end was counted for it), the clock asks every 7 s. `ms_since` is
// game time since the last ask (the cast the first).
constexpr long long kNpcRepeatHalfRoundMs = 3000;
constexpr long long kNpcRepeatNoRoundMs = 7000;
bool NpcRepeatRoundNow(uint32_t rounds_then, uint32_t rounds_now, long long ms_since);
// The owner's DT-6c (0.99.155: "Still doesn't do vampiric touch:again"): the creature an NPC caster's repeat aims at.
// The engine's attack target reads none between swings (0.59.9's charm), and a repeat is asked just as a round of the
// caster's ends - DT-6c's orc, fighting the player in melee, was asked at round ends and found "no living enemy it
// attacks" each time. So its fight's records are read in order - its attack target, its attempted attack target, its
// combat round's target, its queued attack, the attack it carries out, then the creature it last rolled an attack at
// if that was within kNpcRepeatSwingMs of game time (a round and a half) - and the first naming a living enemy (not
// itself, not none) is the one. Returns its index in `seen`, or -1 with none.
constexpr long long kNpcRepeatSwingMs = 9000;
struct NpcFoeSeen {
  uint32_t id = 0;            // 0 or OBJECT_INVALID (0x7F000000): none
  bool living_enemy = false;  // a creature, not dead or dying, its enemy
  bool swing = false;         // the last swing's record (not an order)
  long long swing_ms = 0;     // its game ms since that roll
};
int NpcRepeatFoe(const std::vector<NpcFoeSeen>& seen, uint32_t self);

// 3 ("Walk over and cast"): a touch Bonus Action spell (Dragon's Breath) at a willing creature out of reach - the caster
// walks to it, as NWN's own touch spells do, then casts; every check is made before the walk and again at its end.
// Still out of reach at the walk's end (it moved away): refused.
enum class TouchReach { kCast, kWalk, kTooFar };
TouchReach BonusSpellTouchReach(int feet, bool out_of_reach, bool walked);
// Heat Metal: Again - a Bonus Action on a later turn (not the cast's), at an object someone holds or wears, within 60
// feet (18.29 m, plus `slack`).
enum class HeatAgain { kOk, kCastThisTurn, kNotHeld, kOutOfRange };
HeatAgain HeatMetalAgainNow(bool cast_this_turn, bool held_or_worn, float metres, float slack);
// The Sorcerer's alone of the arcane spells NWN's one Wiz_Sorc column shares: not the Wizard's - Sorcerous Burst
// (cantrips.h), Flame Blade.
bool SorcererOnlySpell(int row);
const std::vector<int>& SorcererOnlyRows();
// A spell's own action while it lasts - a feat beside the spell in the radial (its levels, then the action), and on
// the quickbar: Hunter's Mark: Move (0.99.20), Spiritual Weapon: Strike, Flame Blade: Evoke (Heat Metal: Again is in its
// menu, rules::ChoiceOptionFeat). Null
// for any other spell.
struct SpellActionLeaf {
  int spell = -1;
  int feat = -1;
  const char* spell_name = "";
  const char* label = "";
};
const SpellActionLeaf* SpellActionLeafOf(int spell);
// Flame Blade's blade at a creature update (0.99.117's fix): in the hand; not yet - its equip on its way, for `grace_ms`
// after it was made, until it's first seen there; or let go - it disappears.
enum class BladeHand { kHeld, kOnItsWay, kLetGo };
BladeHand FlameBladeHand(bool in_hand, bool seen_held, uint64_t ms_since_made, uint64_t grace_ms);
// The spell's end puts the weapon the blade replaced back in the hand - when there was one and the hand holds the blade
// or nothing (let go of: the blade's gone, the hand empty); another weapon there is the creature's own choice, kept.
bool FlameBladePutsBack(bool had_old_weapon, bool hand_holds_blade, bool hand_empty);
// A Bonus Action spell's order: its row, or one of its menu's (Dragon's Breath's types) - cast through its feat.
bool IsBonusActionSpellOrder(int row);

// ===== #39 level 3, build 1a (owner, 2026-11-24: "Take your recommendations for the rest"; SRD 5.2.1). NWN's rows
// rewritten, the Sorcerer's and the Wizard's:
// - Fireball (58): every creature in a 20-foot-radius Sphere at a point within 150 feet, a Dexterity save for half of
//   8d6 Fire; 1d6 more a slot level above 3; flammable objects in it not worn or carried start burning (Q3,
//   rules/burning.h).
// - Lightning Bolt (101): every creature in a 100-foot-long, 5-foot-wide Line from the caster toward the point aimed
//   at, a Dexterity save for half of 8d6 Lightning; 1d6 more a slot level above 3. Q2 A: the Line stops at the first
//   Total Cover on its way (a wall, a shut door, a placeable's or a tile's box: nwn5e's own sight test), its beam drawn
//   only to there.
constexpr int kFireball = 58;
constexpr int kLightningBolt = 101;
constexpr int kFireballFeet = 20;
// Build 1b: Counterspell (new row 1280; rules/counterspell.h) - a Reaction nwn5e takes as an enemy's cast begins.
constexpr int kCounterspell = 1280;
constexpr int kLightningBoltFeet = 100;
constexpr int kLightningBoltWidthFeet = 5;
// A creature `along` metres ahead of the caster toward the point and `side` metres to the side is in a Line `length`
// long and `width` wide when part of it is (`slack`: its own half-width) - not behind the caster.
bool InLine(float along, float side, float length, float width, float slack);
// The Line's length: its full `full` metres, or less where the first Total Cover meets it (`blocked_at` metres from
// its origin; 0 or less: nothing in the way).
float LineLength(float full, float blocked_at);

// ===== #39 level 3, build 2 (owner, 2026-11-24: "you can start building #39"; Q4 A - the spells NWN lacks too; Q8 A -
// Mass Healing Word's six chosen for you), SRD 5.2.1:
// - Call Lightning (NWN's row 11, rewritten; Druid; Concentration up to 10 minutes): a storm cloud, a 60-foot-radius
//   Cylinder over a point within 120 feet; a bolt at a point under it - each creature within 5 feet of the point a
//   Dexterity save, 3d10 Lightning or half; again as a Magic action while it lasts (Call Lightning: Again, feat 1578);
//   1d10 more outdoors in a storm and for each slot level above 3.
// - Vampiric Touch (NWN's row 188, rewritten; Sorcerer, Wizard; Concentration up to 1 minute): a melee spell attack,
//   3d6 Necrotic on a hit and half of the damage dealt regained as Hit Points; again on each of your turns as a Magic
//   action (Vampiric Touch: Again, feat 1579); 1d6 more for each slot level above 3.
// - Spirit Guardians (new; Cleric; Concentration up to 10 minutes): a 15-foot Emanation; the creatures it affects have
//   their Speed halved in it and make a Wisdom save - 3d8 Radiant (Necrotic if you're evil) or half - when it enters
//   their space, when they enter it or end their turn there, once a turn each; 1d8 more for each slot level above 3.
// - Mass Healing Word (new; Bard, Cleric; a Bonus Action, Verbal only): up to six creatures within 60 feet regain 2d4
//   + your spellcasting ability modifier; 1d4 more for each slot level above 3.
// - Revivify (new; Cleric, Druid, Paladin, Ranger; Touch; a diamond worth 300+ GP, consumed): a creature that died
//   within the last minute revives with 1 Hit Point.
constexpr int kCallLightning = 11;         // NWN's Call Lightning, rewritten
constexpr int kVampiricTouch = 188;        // NWN's Vampiric Touch, rewritten
constexpr int kCallLightningAgain = 1281;  // its bolt again (feat 1578: a Magic action, no slot)
constexpr int kVampiricTouchAgain = 1282;  // its attack again (feat 1579: a Magic action, no slot)
constexpr int kSpiritGuardians = 1283;
constexpr int kMassHealingWord = 1284;
constexpr int kMassHealingWordBonus = 1285;  // its Bonus Action: the row its feat casts (no class lists)
constexpr int kRevivify = 1286;
constexpr int kFeatCallLightningAgain = 1578;
constexpr int kFeatVampiricTouchAgain = 1579;
constexpr int kFeatMassHealingWord = 1580;
constexpr int kCallLightningRangeFeet = 120;
constexpr int kCallLightningCloudFeet = 60;  // the cloud's radius: a bolt's point is under it
constexpr int kCallLightningBoltFeet = 5;    // each creature within 5 feet of the point
constexpr int kCallLightningMinutes = 10;
constexpr int kVampiricTouchMinutes = 1;
constexpr int kSpiritGuardiansFeet = 15;
constexpr int kSpiritGuardiansMinutes = 10;
constexpr int kMassHealingWordFeet = 60;
constexpr int kMassHealingWordTargets = 6;
constexpr int kRevivifySeconds = 60;  // "a creature that has died within the last minute"
// Call Lightning: 3d10, 1d10 more for each slot level above 3, and 1d10 more cast outdoors in a storm.
int CallLightningDice(int slot_level, bool storm);
// "If you're outdoors in a storm when you cast this spell" - nwn5e: the caster's area is above ground and not an
// interior, and its weather (NWN's GetWeather: 0 clear, 1 rain, 2 snow) is rain or snow.
bool OutdoorsInAStorm(bool interior, bool above_ground, int nwn_weather);
// A bolt's point is under the cloud: within its 60-foot radius of the cloud's centre, in the plane (`slack`: a
// creature aimed at - its own half-width).
bool UnderTheCloud(float metres_from_centre, float slack);
// Call Lightning: Again - while the spell lasts, at a point under the cloud the caster can see, in the cloud's area.
enum class BoltAgain { kOk, kOtherArea, kNotUnder, kNotSeen };
BoltAgain CallLightningAgainNow(bool same_area, float metres_from_centre, float slack, bool seen);
// Vampiric Touch: "you regain Hit Points equal to half the amount of Necrotic damage dealt" (rounded down).
int VampiricTouchHealing(int damage_dealt);
// #39 DT-6d (owner, 2026-11-30: "go with your recommendations"): Vampiric Touch: Again's touch, checked again as it
// goes off - the creature within the caster's reach (its edge distance `edge_metres` within 5 feet and `slack`) and
// not behind Total Cover from it. Out of reach is named first; either way no touch, its action spent.
constexpr int kVampiricTouchReachFeet = 5;
enum class DrainReach { kReaches, kOutOfReach, kTotalCover };
DrainReach VampiricTouchAgainReaches(float edge_metres, float slack, Cover cover);
// Spirit Guardians' damage: Radiant, or Necrotic if the caster is evil.
uint32_t SpiritGuardiansDamageType(bool caster_evil);
// "you can designate creatures to be unaffected by it" - nwn5e's default (2026-11-24, put to the owner): the caster,
// its allies and creatures not hostile to it are unaffected; its enemies are affected.
bool SpiritGuardiansAffects(bool is_caster, bool enemy);
// Its Speed in the Emanation: halved, for a creature it affects (`inside`).
float SpiritGuardiansSpeedFactor(float factor, bool inside);
// Mass Healing Word's six (Q8 A: "the six most hurt allies within 60 feet you can see"): of those within range, the
// caster and its allies it can see who have Hit Points missing - the most missing first (ties: the smaller share of
// their maximum left, then the caster); six at most.
struct HealCandidate {
  uint32_t id = 0;
  int missing = 0;  // its maximum Hit Points less its current ones
  int maximum = 1;
  bool ally = false;  // the caster, or a creature friendly to it
  bool seen = false;  // the caster sees it (itself: always)
};
std::vector<uint32_t> MassHealingWordTargetsOf(uint32_t caster, std::vector<HealCandidate> candidates);
// Revivify: a dead creature (not one dying), raiseable (a module's SetIsDestroyable can forbid it), dead for no more
// than a minute of game time (`ms_since_death`; -1: not known - it died before this game was loaded).
enum class Revive { kOk, kNotDead, kNotRaiseable, kUnknown, kTooLate };
Revive RevivifyNow(bool dead, bool raiseable, long long ms_since_death);

}  // namespace rules
