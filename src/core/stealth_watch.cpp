// The stealth watch: once a second while a player character is in stealth mode,
// one pass over the hostile creatures near it.
// - Markers (0.26.0; owner, 2026-10-25: "how possible is it to show enemys' sight
//   ranges?" - "build your recommendation"): an eye over each hostile within 40 m
//   that sees it, an ear over one that only hears it - the game's Spot / Listen
//   icons by name in nwn5e's models (tools/data/stealth_marker.py; visualeffects
//   1571 / 1572). `stealth_marker`.
// - Rings (0.27.0; owner: "next up we'll add the range indicators"): the nearest
//   stealth_rings hostiles (within 45 m) get a ring on the ground at how far they
//   see (amber) and hear (blue, dashed) - each creature's own distances, the
//   engine's +0x7b0 sight / +0x7b8 hearing (+0x7b4 / +0x7bc while it fights:
//   what DoSpotDetection / DoListenDetection use), written on it as locals by the
//   creature update and shown by the nearest of the ring models
//   (tools/data/stealth_rings.py; visualeffects 1573-1592). `stealth_rings`.
//   Vision cones (0.29.0; owner: "Go with option 2"): with the 2024 rules'
//   hiders_need_search, a calm hostile sees a hider only inside its vision cone
//   (rules_perception.cpp, vision_cone degrees), so its sight shows as that cone
//   - filled, translucent, turning with its facing (visualeffects 1610-1649:
//   60 / 90 / 120 / 150 degrees x the radii; owner: "Vision cones should be 90
//   degrees, and they should be filled") - and a searching one's (detect mode,
//   or in combat with alert_creatures_search) as the full ring: it sees all
//   round. A hostile that finds the character takes it out of stealth mode
//   (rules_perception.cpp, found_ends_hiding), so all of it goes then.
//   The cone's colour (owner: "different colors depending on how easy it would
//   be for the enemy to spot the PC ... from 50% alpha red for very likely to 20%
//   alpha yellow for very unlikely"): a calm enemy's look isn't a roll but its
//   passive Perception, so the colour is its margin over the hider's Stealth as
//   the engine adds it up (rules_perception.cpp SpotMargin, once a second). Since
//   #193 (owner, 2026-11-29: "If there's no danger the cone should be green, yellow
//   for mild danger of being seen, increasing through orange to red where there
//   should be no need for a roll and the player should be detected immediately")
//   four colours, the danger of being seen (rules::ConeColourOf): green -10 or
//   less (no chance: even a searching enemy's 20 falls short; the faintest),
//   yellow -9 to -5 (a searching enemy needs 16-20), orange -4 to 0 (it needs
//   11-15), red 1 or more (its calm look sees you; the strongest). A margin counts
//   the moment's terms (a still hider's -5, a still guard's +5), so moving or
//   stopping can change it.
//   Red finds at once (#193): in its once-a-second weighing, a calm hostile whose
//   cone turns or stays red, its rings drawn in the last pass, with the hiding
//   player character inside its cone as drawn (inside a drawn slice, within its
//   length; a cone not drawn in slices yet: vision_cone on its facing, within its
//   sight) looks for it now (rules_perception.cpp LookForHiderNow: the engine's
//   own check of it, as a look on its timer) - found, the hide ends as any look's
//   find does (found_ends_hiding: out of stealth mode, told why, markers, rings and
//   cones off), within about a second rather than at the engine's next detection
//   (up to 6 s). Each such look logged ("stealth: ... cone is red ..."). Needs
//   found_ends_hiding and the calm cones (perception faithful, hiders_need_search,
//   vision_cone 1-359, stealth_rings); off, nothing changes.
//   Seen clearly is found (#197; owner, 2026-11-30: "I fall with camp 2"): in the
//   same weighing, a hostile - calm or searching - that has the hiding player
//   character in its cone (as the sight checks read it) within its sight (not
//   blinded, the hider not Invisible to it, the engine's line from its eyes clear),
//   in bright light (the light rule on), with less than Three-Quarters Cover from it
//   and not obscured to it
//   (rules::SeenClearly, #195's facts: rules_perception.cpp SeesHiderClearly) shows
//   its cone red whatever the margin and looks now, its look finding the hider
//   whatever the Stealth total (a searching one's d20 too). Logged ("stealth: ...
//   sees ... clearly ..."). The same switches as the red find.
//   Cut at walls (#9 c; owner, 2026-11-15: "yes" - "How hard to do is this though?": the rule already needs a
//   clear line, the drawing is the work): with cone_walls, a calm hostile's cone is drawn as 15-degree slices
//   (visualeffects 2260-2899, tools/data/stealth_rings.py), each as long as its line of sight along the slice's
//   middle - the engine's CNWSArea::ClearLineOfSight from its eyes (+1 m), as its own perception calls it -
//   rounded down to a drawn length (1 ... 50 m; rules/cone_slices.h), never past its sight. Measured once a
//   second, in the pass, for the hostiles whose rings were drawn in the last one (the nearest stealth_rings, so at
//   most 6 x 6 slices a second by default), just before the pass puts them on; each slice its own effect, changed
//   only when its row does. Until a creature's first slices are measured its whole cone shows. The rule agrees
//   (ConeCutsSight, rules_perception.cpp): a calm hostile whose cone is drawn in slices sees a hider only inside a
//   drawn slice, no farther than its length, read from the rows drawn - so it never sees past where its slice is
//   cut; the engine's own line of sight still applies inside a slice (a pillar off the slice's middle still hides
//   you), so the drawing may show more than it sees, never less.
//   A searching hostile's cone (#9; owner, 2026-11-22: "if idle being lowest alert mode has a cone, any mode should
//   have it as well" - the sweep, then "the sweeping 120 cone is very very annoying" - "1.A"): a searching hostile
//   (detect mode, investigating, or in combat with alert_creatures_search) keeps a cone - search_cone degrees (90,
//   the calm width) - on its real facing, and glances about while it stands (Glance below): its cone moves only when
//   it turns. The slices go all round the creature (24 positions: visualeffects 2260-2899 the front ten, 3060-3955
//   the rest; a wide search_cone uses them). The all-round ring shows only with search_cone 0 or 360, or no cones at
//   all. Each drawn creature's cone is kept on it from its own update, not the pass: its lengths measured a position
//   at a time (2 an update, 240 sight lines a second at most for all; again when it moves 0.5 m or turns 7.5
//   degrees, else every 3 s), unmeasured ones drawn to its sight, and redrawn when its rows change (10 a second at
//   most) - only the slices that change. cone_walls=0 draws the slices uncut.
//   Its glances (rules/search_glance.h): while a player character hides, a searching hostile within 40 m of it that
//   stands still (300 ms) turns - SetFacing at once, outside its action queue - search_glance_min_degrees ..
//   _max_degrees (45-90), the first toward where it heard the hider when that is 1.5 m away or more, then to either
//   side in turn, each held search_glance_min_ms .. _max_ms (1.5-2.5 s). Only when its current action is a wait
//   (an investigation's 6 s at the noise, #133's 3 s) or it has none: never while it walks (its walk's own facing),
//   plays the investigation's head turns, fights or casts - so it doesn't fight the investigation. Each glance logged
//   (300 lines at most).
//   Light shortens each slice (#9; owner, 2026-11-22: "If they can't see me because of the light level I'd expect the
//   cone to be mush shorter to show where detection is possible" - "2. Mostly A, but if there's an illuminated patch
//   further out, there should not be an island of vision, it should form a contiguous slice of detectability"): with
//   cone_light (and the light rule, stealth_light), each slice reaches only to the farthest point along it where this
//   creature could spot a hider - in dim light or brighter by the light estimate the rules use, or in darkness within
//   its darkvision (feat 228 or the darkvision visual 182, 18 m; rules_perception.cpp DarkvisionReach) - capped by the
//   wall's cut and its sight, and contiguous: a dark stretch before a lit patch is part of the slice
//   (rules::SeeableReach). Sampled every metre along the slice's middle, from the far end in (the first lit sample is
//   the reach; one sight line from a light to a sample only when that light reaches it). The lights: once a second
//   the pass lists them (lit placeables with their own reach, tile flames, light effects 153-180 on creatures and
//   placeables within 60 m, not the hider's own) into nwn5e_light_map; a change (a light put out, broken, lit)
//   makes every slice stale. Full reach where the area itself is lit (outdoors, lit 30+: daylight, moonlight) or the
//   hider carries a light. The rule follows it (rules_perception.cpp LightTerm): in darkness inside such a drawn
//   cone a hider can be seen, at -5 (Disadvantage), as in dim light.
//   Idle guards look about (#9 d; owner, 2026-11-15: "yes, sounds fun but we have to tune this"): while a player
//   character hides, each calm hostile within 40 m of it looks about now and then - every idle_look_min_seconds ..
//   idle_look_max_seconds (8-16) at random, it turns idle_look_min_degrees .. idle_look_max_degrees (40-120) left or
//   right of its post's facing (SetFacing), holds the look idle_look_hold seconds (3; the look-far animation) and
//   turns back to its post's facing - so its cone sweeps. All queued as actions, so anything the creature does of
//   its own (it hears you, a fight) takes over; its next look starts from its post again, so a look cut short
//   doesn't leave it turned for good. Not one fighting, searching, investigating a noise, hiding, someone's
//   associate, or with any action under way or queued (walking a route, sitting ...; rules/idle_look.h), nor one in
//   a conversation or not commandable. Its first look comes a whole wait after you hide (not at once), and only
//   while a player character hides: cheaper (no turning or script runs for creatures nobody watches) and fair -
//   the looks only matter to a hider's cones, and calm hostiles see a hider only in them. Each look logged (who,
//   the turn, the next look's time; 300 lines at most), and why one doesn't look when that changes (60 at most).
// - The light gem (#9 a; owner, 2026-11-15: "Sure, let's trial a light gem"): with light_gem, the player character's
//   light is worked out twice a second while it hides - the light alone half way between passes - for the gem on
//   the HUD (light_gem_panel.cpp), which shows it; the light rule gets the fresher value too.
// - Heard, not seen (0.27.0; owner: "for the hearing detection, do option 2"):
//   2024 rules (perception=faithful) - finding a hider by hearing is finding it,
//   so a hostile that hears it but doesn't see it investigates: it walks to where
//   the sound came from in search mode (detect: a rolled Perception, SK5), looks
//   about, waits 6 s (a 6 s detection pass always falls there: its rolls are what
//   find the hider - hiders_need_search), walks back. Not one in combat, in conversation, plot, someone's
//   associate or not commandable; again after 25 s at most. NWN's own AI never
//   acts on hearing ("DO NOT RELY ON HEARING FOR ENEMY DETECTION",
//   nw_c2_default2) beyond a head scratch within 7 m. `heard_investigates`.
//   #9 (owner, 2026-11-22: "When an enemy goes into search mode they take quite a long time before actually moving
//   to where they heard a sound"; "The cones also appear and disappear when an enemy is actively searching"): its
//   move to the sound goes ahead - #136's hook had turned it into #133's search (it ends within 1 m of the hider),
//   whose move then queued behind this investigation's head turns, 6 s wait, walk back and detect off, all at its
//   post: about 10 s standing, detect mode off for a second (the cone back) and the next investigation's
//   ClearAllActions cancelling the walk (rules::OwnInvestigationMove).
// - Light (0.32.0; owner: environmental light, "do the sensible distances"):
//   the light where the hiding character stands, for rules_perception.cpp's G
//   (local nwn5e_light_level, + 1): bright - within 4 m of a lit placeable
//   (GetPlaceableIllumination: braziers, torch brackets ...), or the inner half
//   of a light effect's radius (VFX_DUR_LIGHT_*: 5 / 10 / 15 / 20 m), or
//   carrying a light, or an outdoor area lit 110+ (its sun or moon ambient +
//   half its diffuse, by the time of day; 0-255); dim - within 9 m of a lit
//   placeable or a light effect's radius, or an outdoor area lit 30+; else dark.
//   Indoors / underground the area's own light doesn't count (0.32.1; owner: a
//   small empty room with no light near showed dim - the Training Halls' moon
//   ambient 58 had made the whole area dim). Measured on the
//   Training Halls at night: moon ambient 58 (dim), braziers and torch brackets
//   found lit at 3.9 - 7.8 m. The character is told when it changes.
//   Torches built into the tiles (0.36.0, M3): on a tile with a source light on,
//   bright; on the 8 tiles round it, dim. The tile light getters take the tile's
//   GRID coordinate (x / 10, y / 10) as the location's vector; 0.32.0 passed
//   metres, so they read -1 and tile torches never counted. 0.37.0 (owner: a
//   room lit only by small candles still showed "in light"): by each flame's
//   own place instead - light_sources.cpp puts a stand-in (tag nwn5e_flame_...)
//   where the tile model's flame is - a bright colour (odd: white, pale) bright
//   within 4 m and dim within 7.5 m, a pale dark one (even: half as bright) dim
//   within 4 m; a doused one nothing. Their light zones show as rings too,
//   drawn on the floor below the flame. 0.37.2 (owner: "I'm seeing some light
//   sources affecting my character through a wall"): a light counts only with a
//   clear line from it to the hider's chest (LineOfSightVector, from half a
//   metre out of the light toward the hider so its own model or wall doesn't
//   block it) - lit placeables, light effects and tile flames alike. The
//   game's own lighting may still shine through walls on screen. Its light
//   zone rings show only for a light with that clear line too. 0.38.0 (owner:
//   "we can also try the light reach by brightness"): a lit placeable's reach is
//   its own, by its light colour's brightness (light_sources.cpp keeps it on it:
//   nwn5e_light_bright / _dim in cm, -1 none; a brazier 4 / 9 m, a candle 2 /
//   4.5 m), and its zone rings match; one without them (loaded before 0.38.0)
//   keeps 4 / 9 m. (Owner, 2026-10-25, on candles not lighting: "I don't mind
//   single candles being just there, but not counting as actual sources of
//   light" - left so.)
//   `stealth_light` (2024 perception). Light zones (0.32.1; owner: "Light
//   sources should have a circle indicator so the player can see where they
//   take effect"): while hiding, unless the area is bright everywhere, each lit
//   placeable within 30 m shows a pale solid ring at 4 m (bright ends) and a
//   dashed one at 9 m (dim ends), a light effect of radius r at r/2 and r
//   (tools/data/stealth_rings.py rows 1820-1835).
// All from the engine's own perception (GetObjectSeen / GetObjectHeard), so what
// decides it shows: the 2024 Stealth against passive Perception, line of sight,
// EE's night light terms (at night a watcher without a light or darkvision
// visual spots at -5, a hider carrying a light at +10) and the area's Spot
// modifier. Markers and rings go when it stops hiding, and an area's leftovers
// when it is entered.
// - Henchmen (0.35.0; owner, 2026-10-25: "If they're following the PC they
//   should also enter stealth mode. If they have been asked to stand their
//   ground they should not" - "go with all your recommendations"): once a
//   second while the player character hides, its henchmen enter stealth mode -
//   not one set to Stand your ground (NW_ASSOCIATE_MASTER bit 0x08000000, what
//   the radial menu sets), down, dead, fighting, elsewhere, or found since the
//   player hid (rules_perception.cpp F: local nwn5e_found_out). For the first 2
//   s a stand-ground one in stealth mode is taken out (the SoU / HotU henchman
//   scripts copy the master's mode whatever the order); after that the player's
//   own order stands. When the player stops hiding, following henchmen leave
//   stealth mode with it. `henchmen_follow_stealth`, both rule modes. A hiding
//   henchman gets its own light level and see-through look (and outline,
//   stealth_ghost.cpp) - HS3 - while the markers, rings and cones stay the
//   player character's (HS4).
// - The see-through look's opacity (0.35.0, RB1): the light's step less 2% per
//   point of Stealth bonus beyond ability + proficiency (Expertise, items,
//   spells), 30% at least (rules::StealthOpacity).

#include <windows.h>

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <random>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

#include "config.h"
#include "creature.h"
#include "creature_update.h"
#include "ee_layout.h"
#include "effects.h"
#include "engine.h"
#include "hooks.h"
#include "light_gem_panel.h"
#include "log.h"
#include "object_cover.h"
#include "rules/cone_slices.h"
#include "rules/cover_objects.h"
#include "rules/idle_look.h"
#include "rules/search_glance.h"
#include "rules/skills.h"

const rules::GlanceTuning* EmergencyGlanceFor(uint32_t creature);  // emergency_watch.cpp (#9)

bool SpotMargin(void* observer, void* hider, int* margin);  // rules_perception.cpp
bool StealthParts(void* creature, int* extra, bool* proficient);  // rules_skills.cpp
int CarriedLightRadius(void* creature);                      // rules_perception.cpp
void SetStealthOpacity(uint32_t id, float opacity);          // stealth_ghost.cpp
bool StealthGhostOn();                                       // stealth_ghost.cpp
bool HeardSpot(uint32_t observer, uint32_t hider, float* x, float* y);  // rules_perception.cpp (#9)
float DarkvisionReach(void* creature);                                    // rules_perception.cpp (#9)
bool LookForHiderNow(void* observer, void* hider, bool clearly);          // rules_perception.cpp (#193, #197)
bool SeesHiderClearly(void* observer, void* hider, float sight, int pass, float* metres);  // rules_perception.cpp
int DrawnConeSees(void* observer, void* hider, float* metres, float* reach);  // below (#9 c)

namespace {

constexpr int kSeenRow = 1571;   // NWN5E_STEALTH_SEEN: an eye
constexpr int kHeardRow = 1572;  // NWN5E_STEALTH_HEARD: an ear
constexpr int kSightRingRow = 1573;
constexpr int kHearRingRow = 1583;
constexpr int kConeRow = 1610;  // + 40 x the colour + 10 x the angle's index + the radius' index
constexpr float kConeAngles[] = {60, 90, 120, 150};  // tools/data/stealth_rings.py
constexpr float kRingRadii[] = {5, 10, 15, 20, 25, 28, 30, 35, 40, 50};  // tools/data/stealth_rings.py
constexpr size_t kSightRange = 0x7b0;  // float, metres; +4 in combat (DoSpotDetection)
constexpr size_t kHearRange = 0x7b8;   // float, metres; +4 in combat (DoListenDetection)
// Once a second - but a creature that starts or stops hiding is handled at
// once (0.40.3; owner: "when turning off stealth mode it takes a while for the
// light markers, vision cones and hearing markers to disappear, can these be
// expedited?" - up to a second's wait for the next check).
constexpr uint64_t kCheckMs = 1000;
constexpr const char* kVarSightRing = "nwn5e_sight_ring";
constexpr const char* kVarHearRing = "nwn5e_hear_ring";
constexpr const char* kVarConeRing = "nwn5e_cone_ring";  // > 0 a cone row; 0 calm sees all round; -1 calm sees nothing
// Each creature's own lift for its cone and rings, centimetres (owner, 2026-10-25:
// "some z-fighting on the cones ... weird interference patterns when they
// overlap"): overlapping ones never share a height. Fixed per creature (its id),
// put on with EffectVisualEffect's vTranslate.
constexpr const char* kVarRingLift = "nwn5e_ring_lift";

struct Watch {
  bool on = false;  // markers or rings may be up in the area
  void* area = nullptr;
  uint64_t next = 0;
  uint64_t half = 0;  // #9 a: the light alone, half way to the next pass
  int passes = 0;   // passes since it started hiding
};
std::unordered_map<uint32_t, Watch> g_watches;  // by player character
std::unordered_map<uint32_t, int64_t> g_rings;  // by creature: the rows written on it (sight, hearing, cone)
bool g_investigate = false;
uint32_t g_hider = 0;                            // the hiding player character the cones are coloured against
std::unordered_map<uint32_t, uint64_t> g_next_colour;  // by creature: when its colour is weighed again
std::unordered_map<uint32_t, int> g_colour;            // by creature: its cone's colour (rules::ConeColourOf)

// #9 c: the cones cut at walls.
struct Vec3 {
  float x, y, z;
};
using ClearLineOfSightFn = int (*)(void* area, Vec3 from, Vec3 to, Vec3* hit, uint32_t* hit_object, uint32_t from_id,
                                   uint32_t to_id, int flag);
using ComputeHeightFn = float (*)(void* area, Vec3 at);
ClearLineOfSightFn g_clear_line_of_sight = nullptr;
ComputeHeightFn g_compute_height = nullptr;
int g_pass = 0;                     // the hiding player character's last pass (its nwn5e_watch_pass)
// #9 c: each creature's cone near the hiding player character, kept in slices round it.
struct ConeState {
  int length[rules::kConeSlicePositions];    // each position's measured length (an index; -1 blocked at its feet)
  int epoch_of[rules::kConeSlicePositions];  // the anchor it was measured from (-1 never)
  int light_of[rules::kConeSlicePositions];  // the light map it was measured with
  uint32_t cut_by[rules::kConeSlicePositions];  // #166: what cut it, as last logged (0 none logged yet)
  uint64_t at[rules::kConeSlicePositions];   // when
  int epoch = 0;
  bool anchored = false;
  float ax = 0.0f, ay = 0.0f, af = 0.0f;  // the anchor: where it stood and faced (degrees) when measured
  bool searching = false;
  int drawn[rules::kConeSlicePositions];  // the rows on it now (its effects nwn5e_cs<position>)
  int drawn_sig = 0;
  uint64_t next_draw = 0;
  bool told_dark = false;                 // its darkvision logged
  ConeState() {
    for (int k = 0; k < rules::kConeSlicePositions; ++k) {
      length[k] = 0;
      epoch_of[k] = -1;
      light_of[k] = -1;
      cut_by[k] = 0;
      at[k] = 0;
      drawn[k] = 0;
    }
  }
};
std::unordered_map<uint32_t, ConeState> g_cones;
// #9: a searching creature's glances.
struct Glancer {
  float x = 0.0f, y = 0.0f;  // where it was at its last update
  uint64_t still_since = 0;  // standing there since
  int n = 0;                 // this stand's glances so far
  float base = 0.0f;         // its facing when the stand began (degrees)
  bool has_toward = false;
  float toward = 0.0f;       // toward where it heard the hider (degrees)
  bool left_first = true;
  uint64_t next = 0;         // its glance's hold is over
};
std::unordered_map<uint32_t, Glancer> g_glancers;
rules::GlanceTuning g_glance;
constexpr int kTestsPerSecond = 240;     // sight lines a second, all creatures together
constexpr int kPositionsPerUpdate = 2;   // positions measured in one creature update
constexpr uint64_t kDrawEveryMs = 100;   // a creature's cone redrawn at most this often
constexpr uint64_t kRemeasureMs = 3000;  // a still creature's lengths again after this (a door may have opened)
struct CostWindow {
  uint64_t start = 0;
  int tests = 0;
  int positions = 0;
  int samples = 0;  // light samples (#9)
  double ms = 0.0;
  std::unordered_set<uint32_t> creatures;
};
CostWindow g_cost;
// #9: the lights round the hiding player character (its pass's light map), for the light-shortened slices.
struct LightSource {
  float x, y, z;       // where its light comes from (a sight line starts half a metre out of it)
  float dim;           // metres: its light reaches this far (dim at least)
};
struct LightMap {
  bool known = false;   // read this hide
  bool area_lit = false;  // the area lit (outdoors, 30+): no shortening
  bool hider_lit = false;  // the hider carries a light: no shortening
  std::vector<LightSource> sources;
  std::string text;     // as listed (a change: every slice stale)
  int epoch = 0;
};
LightMap g_lights;

// #9 d: idle guards looking about.
struct Looker {
  uint64_t next = 0;  // ms: when it may look about next
  bool has_post = false;
  float post_x = 0.0f, post_y = 0.0f, post_facing = 0.0f;  // where it stands and faces between looks
  rules::IdleLookBlock last = rules::IdleLookBlock::kNone;
};
std::unordered_map<uint32_t, Looker> g_lookers;  // by creature, within reach of the hiding player character
rules::IdleLookTuning g_look;
std::mt19937 g_look_dice;
void* g_hider_area = nullptr;  // the hiding player character's area and spot, at its last pass
float g_hider_x = 0.0f, g_hider_y = 0.0f;

bool IdleLookOn() {
  return g_config.idle_look && g_config.perception == rules::RuleVariant::kFaithful && g_config.hiders_need_search &&
         g_config.vision_cone > 0 && g_config.vision_cone < 360;
}

double LookRoll() { return std::uniform_real_distribution<double>(0.0, 1.0)(g_look_dice); }

// The cones drawn in slices (calm ones, and searching ones with the sweep).
bool ConesOn() {
  return g_config.stealth_rings > 0 && g_config.perception == rules::RuleVariant::kFaithful &&
         g_config.hiders_need_search && g_config.vision_cone > 0 && g_config.vision_cone < 360;
}
// Their lengths cut at walls (#9 c).
bool CutsOn() { return ConesOn() && g_config.cone_walls && g_clear_line_of_sight && g_compute_height; }
// Light shortens them (#9, 2026-11-22): the 2024 light rule on, and the lights listed.
bool LightConesOn() {
  return CutsOn() && g_config.cone_light && g_config.stealth_light && g_config.perception == rules::RuleVariant::kFaithful;
}
// A searching creature keeps a cone (the rule and the drawing): off with search_cone 0 / 360+, or no calm cones (a
// calm one seeing all round, a searching one would see less).
bool SearchConeOn() {
  return g_config.perception == rules::RuleVariant::kFaithful && g_config.hiders_need_search &&
         g_config.vision_cone > 0 && g_config.vision_cone < 360 && g_config.search_cone > 0 &&
         g_config.search_cone < 360;
}
bool SearchingNow(const void* creature) {
  return Field<uint8_t>(creature, ee::kCreatureDetectMode) != 0 ||
         (g_config.alert_creatures_search && Field<int32_t>(creature, ee::kCreatureInCombat) != 0);
}

int Nearest(const float* values, int count, float value) {
  int best = 0;
  for (int i = 1; i < count; ++i) {
    if (fabsf(values[i] - value) < fabsf(values[best] - value)) best = i;
  }
  return best;
}

int RingRow(int first, float range) {
  if (!(range > 0.0f)) return 0;
  return first + Nearest(kRingRadii, static_cast<int>(sizeof(kRingRadii) / sizeof(kRingRadii[0])), range);
}

// A calm creature's sight: its vision cone's row, 0 when it sees all round (no
// cones: the 2024 hiders_need_search off, NWN rules, or 360), -1 when it sees
// no hider (vision_cone 0). `colour`: rules::ConeColourOf's, 0 green .. 3 red.
int ConeRow(float range, int colour) {
  if (!(range > 0.0f) || g_config.perception != rules::RuleVariant::kFaithful || !g_config.hiders_need_search ||
      g_config.vision_cone >= 360) {
    return 0;
  }
  if (g_config.vision_cone <= 0) return -1;
  const int angle = Nearest(kConeAngles, static_cast<int>(sizeof(kConeAngles) / sizeof(kConeAngles[0])),
                            static_cast<float>(g_config.vision_cone));
  return kConeRow + 40 * colour + 10 * angle + RingRow(0, range);
}

void Run(const std::string& code, uint32_t pc, const char* what) {
  static bool told = false;
  const int result = RunScriptChunk(code.c_str(), pc);
  if (result != 0 && !told) {
    told = true;
    Log("stealth watch: the %s script failed (%d)", what, result);
  }
}

std::string Num(int value) { return std::to_string(value); }

// #9 c: how far one position's slice reaches, measured now from where the creature stands and faces (`facing` in
// radians): a length's index, -1 blocked at its feet. `tests` counts the sight lines.
// #166 (the research step): `cut_by` the object its first sight line was blocked by (kObjectInvalid: the tileset,
// or not blocked), `cut_at` where (zeroed by the engine when a placeable blocks), `walls` the length the walls left.
int MeasurePosition(void* creature, uint32_t id, void* area, int position, int top, int* tests, uint32_t* cut_by,
                    Vec3* cut_at, int* walls) {
  const float x = Field<float>(creature, ee::kObjectPositionX);
  const float y = Field<float>(creature, ee::kObjectPositionY);
  const float z = Field<float>(creature, ee::kObjectPositionZ);
  const float facing = atan2f(Field<float>(creature, ee::kObjectOrientationY),
                              Field<float>(creature, ee::kObjectOrientationX));
  // #166 (owner, 2026-11-23): its real eyes (rules::EyeHeight by its size) to a crouched hider's shoulders over the
  // ground there (rules::SliceTargetHeight) - the cover rule's own lines, so a slice cut is the cover that hides you.
  void* hider = g_hider ? CreatureById(g_hider) : nullptr;
  const float target_height = rules::SliceTargetHeight(hider ? Field<int32_t>(hider, ee::kCreatureSize) : 3);
  const Vec3 eye{x, y, z + rules::EyeHeight(Field<int32_t>(creature, ee::kCreatureSize))};
  const float a = facing + rules::ConeSliceMiddle(position) * 3.14159265f / 180.0f;
  const float cx = cosf(a), cy = sinf(a);
  Vec3 hit{0.0f, 0.0f, 0.0f};
  const auto clear = [&](int i, Vec3* blocked_at) {
    ++*tests;
    const float metres = rules::kConeSliceLengths[i];
    Vec3 to{x + cx * metres, y + cy * metres, z + target_height};
    // Off the area's tile grid: blocked, without asking (perception never looks there).
    const float ground = g_compute_height(area, to);
    if (ground <= ee::kAreaOffGridHeight + 0.01f) {
      if (blocked_at) *blocked_at = to;
      return false;
    }
    to.z = ground + target_height;
    Vec3 at = to;
    uint32_t object = ee::kObjectInvalid;
    bool open = g_clear_line_of_sight(area, eye, to, &at, &object, id, ee::kObjectInvalid, 1) == 1;
    // #166: a placeable's box in the way cuts it too (the engine's line passes through placeables).
    if (open) {
      const float a3[3] = {eye.x, eye.y, eye.z}, b3[3] = {to.x, to.y, to.z};
      uint32_t box = ee::kObjectInvalid;
      float t = 0.0f;
      if (ObjectsBlockLine(area, id, a3, b3, &box, &t)) {
        open = false;
        object = box;
        at = Vec3{eye.x + (to.x - eye.x) * t, eye.y + (to.y - eye.y) * t, eye.z + (to.z - eye.z) * t};
      }
    }
    if (blocked_at) {
      *blocked_at = at;
      *cut_by = open ? ee::kObjectInvalid : object;
    }
    return open;
  };
  int cut = top;
  *cut_by = ee::kObjectInvalid;
  const bool whole = clear(top, &hit);
  *cut_at = hit;
  if (!whole) {
    // Where the engine found it blocked, if that is on the line short of its end: the length just short of it.
    const float along = (hit.x - x) * cx + (hit.y - y) * cy;
    const float across = fabsf((hit.y - y) * cx - (hit.x - x) * cy);
    const int hint = along >= 0.0f && along < rules::kConeSliceLengths[top] - 0.05f && across < 1.0f
                         ? rules::ConeSliceLengthAtMost(along)
                         : -1;
    cut = rules::ConeSliceReach(top - 1, hint, [&](int i) { return clear(i, nullptr); });
  }
  *walls = cut;
  if (cut < 0 || !LightConesOn() || !g_lights.known || g_lights.area_lit || g_lights.hider_lit) return cut;
  // #9: how far along it this creature could spot a hider - lit (dim or brighter) or within its darkvision.
  const auto lit = [&](float d) {
    ++g_cost.samples;
    Vec3 at{x + cx * d, y + cy * d, z};
    const float ground = g_compute_height(area, at);
    if (ground > ee::kAreaOffGridHeight + 0.01f) at.z = ground;
    const Vec3 chest{at.x, at.y, at.z + 1.0f};
    for (const LightSource& light : g_lights.sources) {
      const float lx = at.x - light.x, ly = at.y - light.y, lz = at.z - light.z;
      if (lx * lx + ly * ly + lz * lz > light.dim * light.dim) continue;
      // A clear line from the light to the spot's chest height (half a metre out of the light, as the estimate).
      const float mx = chest.x - light.x, my = chest.y - light.y, mz = chest.z - light.z;
      const float m = sqrtf(mx * mx + my * my + mz * mz);
      const Vec3 from = m > 0.6f ? Vec3{light.x + mx / m * 0.5f, light.y + my / m * 0.5f, light.z + mz / m * 0.5f}
                                 : Vec3{light.x, light.y, light.z};
      ++*tests;
      Vec3 blocked = chest;
      uint32_t object = ee::kObjectInvalid;
      if (m <= 0.6f || g_clear_line_of_sight(area, from, chest, &blocked, &object, ee::kObjectInvalid, ee::kObjectInvalid,
                                             1) == 1) {
        return true;
      }
    }
    return false;
  };
  const float reach = rules::SeeableReach(rules::kConeSliceLengths[cut], 1.0f, DarkvisionReach(creature), lit);
  return rules::ConeSliceLengthAtMost(reach);
}

// #166 (owner, 2026-11-23: "How do vision cones interact with objects? Placeables, meshes that are part of the
// tileset, half cover..."): what cut a slice - the object its sight line was blocked by (type, resref, tag; the tileset
// with none) and where - logged when it changes for that creature's position, 80 lines at most.
void LogCut(void* creature, uint32_t id, ConeState& s, int position, int walls, uint32_t cut_by, const Vec3& at) {
  static int logged = 0;
  if (logged >= 80 || s.cut_by[position] == cut_by) return;
  s.cut_by[position] = cut_by;
  ++logged;
  std::string what = "the tileset";
  if (cut_by != ee::kObjectInvalid) {
    char code[600];
    sprintf_s(code,
              "object b = StringToObject(\"%x\"); int t = GetObjectType(b);"
              "SetLocalString(OBJECT_SELF, \"nwn5e_cut_by\", !GetIsObjectValid(b) ? \"\" : (t == OBJECT_TYPE_PLACEABLE ?"
              " \"placeable\" : (t == OBJECT_TYPE_DOOR ? \"door\" : \"object \" + IntToString(t))) + \" \" + GetResRef(b)"
              " + \" '\" + GetTag(b) + \"'\");",
              cut_by);
    Run(code, id, "cut");
    what = engine::GetLocalString(creature, "nwn5e_cut_by");
    if (what.empty()) what = "an object gone";
    if (IsTileBox(cut_by)) what = TileFeatureWords(cut_by);  // #166 step 3: a tile's own obstacle
    if (!ObjectName(cut_by).empty()) what += " (its box: cover_objects)";
  }
  const float x = Field<float>(creature, ee::kObjectPositionX), y = Field<float>(creature, ee::kObjectPositionY);
  char where[96] = "no hit point (a placeable's block)";
  if (!(at.x == 0.0f && at.y == 0.0f && at.z == 0.0f)) {
    sprintf_s(where, "hit %.1f m out, %.2f m over its feet", sqrtf((at.x - x) * (at.x - x) + (at.y - y) * (at.y - y)),
              at.z - Field<float>(creature, ee::kObjectPositionZ));
  }
  Log("stealth watch: 0x%08X slice %d (%+.0f degrees) cut at %g m by %s - %s%s", id, position,
      rules::ConeSliceMiddle(position), walls >= 0 ? rules::kConeSliceLengths[walls] : 0.0f, what.c_str(), where,
      logged == 80 ? " (further cuts not logged)" : "");
}

// #9 c: measure the stalest of `range`'s positions - those shown first - up to kPositionsPerUpdate, inside the second's
// budget. A move of 0.5 m or a turn of 7.5 degrees makes every length stale (a new anchor); a still creature's are
// measured again after kRemeasureMs. The cost logged once, for the first second anything was measured.
void Measure(void* creature, uint32_t id, ConeState& s, const rules::SliceSpan& range, const rules::SliceSpan& shown,
             int top, uint64_t now) {
  void* area = engine::AreaOf(creature);
  if (!area) return;
  const float x = Field<float>(creature, ee::kObjectPositionX), y = Field<float>(creature, ee::kObjectPositionY);
  const float f = atan2f(Field<float>(creature, ee::kObjectOrientationY),
                         Field<float>(creature, ee::kObjectOrientationX)) * 180.0f / 3.14159265f;
  float turn = fabsf(f - s.af);
  if (turn > 180.0f) turn = 360.0f - turn;
  if (!s.anchored || (x - s.ax) * (x - s.ax) + (y - s.ay) * (y - s.ay) > 0.25f || turn > 7.5f) {
    s.anchored = true;
    s.ax = x;
    s.ay = y;
    s.af = f;
    ++s.epoch;
  }
  if (now - g_cost.start >= 1000) {
    static bool costed = false;
    if (!costed && g_cost.positions > 0) {
      costed = true;
      Log("stealth watch: cone slices - in a second, %d positions measured for %d hostiles: %d line-of-sight tests "
          "(walls and lights), %d light samples, %.2f ms in all, spread over their updates (at most %d positions an "
          "update and %d tests a second; logged once)",
          g_cost.positions, static_cast<int>(g_cost.creatures.size()), g_cost.tests, g_cost.samples, g_cost.ms,
          kPositionsPerUpdate, kTestsPerSecond);
    }
    g_cost.start = now;
    g_cost.tests = 0;
    g_cost.positions = 0;
    g_cost.samples = 0;
    g_cost.ms = 0.0;
    g_cost.creatures.clear();
  }
  for (int done = 0; done < kPositionsPerUpdate && g_cost.tests < kTestsPerSecond; ++done) {
    int pick = -1;
    uint64_t best = UINT64_MAX;
    for (int k = 0; k < rules::kConeSlicePositions; ++k) {
      if (!rules::InSliceSpan(range, k)) continue;
      const bool other_anchor = s.epoch_of[k] != s.epoch || s.light_of[k] != g_lights.epoch;
      if (!other_anchor && now - s.at[k] < kRemeasureMs) continue;
      // Shown before not, another anchor's before an old one's, then the oldest.
      const uint64_t key = (rules::InSliceSpan(shown, k) ? 0ull : 2ull << 60) + (other_anchor ? 0ull : 1ull << 60) +
                           s.at[k];
      if (key < best) {
        best = key;
        pick = k;
      }
    }
    if (pick < 0) break;
    LARGE_INTEGER start, stop, frequency;
    QueryPerformanceCounter(&start);
    uint32_t cut_by = ee::kObjectInvalid;
    Vec3 cut_at{0.0f, 0.0f, 0.0f};
    int walls = top;
    s.length[pick] = MeasurePosition(creature, id, area, pick, top, &g_cost.tests, &cut_by, &cut_at, &walls);
    if (walls < top) LogCut(creature, id, s, pick, walls, cut_by, cut_at);
    QueryPerformanceCounter(&stop);
    QueryPerformanceFrequency(&frequency);
    g_cost.ms += 1000.0 * (stop.QuadPart - start.QuadPart) / frequency.QuadPart;
    ++g_cost.positions;
    g_cost.creatures.insert(id);
    s.epoch_of[pick] = s.epoch;
    s.light_of[pick] = g_lights.epoch;
    s.at[pick] = now;
  }
}

// #9 c: put `want` on the creature - only the positions whose rows change (their effects tagged nwn5e_cs<position>).
void DrawCone(uint32_t id, ConeState& s, const int want[rules::kConeSlicePositions], int sig) {
  std::string removes, applies;
  char lift[32];
  sprintf_s(lift, "%.2f", static_cast<float>(id % 11) * 0.02f);  // its rings' lift (WriteRanges)
  for (int k = 0; k < rules::kConeSlicePositions; ++k) {
    if (want[k] == s.drawn[k]) continue;
    const std::string tag = "\"nwn5e_cs" + std::to_string(k) + "\"";
    if (s.drawn[k]) removes += std::string(removes.empty() ? "" : " || ") + "t == " + tag;
    if (want[k]) {
      applies += "ApplyEffectToObject(DURATION_TYPE_PERMANENT, TagEffect(SupernaturalEffect(EffectVisualEffect(" +
                 std::to_string(want[k]) + ", FALSE, 1.0, Vector(0.0, 0.0, " + lift + "))), " + tag + "), o);";
    }
    s.drawn[k] = want[k];
  }
  std::string code = "object o = OBJECT_SELF;";
  if (!removes.empty()) {
    code += "effect e = GetFirstEffect(o);"
            "while (GetIsEffectValid(e)) { string t = GetEffectTag(e); if (" + removes + ") RemoveEffect(o, e);"
            " e = GetNextEffect(o); }";
  }
  code += applies + "SetLocalInt(o, \"nwn5e_csigh\", " + std::to_string(sig) + ");";
  Run(code, id, "cone");
  s.drawn_sig = sig;
}

// #9 c, each creature update: the cone of a creature near the hiding player character - when the last pass drew its
// rings, its slices measured and drawn as it is now (calm: vision_cone, searching: search_cone, on its facing).
// `drawn`: its rings drawn.
void UpdateCone(void* creature, uint32_t id, float sight, int colour, int cone_row, bool drawn) {
  auto found = g_cones.find(id);
  if (!ConesOn() || !g_hider || id == g_hider || engine::AreaOf(creature) != g_hider_area) {
    if (found != g_cones.end()) {
      const int none[rules::kConeSlicePositions] = {};
      if (found->second.drawn_sig) DrawCone(id, found->second, none, 0);
      g_cones.erase(found);
    }
    return;
  }
  ConeState& s = found != g_cones.end() ? found->second : g_cones[id];
  const uint64_t now = GetTickCount64();
  const bool searching = SearchingNow(creature);
  static int told = 0;
  if (searching != s.searching) {
    if (drawn && told < 60) {
      ++told;
      if (searching && SearchConeOn()) {
        Log("stealth watch: 0x%08X searches - its %d-degree cone on its facing, glancing about when it stands", id,
            rules::DrawnConeDegrees(g_config.search_cone));
      } else {
        Log("stealth watch: 0x%08X %s", id, searching ? "searches - all round (search_cone off)" : "calm again");
      }
    }
    s.searching = searching;
  }
  int want[rules::kConeSlicePositions] = {};
  if (drawn) {
    static int dark_logged = 0;
    if (!s.told_dark && LightConesOn() && dark_logged < 40) {
      s.told_dark = true;
      ++dark_logged;
      const float dark = DarkvisionReach(creature);
      Log("stealth watch: 0x%08X cone drawn - %s", id,
          dark > 0.0f ? "darkvision, 18 m: it sees darkness that far" : "no darkvision: only lit ground counts");
    }
    rules::SliceSpan shown, range;
    if (searching) {
      if (SearchConeOn()) shown = range = rules::ConeSliceSpan(rules::DrawnConeDegrees(g_config.search_cone));
    } else if (cone_row > 0) {
      shown = range = rules::ConeSliceSpan(rules::DrawnConeDegrees(g_config.vision_cone));
    }
    const int top = rules::ConeSliceLengthAtMost(sight);
    if (shown.count > 0 && top >= 0) {
      if (CutsOn()) Measure(creature, id, s, range, shown, top, now);
      for (int k = 0; k < rules::kConeSlicePositions; ++k) {
        if (!rules::InSliceSpan(shown, k)) continue;
        // Unmeasured (or uncut): to its sight.
        const int length = CutsOn() && s.epoch_of[k] >= 0 ? (s.length[k] < top ? s.length[k] : top) : top;
        want[k] = length >= 0 ? rules::ConeSliceRow(colour, k, length) : 0;
      }
    }
  }
  const int sig = rules::ConeSliceSignature(want);
  if (sig == s.drawn_sig || now < s.next_draw) return;
  s.next_draw = now + kDrawEveryMs;
  DrawCone(id, s, want, sig);
  static int logged = 0;
  if (sig && logged < 40) {
    ++logged;
    std::string lengths;
    int first = -1;
    for (int n = 0; n < rules::kConeSlicePositions; ++n) {
      const int k = (n + 12) % rules::kConeSlicePositions;  // from behind it, right to left
      int c = 0, position = 0, i = 0;
      if (!rules::ConeSliceRowParts(want[k], &c, &position, &i)) continue;
      if (first < 0) first = k;
      char part[16];
      sprintf_s(part, "%s%g", lengths.empty() ? "" : " / ", rules::kConeSliceLengths[i]);
      lengths += part;
    }
    Log("stealth watch: 0x%08X cone drawn, right to left from %+.0f degrees: %s m (colour %d, %s)%s", id,
        rules::ConeSliceMiddle(first) - 7.5f, lengths.c_str(), colour, searching ? "searching" : "calm",
        logged == 40 ? " - further draws not logged" : "");
  }
}

// The light where `pc` stands (G), into the script's `light`: 0 dark, 1 dim, 2 bright (`at` its location).
std::string LightReading(int carried) {
  const auto lum = [](const char* v) {
    const std::string s(v);
    return "(((" + s + " >> 16) & 255) * 299 + ((" + s + " >> 8) & 255) * 587 + (" + s + " & 255) * 114) / 1000";
  };
  std::string code = "int light = 0; object area = GetArea(pc); int night = GetIsNight();"
         // A light counts only with a clear line from it to the hider's chest (not through a wall).
         "vector me = GetPosition(pc) + Vector(0.0, 0.0, 1.0); vector lp;"
         "int amb = GetAreaLightColor(night ? AREA_LIGHT_COLOR_MOON_AMBIENT : AREA_LIGHT_COLOR_SUN_AMBIENT, area);"
         "int dif = GetAreaLightColor(night ? AREA_LIGHT_COLOR_MOON_DIFFUSE : AREA_LIGHT_COLOR_SUN_DIFFUSE, area);"
         "int lum = " + lum("amb") + " + (" + lum("dif") + ") / 2;"
         // Indoors or underground the area's own light is a tint, not light in every room (owner: a small
         // empty room with no light sources showed dim): dark unless a source is near.
         "if (GetIsAreaInterior(area) || !GetIsAreaAboveGround(area)) lum = 0;"
         "if (lum >= 110) light = 2; else if (lum >= 30) light = 1;"
         // A light it carries: 5 m at least dim, 10 m+ bright (rules::CarriedLightLevel).
         "if (" + std::to_string(rules::CarriedLightLevel(carried)) + " > light) light = " +
         std::to_string(rules::CarriedLightLevel(carried)) + ";"
         "object q = GetFirstObjectInShape(SHAPE_SPHERE, 10.0, at, FALSE, OBJECT_TYPE_PLACEABLE);"
         "while (light < 2 && GetIsObjectValid(q)) {"
         " lp = GetPosition(q) + Vector(0.0, 0.0, 1.0);"
         // Its own reach by its light's brightness (light_sources.cpp; -1: it gives none), else 4 / 9 m.
         " int rb = GetLocalInt(q, \"nwn5e_light_bright\"); int rd = GetLocalInt(q, \"nwn5e_light_dim\");"
         " float qb = rb > 0 ? IntToFloat(rb) / 100.0 : 4.0; float qd = rd > 0 ? IntToFloat(rd) / 100.0 : 9.0;"
         " if (rb >= 0 && GetPlaceableIllumination(q) && LineOfSightVector(lp + VectorNormalize(me - lp) * 0.5, me)) {"
         "  float qq = GetDistanceBetween(pc, q);"
         "  if (qq <= qb) light = 2; else if (qq <= qd && light < 1) light = 1;"
         " }"
         " q = GetNextObjectInShape(SHAPE_SPHERE, 10.0, at, FALSE, OBJECT_TYPE_PLACEABLE);"
         "}"
         // Tile flames (their stand-ins): a bright colour bright within 4 m, dim within 7.5 m; a pale dark one dim within 4 m.
         "object tf = GetFirstObjectInShape(SHAPE_SPHERE, 8.0, at, FALSE, OBJECT_TYPE_PLACEABLE);"
         "while (light < 2 && GetIsObjectValid(tf)) {"
         " lp = GetPosition(tf);"
         " if (GetStringLeft(GetTag(tf), 11) == \"nwn5e_flame\" && !GetLocalInt(tf, \"nwn5e_torch_out\")"
         "     && LineOfSightVector(lp + VectorNormalize(me - lp) * 0.5, me)) {"
         "  float fd = GetDistanceBetween(pc, tf);"
         "  if (GetLocalInt(tf, \"nwn5e_torch_colour\") % 2 == 1) { if (fd <= 4.0) light = 2; else if (fd <= 7.5 && light < 1) light = 1; }"
         "  else if (fd <= 4.0 && light < 1) light = 1;"
         " }"
         " tf = GetNextObjectInShape(SHAPE_SPHERE, 8.0, at, FALSE, OBJECT_TYPE_PLACEABLE);"
         "}"
         "q = GetFirstObjectInShape(SHAPE_SPHERE, 20.0, at, FALSE, OBJECT_TYPE_CREATURE | OBJECT_TYPE_PLACEABLE);"
         "while (light < 2 && GetIsObjectValid(q)) {"
         " effect e = GetFirstEffect(q);"
         " while (GetIsEffectValid(e)) {"
         "  if (GetEffectType(e, TRUE) == EFFECT_TYPE_VISUALEFFECT) {"
         "   int v = GetEffectInteger(e, 0);"
         "   if (v >= 153 && v <= 180) {"
         "    float r = 5.0 * IntToFloat(1 + (v - 153) % 4); float d = GetDistanceBetween(pc, q);"
         "    lp = GetPosition(q) + Vector(0.0, 0.0, 1.0);"
         "    if (q != pc && !LineOfSightVector(lp + VectorNormalize(me - lp) * 0.5, me)) d = 999.0;"
         "    if (d <= r / 2.0) light = 2; else if (d <= r && light < 1) light = 1;"
         "   }"
         "  }"
         "  e = GetNextEffect(q);"
         " }"
         " q = GetNextObjectInShape(SHAPE_SPHERE, 20.0, at, FALSE, OBJECT_TYPE_CREATURE | OBJECT_TYPE_PLACEABLE);"
         "}";
  return code;
}

// The light where the hider stands (G): 0 dark, 1 dim, 2 bright, stored + 1;
// with `zones`, the light zones round the sources near it too (the player's).
std::string LightPart(int carried, bool zones) {
  std::string code = LightReading(carried);
  // Light zones: rings round lit sources within 30 m (none in an area bright everywhere).
  if (zones) {
    code +=
         "object s = GetFirstObjectInShape(SHAPE_SPHERE, 40.0, at, FALSE, OBJECT_TYPE_CREATURE | OBJECT_TYPE_PLACEABLE);"
         "while (GetIsObjectValid(s)) {"
         " int zone = 0;"
         " if (lum < 110 && s != pc && GetDistanceBetween(pc, s) <= 30.0) {"
         "  if (GetStringLeft(GetTag(s), 11) == \"nwn5e_flame\") {"
         "   if (!GetLocalInt(s, \"nwn5e_torch_out\")) zone = GetLocalInt(s, \"nwn5e_torch_colour\") % 2 == 1 ? 1821 * 10000 + 1831 : 1829;"
         "  }"
         "  else if (GetObjectType(s) == OBJECT_TYPE_PLACEABLE && GetPlaceableIllumination(s) && GetLocalInt(s, \"nwn5e_light_bright\") >= 0) {"
         "   zone = GetLocalInt(s, \"nwn5e_light_rings\"); if (!zone) zone = 1821 * 10000 + 1832;"
         "  }"
         "  else {"
         "   effect le = GetFirstEffect(s);"
         "   while (GetIsEffectValid(le) && !zone) {"
         "    if (GetEffectType(le, TRUE) == EFFECT_TYPE_VISUALEFFECT) {"
         "     int lv = GetEffectInteger(le, 0);"
         "     if (lv >= 153 && lv <= 180) {"
         "      int k = (lv - 153) % 4;"
         "      int b = k == 0 ? 1820 : (k == 1 ? 1822 : (k == 2 ? 1823 : 1825));"
         "      int dm = k == 0 ? 1830 : (k == 1 ? 1833 : (k == 2 ? 1834 : 1835));"
         "      zone = b * 10000 + dm;"
         "     }"
         "    }"
         "    le = GetNextEffect(s);"
         "   }"
         "  }"
         " }"
         // Only a light with a clear line to the hider shows its zone (not one in the next room).
         " if (zone) {"
         "  lp = GetPosition(s); if (GetStringLeft(GetTag(s), 11) != \"nwn5e_flame\") lp.z = lp.z + 1.0;"
         "  if (!LineOfSightVector(lp + VectorNormalize(me - lp) * 0.5, me)) zone = 0;"
         " }"
         " if (zone != GetLocalInt(s, \"nwn5e_lring\")) {"
         "  effect le = GetFirstEffect(s);"
         "  while (GetIsEffectValid(le)) { if (GetEffectTag(le) == \"nwn5e_lring\") RemoveEffect(s, le); le = GetNextEffect(s); }"
         "  if (zone) {"
         // A tile flame's rings on the floor below it.
         "   vector down = Vector(0.0, 0.0, -GetLocalFloat(s, \"nwn5e_torch_h\"));"
         "   if (zone / 10000) ApplyEffectToObject(DURATION_TYPE_PERMANENT, TagEffect(SupernaturalEffect(EffectVisualEffect(zone / 10000, FALSE, 1.0, down)), \"nwn5e_lring\"), s);"
         "   if (zone % 10000) ApplyEffectToObject(DURATION_TYPE_PERMANENT, TagEffect(SupernaturalEffect(EffectVisualEffect(zone % 10000, FALSE, 1.0, down)), \"nwn5e_lring\"), s);"
         "  }"
         "  SetLocalInt(s, \"nwn5e_lring\", zone);"
         " }"
         " s = GetNextObjectInShape(SHAPE_SPHERE, 40.0, at, FALSE, OBJECT_TYPE_CREATURE | OBJECT_TYPE_PLACEABLE);"
         "}";
  }
  code +=
         "if (light + 1 != GetLocalInt(pc, \"nwn5e_light_level\")) {"
         " SetLocalInt(pc, \"nwn5e_light_level\", light + 1);"
         // The steady ghost look, put on again so the new light's opacity is set (stealth_ghost.cpp).
         " if (" + std::string(StealthGhostOn() ? "TRUE" : "FALSE") + ") {"
         "  effect g = GetFirstEffect(pc);"
         "  while (GetIsEffectValid(g)) { if (GetEffectTag(g) == \"nwn5e_ghost\") RemoveEffect(pc, g); g = GetNextEffect(pc); }"
         "  ApplyEffectToObject(DURATION_TYPE_PERMANENT, TagEffect(SupernaturalEffect(EffectVisualEffect(VFX_DUR_GHOST_TRANSPARENT)),"
         "   \"nwn5e_ghost\"), pc);"
         " }"
         " if (GetIsPC(pc)) SendMessageToPC(pc, light == 2 ? \"nwn5e: you are in light - enemies see you normally\""
         "  : (light == 1 ? \"nwn5e: you are in dim light - enemies spot you at -5\""
         "  : \"nwn5e: you are in darkness - only darkvision can see you\"));"
         "}"
         "if (" + std::to_string(carried) + " != GetLocalInt(pc, \"nwn5e_light_carried\")) {"
         " SetLocalInt(pc, \"nwn5e_light_carried\", " + std::to_string(carried) + ");"
         " if (GetIsPC(pc) && " + std::to_string(carried) + " > 0)"
         "  SendMessageToPC(pc, \"nwn5e: you carry a light (" + std::to_string(carried) + " m) - enemies spot you at +" +
         std::to_string(rules::CarriedLightSpotBonus(carried)) + "\");"
         "}";
  return code;
}

// #9: the pass's light map, read: a change (a light put out, lit, broken; the hider's own light) makes every slice
// stale. Logged when it changes (20 lines at most).
void ReadLights(void* hider, int carried) {
  std::string text = engine::GetLocalString(hider, "nwn5e_light_map");
  const bool hider_lit = rules::CarriedLightLevel(carried) >= 1;
  text += hider_lit ? "|carried" : "";
  if (g_lights.known && text == g_lights.text) return;
  g_lights.known = true;
  g_lights.text = text;
  g_lights.hider_lit = hider_lit;
  g_lights.sources.clear();
  ++g_lights.epoch;
  const int lum = atoi(text.c_str());
  g_lights.area_lit = lum >= 30;
  size_t at = text.find(';');
  while (at != std::string::npos && at + 1 < text.size()) {
    const size_t end = text.find(';', at + 1);
    const std::string part = text.substr(at + 1, end == std::string::npos ? std::string::npos : end - at - 1);
    LightSource light{};
    if (sscanf_s(part.c_str(), "%f,%f,%f,%f", &light.x, &light.y, &light.z, &light.dim) == 4 && light.dim > 0.0f) {
      g_lights.sources.push_back(light);
    }
    at = end;
  }
  static int logged = 0;
  if (logged < 20) {
    ++logged;
    Log("stealth watch: lights for the cones - %d within 60 m, the area's own light %d%s%s", static_cast<int>(
        g_lights.sources.size()), lum, g_lights.area_lit ? " (lit: full reach)" : "",
        hider_lit ? "; the hider carries a light (full reach)" : "");
  }
}

// The pass, on the hiding character.
void Pass(uint32_t pc, int carried) {
  const int rings = g_config.stealth_rings;
  void* hider = CreatureById(pc);
  std::string code =
      "object pc = OBJECT_SELF; location at = GetLocation(pc);"
      "int pass = GetLocalInt(pc, \"nwn5e_watch_pass\") + 1; SetLocalInt(pc, \"nwn5e_watch_pass\", pass);"
      // A ranged Snuff's mark (light_sources.cpp) goes when it stops attacking.
      "if (GetLocalInt(pc, \"nwn5e_snuffing\") && GetCurrentAction(pc) != ACTION_ATTACKOBJECT) DeleteLocalInt(pc, \"nwn5e_snuffing\");";
  if (g_config.stealth_light && g_config.perception == rules::RuleVariant::kFaithful) {
    code += LightPart(carried, true);
    if (LightConesOn()) {
      // #9: the lights for the light-shortened slices - "lum;x,y,z,dim;..." (lum: the area's own light, 0 indoors).
      code +=
          "string lmap = IntToString(lum) + \";\";"
          "object lmo = GetFirstObjectInShape(SHAPE_SPHERE, 60.0, at, FALSE, OBJECT_TYPE_CREATURE | OBJECT_TYPE_PLACEABLE);"
          "while (GetIsObjectValid(lmo)) {"
          " float lmd = 0.0; vector lmp = GetPosition(lmo);"
          " if (GetStringLeft(GetTag(lmo), 11) == \"nwn5e_flame\") {"
          "  if (!GetLocalInt(lmo, \"nwn5e_torch_out\")) lmd = GetLocalInt(lmo, \"nwn5e_torch_colour\") % 2 == 1 ? 7.5 : 4.0;"
          " } else {"
          "  if (GetObjectType(lmo) == OBJECT_TYPE_PLACEABLE && GetPlaceableIllumination(lmo)"
          "      && GetLocalInt(lmo, \"nwn5e_light_bright\") >= 0) {"
          "   int lmr = GetLocalInt(lmo, \"nwn5e_light_dim\"); lmd = lmr > 0 ? IntToFloat(lmr) / 100.0 : 9.0;"
          "  }"
          "  if (lmo != pc) {"
          "   effect lme = GetFirstEffect(lmo);"
          "   while (GetIsEffectValid(lme)) {"
          "    if (GetEffectType(lme, TRUE) == EFFECT_TYPE_VISUALEFFECT) {"
          "     int lmv = GetEffectInteger(lme, 0);"
          "     if (lmv >= 153 && lmv <= 180 && 5.0 * IntToFloat(1 + (lmv - 153) % 4) > lmd) lmd = 5.0 * IntToFloat(1 + (lmv - 153) % 4);"
          "    }"
          "    lme = GetNextEffect(lmo);"
          "   }"
          "  }"
          "  lmp.z = lmp.z + 1.0;"
          " }"
          " if (lmd > 0.0) lmap += FloatToString(lmp.x, 0, 1) + \",\" + FloatToString(lmp.y, 0, 1) + \",\""
          "  + FloatToString(lmp.z, 0, 1) + \",\" + FloatToString(lmd, 0, 1) + \";\";"
          " lmo = GetNextObjectInShape(SHAPE_SPHERE, 60.0, at, FALSE, OBJECT_TYPE_CREATURE | OBJECT_TYPE_PLACEABLE);"
          "}"
          "SetLocalString(pc, \"nwn5e_light_map\", lmap);";
    }
  }
  code +=
      // The nearest hostiles get rings.
      "int n = 1; object o = GetNearestCreature(CREATURE_TYPE_REPUTATION, REPUTATION_TYPE_ENEMY, pc, n);"
      "while (n <= " + Num(rings) + " && GetIsObjectValid(o) && GetDistanceBetween(pc, o) <= 45.0) {"
      " if (!GetIsDead(o)) SetLocalInt(o, \"nwn5e_ring_pass\", pass);"
      " n++; o = GetNearestCreature(CREATURE_TYPE_REPUTATION, REPUTATION_TYPE_ENEMY, pc, n);"
      "}"
      "o = GetFirstObjectInShape(SHAPE_SPHERE, 50.0, at, FALSE, OBJECT_TYPE_CREATURE);"
      "while (GetIsObjectValid(o)) {"
      " if (o != pc) {"
      "  int want = 0;"
      "  if (!GetIsDead(o) && GetIsEnemy(pc, o) && GetDistanceBetween(pc, o) <= 40.0)"
      "   want = GetObjectSeen(pc, o) ? 2 : (GetObjectHeard(pc, o) ? 1 : 0);";
  if (g_config.stealth_marker) {
    code +=
        "  if (want != GetLocalInt(o, \"nwn5e_noticed\")) {"
        "   effect e = GetFirstEffect(o);"
        "   while (GetIsEffectValid(e)) { if (GetEffectTag(e) == \"nwn5e_noticed\") RemoveEffect(o, e); e = GetNextEffect(o); }"
        "   if (want) ApplyEffectToObject(DURATION_TYPE_PERMANENT, TagEffect(SupernaturalEffect(EffectVisualEffect("
        "    want == 2 ? " + Num(kSeenRow) + " : " + Num(kHeardRow) + ")), \"nwn5e_noticed\"), o);"
        "   SetLocalInt(o, \"nwn5e_noticed\", want);"
        "  }";
  }
  if (rings > 0) {
    code +=
        "  int sight = GetLocalInt(o, \"" + std::string(kVarSightRing) + "\");"
        "  int hear = GetLocalInt(o, \"" + std::string(kVarHearRing) + "\");"
        "  int cone = GetLocalInt(o, \"" + std::string(kVarConeRing) + "\");"
        // Its cone is drawn in slices from its own update (calm, and searching: UpdateCone); the full ring - it sees
        // all round - only without cones (cone 0) or a searching one without its cone (search_cone 0 / 360).
        "  int searching = GetActionMode(o, ACTION_MODE_DETECT) || (" + Num(g_config.alert_creatures_search ? 1 : 0) +
        " && GetIsInCombat(o));"
        "  int look = (searching && " + Num(SearchConeOn() && ConesOn() ? 0 : 1) + ") || cone == 0 ? sight : 0;";
    code +=
        "  int ring = 0;"
        "  if (GetLocalInt(o, \"nwn5e_ring_pass\") == pass && hear > 0) ring = look * 10000 + hear;"
        "  if (ring != GetLocalInt(o, \"nwn5e_ring\")) {"
        "   effect e = GetFirstEffect(o);"
        "   while (GetIsEffectValid(e)) { if (GetEffectTag(e) == \"nwn5e_ring\") RemoveEffect(o, e); e = GetNextEffect(o); }"
        "   if (ring) {"
        "    float lift = IntToFloat(GetLocalInt(o, \"" + std::string(kVarRingLift) + "\")) / 100.0;"
        "    if (look) ApplyEffectToObject(DURATION_TYPE_PERMANENT, TagEffect(SupernaturalEffect("
        "     EffectVisualEffect(look, FALSE, 1.0, Vector(0.0, 0.0, lift))), \"nwn5e_ring\"), o);"
        "    ApplyEffectToObject(DURATION_TYPE_PERMANENT, TagEffect(SupernaturalEffect("
        "     EffectVisualEffect(hear, FALSE, 1.0, Vector(0.0, 0.0, lift + 0.01))), \"nwn5e_ring\"), o);"
        "   }"
        "   SetLocalInt(o, \"nwn5e_ring\", ring);"
        "  }";
  }
  if (g_investigate) {
    code +=
        "  int left = GetLocalInt(o, \"nwn5e_seek\");"
        "  if (left > 0) {"
        "   if (GetIsInCombat(o) || want == 2) DeleteLocalInt(o, \"nwn5e_seek\"); else SetLocalInt(o, \"nwn5e_seek\", left - 1);"
        "  } else if (want == 1 && !GetIsInCombat(o) && GetCommandable(o) && !IsInConversation(o) && !GetPlotFlag(o)"
        "             && !GetIsObjectValid(GetMaster(o))) {"
        "   SetLocalInt(o, \"nwn5e_seek\", 25);"
        // #152's ordering (0.99.74): marked as an investigation - an illusion it sees or hears takes it over.
        "   SetLocalInt(o, \"nwn5e_seek_why\", 1);"
        "   location home = GetLocation(o);"
        "   AssignCommand(o, ClearAllActions());"
        "   SetActionMode(o, ACTION_MODE_DETECT, TRUE);"
        "   AssignCommand(o, ActionMoveToLocation(at));"
        "   AssignCommand(o, ActionPlayAnimation(ANIMATION_FIREFORGET_HEAD_TURN_LEFT));"
        "   AssignCommand(o, ActionPlayAnimation(ANIMATION_FIREFORGET_HEAD_TURN_RIGHT));"
        "   AssignCommand(o, ActionWait(6.0));"
        "   AssignCommand(o, ActionMoveToLocation(home));"
        "   AssignCommand(o, ActionDoCommand(SetActionMode(OBJECT_SELF, ACTION_MODE_DETECT, FALSE)));"
        "   AssignCommand(o, ActionDoCommand(DeleteLocalInt(OBJECT_SELF, \"nwn5e_seek\")));"
        "   AssignCommand(o, ActionDoCommand(DeleteLocalInt(OBJECT_SELF, \"nwn5e_seek_why\")));"
        "   SetLocalInt(pc, \"nwn5e_seek_started\", GetLocalInt(pc, \"nwn5e_seek_started\") + 1);"
        "  }";
  }
  code +=
      " }"
      " o = GetNextObjectInShape(SHAPE_SPHERE, 50.0, at, FALSE, OBJECT_TYPE_CREATURE);"
      "}";
  Run(code, pc, "watch");
  if (hider) g_pass = engine::GetLocalInt(hider, "nwn5e_watch_pass");
  if (hider && LightConesOn()) ReadLights(hider, carried);
}

// Every marker and ring in the character's area off.
void Clear(uint32_t pc) {
  Run("object area = GetArea(OBJECT_SELF);"
      "object o = GetFirstObjectInArea(area, OBJECT_TYPE_CREATURE | OBJECT_TYPE_PLACEABLE);"
      "while (GetIsObjectValid(o)) {"
      " if (GetLocalInt(o, \"nwn5e_noticed\") || GetLocalInt(o, \"nwn5e_ring\") || GetLocalInt(o, \"nwn5e_lring\")"
      "     || GetLocalInt(o, \"nwn5e_csigh\")) {"
      "  effect e = GetFirstEffect(o);"
      "  while (GetIsEffectValid(e)) {"
      "   string t = GetEffectTag(e);"
      "   if (t == \"nwn5e_noticed\" || t == \"nwn5e_ring\" || t == \"nwn5e_lring\" || GetStringLeft(t, 8) == \"nwn5e_cs\")"
      "    RemoveEffect(o, e);"
      "   e = GetNextEffect(o);"
      "  }"
      "  DeleteLocalInt(o, \"nwn5e_noticed\"); DeleteLocalInt(o, \"nwn5e_ring\"); DeleteLocalInt(o, \"nwn5e_lring\");"
      "  DeleteLocalInt(o, \"nwn5e_csigh\");"
      " }"
      " o = GetNextObjectInArea(area, OBJECT_TYPE_CREATURE | OBJECT_TYPE_PLACEABLE);"
      "}"
      "DeleteLocalInt(OBJECT_SELF, \"nwn5e_light_level\"); DeleteLocalInt(OBJECT_SELF, \"nwn5e_light_carried\");"
      "effect g = GetFirstEffect(OBJECT_SELF);"
      "while (GetIsEffectValid(g)) { if (GetEffectTag(g) == \"nwn5e_ghost\") RemoveEffect(OBJECT_SELF, g); g = GetNextEffect(OBJECT_SELF); }",
      pc, "clearing");
  SetStealthOpacity(pc, 0.0f);
  // #9 c: nothing drawn now - the next hide measures afresh.
  g_cones.clear();
  g_lights.known = false;
  g_pass = 0;
}

// How visible a hider is drawn: its light, less its Stealth bonus (RB1).
float OpacityFor(void* creature) {
  const int level = engine::GetLocalInt(creature, "nwn5e_light_level") - 1;
  int extra = 0;
  bool proficient = false;
  if (!StealthParts(creature, &extra, &proficient)) extra = 0;
  return rules::StealthOpacity(level, extra);
}

// HS1: the player character's henchmen follow it into stealth mode and out
// (see the top); `first`: its first pass hiding, `early`: its first 2. Why each
// one did or didn't is logged when it changes (0.35.1: in play none followed,
// and nothing said why).
std::unordered_map<uint32_t, std::string> g_follow_why;  // by player character

void Follow(uint32_t pc, bool hiding, bool first, bool early) {
  std::string code =
      "int moved = 0; string why = \"\"; int n = 1; object h = GetHenchman(OBJECT_SELF, n);"
      "while (GetIsObjectValid(h)) {"
      " int stand = (GetLocalInt(h, \"NW_ASSOCIATE_MASTER\") & 134217728) != 0;"  // NW_ASC_MODE_STAND_GROUND
      " int hid = GetActionMode(h, ACTION_MODE_STEALTH);"
      " string r = \"\";";
  if (hiding) {
    if (first) code += " DeleteLocalInt(h, \"nwn5e_found_out\");";
    code +=
        " if (stand) {"
        "  r = \"stands its ground\";" +
        std::string(early ? "  if (hid) { SetActionMode(h, ACTION_MODE_STEALTH, FALSE); moved -= 1; r += \" - taken out\"; }"
                          : "") +
        " }"
        " else if (hid) r = \"hiding\";"
        " else if (GetLocalInt(h, \"nwn5e_found_out\")) r = \"found - out until you hide again\";"
        " else if (GetIsDead(h)) r = \"dead\";"
        " else if (GetLocalInt(h, \"nwn5e_down\")) r = \"down\";"
        " else if (GetIsInCombat(h)) r = \"fighting\";"
        " else if (GetArea(h) != GetArea(OBJECT_SELF)) r = \"elsewhere\";"
        " else {"
        "  SetActionMode(h, ACTION_MODE_STEALTH, TRUE); moved += 1;"
        "  r = GetActionMode(h, ACTION_MODE_STEALTH) ? \"follows into stealth mode\" : \"told to hide - the game refused\";"
        " }";
  } else {
    code +=
        " if (!stand && hid) { SetActionMode(h, ACTION_MODE_STEALTH, FALSE); moved -= 1; r = \"out with you\"; }"
        " else r = stand ? \"stands its ground\" : \"not hiding\";"
        " DeleteLocalInt(h, \"nwn5e_found_out\");";
  }
  code +=
      " why += (why == \"\" ? \"\" : \"; \") + GetName(h) + \": \" + r;"
      " n++; h = GetHenchman(OBJECT_SELF, n);"
      "}"
      "SetLocalInt(OBJECT_SELF, \"nwn5e_follow_moved\", moved);"
      "SetLocalString(OBJECT_SELF, \"nwn5e_follow_why\", why == \"\" ? \"no henchmen\" : why);";
  Run(code, pc, "henchmen follow");
  void* creature = CreatureById(pc);
  if (!creature) return;
  const int moved = engine::GetLocalInt(creature, "nwn5e_follow_moved");
  const std::string why = engine::GetLocalString(creature, "nwn5e_follow_why");
  std::string& last = g_follow_why[pc];
  if (why != last || moved != 0) {
    last = why;
    Log("stealth watch: 0x%08X %s - henchmen: %s (%+d into stealth mode)", pc, hiding ? "hides" : "stopped hiding",
        why.c_str(), moved);
  }
}

// A player's henchman: its master is a player character.
bool PlayersHenchman(void* creature) {
  if (Field<uint16_t>(creature, ee::kCreatureAssociateType) != ee::kAssociateTypeHenchman) return false;
  const uint32_t master = Field<uint32_t>(creature, ee::kCreatureMaster);
  void* owner = master && master != ee::kObjectInvalid ? CreatureById(master) : nullptr;
  return owner && Field<int32_t>(owner, ee::kCreatureIsPlayerCharacter) != 0;
}

// A henchman's own ghost look and light level off.
void ClearHider(uint32_t id) {
  Run("DeleteLocalInt(OBJECT_SELF, \"nwn5e_light_level\"); DeleteLocalInt(OBJECT_SELF, \"nwn5e_light_carried\");"
      "effect g = GetFirstEffect(OBJECT_SELF);"
      "while (GetIsEffectValid(g)) { if (GetEffectTag(g) == \"nwn5e_ghost\") RemoveEffect(OBJECT_SELF, g); g = GetNextEffect(OBJECT_SELF); }",
      id, "clearing a henchman");
  SetStealthOpacity(id, 0.0f);
}

// HS3: a player's henchman hiding, once a second - its light and see-through look.
void HenchmanPass(void* creature, uint32_t id) {
  Watch& watch = g_watches[id];
  const uint64_t now = GetTickCount64();
  const bool hiding = Field<uint8_t>(creature, ee::kCreatureStealthMode) == 1;
  if (now < watch.next && hiding == watch.on) return;  // a change: at once (see kCheckMs)
  watch.next = now + kCheckMs;
  void* area = engine::AreaOf(creature);
  if (!area) return;
  if (area != watch.area) {
    watch.area = area;
    if (watch.on) ClearHider(id);
    watch.on = false;
  }
  if (hiding) {
    if (!watch.on) Log("stealth watch: henchman 0x%08X hides", id);
    if (g_config.stealth_light && g_config.perception == rules::RuleVariant::kFaithful) {
      Run("object pc = OBJECT_SELF; location at = GetLocation(pc);" + LightPart(CarriedLightRadius(creature), false), id,
          "henchman light");
    }
    if (StealthGhostOn()) SetStealthOpacity(id, OpacityFor(creature));
    watch.on = true;
  } else if (watch.on) {
    ClearHider(id);
    watch.on = false;
    Log("stealth watch: henchman 0x%08X stopped hiding", id);
  }
}

// #9 d: a creature near the hiding player character, each AI pass - when its next look is due, it looks about if
// nothing keeps it from it (rules::IdleLookBlocker), turned from its post's facing and back to it.
void IdleLook(void* creature, uint32_t id) {
  if (!g_hider || !g_hider_area || id == g_hider) return;
  const float x = Field<float>(creature, ee::kObjectPositionX), y = Field<float>(creature, ee::kObjectPositionY);
  const float metres = sqrtf((x - g_hider_x) * (x - g_hider_x) + (y - g_hider_y) * (y - g_hider_y));
  if (engine::AreaOf(creature) != g_hider_area || metres > rules::kIdleLookReach) {
    if (!g_lookers.empty()) g_lookers.erase(id);
    return;
  }
  const uint64_t now = GetTickCount64();
  auto found = g_lookers.find(id);
  if (found == g_lookers.end()) {
    // First near the hider: its first look a whole wait from now, not at once when you hide.
    Looker fresh;
    fresh.next = now + rules::IdleLookWaitMs(g_look, LookRoll());
    g_lookers.emplace(id, fresh);
    return;
  }
  Looker& looker = found->second;
  if (now < looker.next) return;
  looker.next = now + rules::IdleLookWaitMs(g_look, LookRoll());
  const double wait = (looker.next - now) / 1000.0;
  rules::IdleLookFacts facts;
  facts.player = Field<int32_t>(creature, ee::kCreatureIsPlayerCharacter) != 0;
  const uint32_t master = Field<uint32_t>(creature, ee::kCreatureMaster);
  facts.associate = master != 0 && master != ee::kObjectInvalid;
  facts.dead = engine::IsDeadOrDying(creature);
  facts.hostile = engine::IsEnemy(creature, g_hider);
  facts.fighting = Field<int32_t>(creature, ee::kCreatureInCombat) != 0;
  facts.searching = Field<uint8_t>(creature, ee::kCreatureDetectMode) != 0;
  facts.investigating = engine::GetLocalInt(creature, "nwn5e_seek") > 0;
  facts.hiding = Field<uint8_t>(creature, ee::kCreatureStealthMode) == 1;
  facts.busy = !engine::HasNoOrders(creature);
  facts.metres = metres;
  const rules::IdleLookBlock block = rules::IdleLookBlocker(facts);
  static int blocks_logged = 0;
  if (block != rules::IdleLookBlock::kNone) {
    if (block != looker.last && facts.hostile && blocks_logged < 60) {
      ++blocks_logged;
      Log("stealth watch: 0x%08X doesn't look about - %s (asked again in %.1f s)", id, rules::IdleLookBlockName(block),
          wait);
    }
    looker.last = block;
    if (looker.has_post && rules::IdleLookMovedOff(looker.post_x, looker.post_y, x, y)) looker.has_post = false;
    return;
  }
  const float facing = rules::FacingDegrees(atan2f(Field<float>(creature, ee::kObjectOrientationY),
                                                   Field<float>(creature, ee::kObjectOrientationX)) *
                                            180.0f / 3.14159265f);
  if (!looker.has_post || rules::IdleLookMovedOff(looker.post_x, looker.post_y, x, y)) {
    looker.has_post = true;
    looker.post_x = x;
    looker.post_y = y;
    looker.post_facing = facing;
  }
  const bool left = LookRoll() < 0.5;
  const float turn = rules::IdleLookTurn(g_look, LookRoll(), left);
  const float to = rules::FacingDegrees(looker.post_facing + turn);
  char code[600];
  sprintf_s(code,
            "object o = OBJECT_SELF; int done = 2;"
            "if (!IsInConversation(o) && GetCommandable(o)) {"
            " ActionDoCommand(SetFacing(%.1f));"
            " ActionPlayAnimation(ANIMATION_LOOPING_LOOK_FAR, 1.0, %d.0);"
            " ActionDoCommand(SetFacing(%.1f));"
            " done = 1;"
            "}"
            "SetLocalInt(o, \"nwn5e_look_done\", done);",
            to, g_look.hold_seconds, looker.post_facing);
  Run(code, id, "idle look");
  if (engine::GetLocalInt(creature, "nwn5e_look_done") != 1) {
    if (looker.last != rules::IdleLookBlock::kBusy && blocks_logged < 60) {
      ++blocks_logged;
      Log("stealth watch: 0x%08X doesn't look about - in a conversation or not commandable (asked again in %.1f s)", id,
          wait);
    }
    looker.last = rules::IdleLookBlock::kBusy;
    return;
  }
  looker.last = block;
  static int looks_logged = 0;
  if (looks_logged < 300) {
    ++looks_logged;
    Log("stealth watch: 0x%08X looks about - %+.0f degrees (%s; facing %.0f -> %.0f), holds %d s, back to %.0f; "
        "its next look in %.1f s%s",
        id, turn, left ? "left" : "right", looker.post_facing, to, g_look.hold_seconds, looker.post_facing, wait,
        looks_logged == 300 ? " (further looks not logged)" : "");
  }
}

// #9: a searching creature near the hiding player character, each AI pass - standing still, it glances about
// (rules::GlanceFacing), only while its current action is a wait or it has none.

void Glance(void* creature, uint32_t id) {
  const uint64_t now = GetTickCount64();
  const float x = Field<float>(creature, ee::kObjectPositionX), y = Field<float>(creature, ee::kObjectPositionY);
  const float metres = sqrtf((x - g_hider_x) * (x - g_hider_x) + (y - g_hider_y) * (y - g_hider_y));
  if (!SearchingNow(creature) || engine::AreaOf(creature) != g_hider_area || metres > rules::kIdleLookReach ||
      Field<int32_t>(creature, ee::kCreatureIsPlayerCharacter) != 0 || engine::IsDeadOrDying(creature) ||
      !engine::IsEnemy(creature, g_hider)) {
    if (!g_glancers.empty()) g_glancers.erase(id);
    return;
  }
  Glancer& g = g_glancers[id];
  if (g.still_since == 0 || (x - g.x) * (x - g.x) + (y - g.y) * (y - g.y) > 0.05f * 0.05f) {
    // Moving (or new): a stand begins once it stops.
    g.x = x;
    g.y = y;
    g.still_since = now;
    g.n = 0;
    g.next = 0;
    return;
  }
  if (!rules::GlanceDue(static_cast<int>(now - g.still_since), now >= g.next)) return;
  const float facing = rules::FacingDegrees(atan2f(Field<float>(creature, ee::kObjectOrientationY),
                                                   Field<float>(creature, ee::kObjectOrientationX)) *
                                            180.0f / 3.14159265f);
  if (g.n == 0) {
    g.base = facing;
    float hx = 0.0f, hy = 0.0f;
    g.has_toward = false;
    if (HeardSpot(id, g_hider, &hx, &hy) && (hx - x) * (hx - x) + (hy - y) * (hy - y) >= 1.5f * 1.5f) {
      g.has_toward = true;
      g.toward = rules::FacingDegrees(atan2f(hy - y, hx - x) * 180.0f / 3.14159265f);
    }
    g.left_first = LookRoll() < 0.5;
  }
  // #9 (2026-11-23): one searching urgently (harmed by the hider it can't find) glances quicker and wider.
  const rules::GlanceTuning* urgent = EmergencyGlanceFor(id);
  const rules::GlanceTuning& tuning = urgent ? *urgent : g_glance;
  const float to = rules::GlanceFacing(tuning, g.base, g.n, LookRoll(), g.has_toward, g.toward, g.left_first);
  const int hold = rules::GlanceHoldMs(tuning, LookRoll());
  char code[400];
  // 36: ACTION_WAIT (an investigation's wait at the noise, #133's); none at all is fine too.
  sprintf_s(code,
            "object o = OBJECT_SELF; int a = GetCurrentAction(o); int done = a;"
            "if (a == 36 || (%s && a == ACTION_INVALID)) { SetFacing(%.1f); done = -1; }"
            "SetLocalInt(o, \"nwn5e_glanced\", done);",
            engine::HasNoOrders(creature) ? "TRUE" : "FALSE", to);
  Run(code, id, "glance");
  const int done = engine::GetLocalInt(creature, "nwn5e_glanced");
  static int logged = 0;
  if (done != -1) {
    g.next = now + 500;  // busy (walking, its head turns, a fight ...): asked again soon
    static int busy_logged = 0;
    if (busy_logged < 20) {
      ++busy_logged;
      Log("stealth watch: 0x%08X searching, stands but doesn't glance - busy (action %d)", id, done);
    }
    return;
  }
  g.next = now + hold;
  if (logged < 300) {
    ++logged;
    Log("stealth watch: 0x%08X glances (%s%s) - facing %.0f -> %.0f, holds %.1f s%s", id,
        g.n == 0 && g.has_toward ? "toward where it heard you" : "about", urgent ? ", urgently" : "", facing, to,
        hold / 1000.0,
        logged == 300 ? " (further glances not logged)" : "");
  }
  ++g.n;
}

// #193: red finds at once (the top) - with found_ends_hiding and the calm cones; off, nothing changes.
bool RedFindOn() {
  return g_config.found_ends_hiding && g_config.perception == rules::RuleVariant::kFaithful &&
         g_config.hiders_need_search && g_config.vision_cone > 0 && g_config.vision_cone < 360;
}

// The hiding player character, while not found yet (its stealth mode goes on the next script tick once found), for a
// hostile's look: an enemy of it, not a player character, not dead.
void* HiderToLookFor(void* creature) {
  void* hider = CreatureById(g_hider);
  if (!hider || Field<uint8_t>(hider, ee::kCreatureStealthMode) != 1 ||
      engine::GetLocalInt(hider, "nwn5e_found_out") != 0) {
    return nullptr;
  }
  if (Field<int32_t>(creature, ee::kCreatureIsPlayerCharacter) != 0 || engine::IsDeadOrDying(creature) ||
      !engine::IsEnemy(creature, g_hider)) {
    return nullptr;
  }
  return hider;
}

// #197, at a creature's once-a-second weighing: it sees the hiding player character clearly (SeesHiderClearly) - its
// cone red whatever the margin, and it finds the hider at once (FindInRedCone). `metres`: how far the hider is.
bool SeenClearlyNow(void* creature, float sight, float* metres) {
  *metres = 0.0f;
  if (!RedFindOn()) return false;
  void* hider = HiderToLookFor(creature);
  return hider && SeesHiderClearly(creature, hider, sight, g_pass, metres);
}

// #193, at a creature's once-a-second weighing (`margin` just weighed, its rings drawn in the last pass): a calm
// hostile whose cone is red, with the hiding player character inside it as drawn, looks for it now. #197: one that
// sees it clearly (`clearly`, `clear_metres` away; calm or searching) looks too, and finds it whatever the totals.
void FindInRedCone(void* creature, uint32_t id, int margin, float sight, bool clearly, float clear_metres) {
  if (!RedFindOn() || (!clearly && rules::ConeColourOf(margin) != rules::kConeRed)) return;
  void* hider = HiderToLookFor(creature);
  if (!hider) return;
  const bool searching = SearchingNow(creature);
  if (clearly) {
    // Its cone was read as the sight checks read it (the look reads it again); no d20 of a searching one's counts.
    const bool found = LookForHiderNow(creature, hider, true);
    static int clear_finds_logged = 0, clear_misses_logged = 0;
    int& logged = found ? clear_finds_logged : clear_misses_logged;
    if (logged >= (found ? 100 : 40)) return;
    ++logged;
    Run("SetLocalString(OBJECT_SELF, \"nwn5e_red_name\", GetName(OBJECT_SELF));", id, "name");
    const std::string name = engine::GetLocalString(creature, "nwn5e_red_name");
    if (found) {
      Log("stealth: 0x%08X %s sees 0x%08X clearly (bright light, in its cone, no Three-Quarters Cover, not obscured) - "
          "found whatever its Stealth total, %.1f m away%s%s",
          id, name.c_str(), g_hider, clear_metres, searching ? " (searching: no d20)" : "",
          logged == 100 ? " (further clear finds not logged)" : "");
    } else {
      Log("stealth: 0x%08X %s sees 0x%08X clearly, %.1f m away - but its look doesn't find it (the engine's sight "
          "range or line)%s",
          id, name.c_str(), g_hider, clear_metres, logged == 40 ? " (further clear misses not logged)" : "");
    }
    return;
  }
  if (searching) return;
  float metres = 0.0f, reach = 0.0f;
  const int inside = DrawnConeSees(creature, hider, &metres, &reach);
  bool in_cone = inside == 1;
  if (inside < 0) {
    // Not drawn in slices yet: the cone's angle on its facing, within its sight.
    const float dx = Field<float>(hider, ee::kObjectPositionX) - Field<float>(creature, ee::kObjectPositionX);
    const float dy = Field<float>(hider, ee::kObjectPositionY) - Field<float>(creature, ee::kObjectPositionY);
    metres = sqrtf(dx * dx + dy * dy);
    in_cone = metres <= sight && rules::WithinVisionCone(dx, dy, Field<float>(creature, ee::kObjectOrientationX),
                                                         Field<float>(creature, ee::kObjectOrientationY),
                                                         static_cast<float>(g_config.vision_cone));
  }
  if (!in_cone) return;
  const bool found = LookForHiderNow(creature, hider, false);
  static int finds_logged = 0, misses_logged = 0;
  int& logged = found ? finds_logged : misses_logged;
  if (logged >= (found ? 100 : 40)) return;
  ++logged;
  Run("SetLocalString(OBJECT_SELF, \"nwn5e_red_name\", GetName(OBJECT_SELF));", id, "name");
  const std::string name = engine::GetLocalString(creature, "nwn5e_red_name");
  if (found) {
    Log("stealth: 0x%08X %s's cone is red (margin %d) - finds 0x%08X at once, %.1f m away%s", id, name.c_str(), margin,
        g_hider, metres, logged == 100 ? " (further red finds not logged)" : "");
  } else {
    Log("stealth: 0x%08X %s's cone is red (margin %d) with 0x%08X inside it, %.1f m away - but its look doesn't find "
        "it (the engine's sight range or line, cover, or the light)%s",
        id, name.c_str(), margin, g_hider, metres, logged == 40 ? " (further misses not logged)" : "");
  }
}

// Every creature, each AI pass: its ring rows as locals, written when they change.
void WriteRanges(void* creature, uint32_t id) {
  const bool fighting = Field<int32_t>(creature, ee::kCreatureInCombat) != 0;
  const float sight = Field<float>(creature, kSightRange + (fighting ? 4 : 0));
  const float hear = Field<float>(creature, kHearRange + (fighting ? 4 : 0));
  const int sight_row = RingRow(kSightRingRow, sight), hear_row = RingRow(kHearRingRow, hear);
  // The cone's colour: this creature's look against the hiding character, once a second.
  int& colour = g_colour.emplace(id, rules::kConeYellow).first->second;
  const uint64_t now = GetTickCount64();
  uint64_t& next = g_next_colour[id];
  bool weighed = false, clearly = false;
  int margin = 0;
  float clear_metres = 0.0f;
  if (g_hider && g_hider != id && now >= next) {
    next = now + 1000;
    if (SpotMargin(creature, CreatureById(g_hider), &margin)) {
      colour = rules::ConeColourOf(margin);
      weighed = true;
      // #197: seen clearly - red whatever the margin.
      clearly = SeenClearlyNow(creature, sight, &clear_metres);
      if (clearly) colour = rules::kConeRed;
    }
  }
  const int cone_row = ConeRow(sight, colour);
  // #9 c and the sweep: its cone, in slices, when the last pass drew its rings.
  if (g_hider || !g_cones.empty()) {
    const bool drawn = g_hider && g_hider != id && g_pass > 0 && hear_row > 0 &&
                       engine::GetLocalInt(creature, "nwn5e_ring_pass") == g_pass;
    UpdateCone(creature, id, sight, colour, cone_row, drawn);
    // #193: a red cone finds at once - after its slices are drawn, so the look reads the cone as it is shown; #197:
    // so does one that sees the hider clearly.
    if (weighed && drawn && cone_row > 0) FindInRedCone(creature, id, margin, sight, clearly, clear_metres);
  }
  const int64_t key = (static_cast<int64_t>(sight_row) * 10000 + hear_row) * 10000 + (cone_row + 1);
  auto it = g_rings.find(id);
  if (it != g_rings.end() && it->second == key) return;
  g_rings[id] = key;
  engine::SetLocalInt(creature, kVarSightRing, sight_row);
  engine::SetLocalInt(creature, kVarHearRing, hear_row);
  engine::SetLocalInt(creature, kVarConeRing, cone_row);
  engine::SetLocalInt(creature, kVarRingLift, static_cast<int>(id % 11) * 2);
  static int logged = 0;
  if (logged < 8) {
    ++logged;
    Log("stealth watch: 0x%08X sees %.1f m, hears %.1f m%s", id, sight, hear, fighting ? " (fighting)" : "");
  }
}

void Update(void* creature) {
  if (!creature) return;
  const uint32_t id = Field<uint32_t>(creature, ee::kObjectId);
  if (g_config.stealth_rings > 0) WriteRanges(creature, id);
  if (Field<int32_t>(creature, ee::kCreatureIsPlayerCharacter) == 0) {
    if (PlayersHenchman(creature)) {
      HenchmanPass(creature, id);
    } else if (g_hider) {
      if (IdleLookOn()) IdleLook(creature, id);
      if (SearchConeOn()) Glance(creature, id);
    }
    return;
  }
  Watch& watch = g_watches[id];
  const uint64_t now = GetTickCount64();
  const bool hiding = Field<uint8_t>(creature, ee::kCreatureStealthMode) == 1;
  // #9 a: for the light gem, the light twice a second - alone, half way between passes.
  if (hiding && watch.on && now < watch.next && now >= watch.half && g_config.light_gem && g_config.stealth_light &&
      g_config.perception == rules::RuleVariant::kFaithful) {
    watch.half = watch.next;
    Run("object pc = OBJECT_SELF; location at = GetLocation(pc);" + LightPart(CarriedLightRadius(creature), false), id,
        "light");
    if (StealthGhostOn()) SetStealthOpacity(id, OpacityFor(creature));
    return;
  }
  if (now < watch.next && hiding == watch.on) return;  // a change: at once (see kCheckMs)
  watch.next = now + kCheckMs;
  watch.half = now + kCheckMs / 2;
  void* area = engine::AreaOf(creature);
  if (!area) return;
  if (hiding) {
    g_hider = id;
    g_hider_area = area;
    g_hider_x = Field<float>(creature, ee::kObjectPositionX);
    g_hider_y = Field<float>(creature, ee::kObjectPositionY);
  } else if (g_hider == id) {
    g_hider = 0;
    g_hider_area = nullptr;
    g_lookers.clear();  // the next hide starts the looks afresh
    g_glancers.clear();
  }
  if (area != watch.area) {
    // A new area (or a loaded game): markers and rings left in it from before go.
    watch.area = area;
    Clear(id);
    watch.on = false;
  }
  if (hiding) {
    if (!watch.on) {
      Log("stealth watch: 0x%08X hides - watching who notices it", id);
      watch.passes = 0;
    }
    ++watch.passes;
    Pass(id, CarriedLightRadius(creature));
    // The see-through look's opacity for its light and Stealth bonus (stealth_ghost.cpp).
    if (StealthGhostOn()) SetStealthOpacity(id, OpacityFor(creature));
    if (g_config.henchmen_follow_stealth) Follow(id, true, watch.passes == 1, watch.passes <= 2);
    watch.on = true;
  } else if (watch.on) {
    Clear(id);
    watch.on = false;
    if (g_config.henchmen_follow_stealth) Follow(id, false, false, false);
    const int started = engine::GetLocalInt(creature, "nwn5e_seek_started");
    Log("stealth watch: 0x%08X stopped hiding - markers and rings off (%d investigations so far)", id, started);
  }
}

}  // namespace

// #9 c and the sweep: the rule's side (rules_perception.cpp) - 1 when `hider` is inside `observer`'s cone as drawn in
// slices (inside a drawn slice, within its length), 0 when it isn't (`metres` how far it is, `reach` the length of the
// slice its bearing falls in, 0 for none), -1 when its cone isn't drawn in slices. The rows read are the ones on it,
// so the rule and the drawing agree.
int DrawnConeSees(void* observer, void* hider, float* metres, float* reach) {
  *metres = 0.0f;
  *reach = 0.0f;
  if (!observer || !hider) return -1;
  const auto found = g_cones.find(Field<uint32_t>(observer, ee::kObjectId));
  if (found == g_cones.end() || found->second.drawn_sig == 0) return -1;
  const float dx = Field<float>(hider, ee::kObjectPositionX) - Field<float>(observer, ee::kObjectPositionX);
  const float dy = Field<float>(hider, ee::kObjectPositionY) - Field<float>(observer, ee::kObjectPositionY);
  const float off = rules::DegreesOffFacing(dx, dy, Field<float>(observer, ee::kObjectOrientationX),
                                            Field<float>(observer, ee::kObjectOrientationY));
  *metres = sqrtf(dx * dx + dy * dy);
  int c = 0, position = 0, length = 0;
  if (rules::ConeSliceRowParts(found->second.drawn[rules::ConeSliceAt(off)], &c, &position, &length)) {
    *reach = rules::kConeSliceLengths[length];
  }
  return rules::SeenInsideSlices(found->second.drawn, off, *metres) ? 1 : 0;
}

// #197 (rules_perception.cpp's SeesHiderClearly): the engine's own sight line (CNWSArea::ClearLineOfSight, as the
// cone slices ask it) from `observer`'s eyes (rules::EyeHeight by its size) to `hider`'s shoulders over its feet
// (rules::SliceTargetHeight) - walls and the tileset; false without the engine function or in another area.
bool EngineLineClear(void* observer, void* hider) {
  if (!g_clear_line_of_sight || !observer || !hider) return false;
  void* area = engine::AreaOf(observer);
  if (!area || engine::AreaOf(hider) != area) return false;
  const Vec3 eye{Field<float>(observer, ee::kObjectPositionX), Field<float>(observer, ee::kObjectPositionY),
                 Field<float>(observer, ee::kObjectPositionZ) +
                     rules::EyeHeight(Field<int32_t>(observer, ee::kCreatureSize))};
  const Vec3 to{Field<float>(hider, ee::kObjectPositionX), Field<float>(hider, ee::kObjectPositionY),
                Field<float>(hider, ee::kObjectPositionZ) +
                    rules::SliceTargetHeight(Field<int32_t>(hider, ee::kCreatureSize))};
  Vec3 at = to;
  uint32_t object = ee::kObjectInvalid;
  return g_clear_line_of_sight(area, eye, to, &at, &object, Field<uint32_t>(observer, ee::kObjectId),
                               Field<uint32_t>(hider, ee::kObjectId), 1) == 1;
}

// #195 (rules_perception.cpp, as a hide starts): the light where `creature` stands now - 0 dark, 1 dim, 2 bright, the
// stealth watch's own reading (G) - and whether a darkness effect is on it (a Fog Cloud's, NWN's Darkness). Read by a
// script of its own: no message, no ghost look; its two locals deleted once read (unset - a failed script - reads
// as unknown: bright, no darkness).
int HideSpotNow(void* creature, bool* darkness) {
  *darkness = false;
  if (!creature) return 2;
  const uint32_t id = Field<uint32_t>(creature, ee::kObjectId);
  Run("object pc = OBJECT_SELF; location at = GetLocation(pc);" + LightReading(CarriedLightRadius(creature)) +
          "SetLocalInt(pc, \"nwn5e_hide_light\", light + 1);"
          "int dk = 0; effect dfx = GetFirstEffect(pc);"
          "while (GetIsEffectValid(dfx)) { if (GetEffectType(dfx) == EFFECT_TYPE_DARKNESS) dk = 1; dfx = GetNextEffect(pc); }"
          "SetLocalInt(pc, \"nwn5e_hide_dark\", dk);",
      id, "hide light");
  *darkness = engine::GetLocalInt(creature, "nwn5e_hide_dark") != 0;
  const int light = engine::GetLocalInt(creature, "nwn5e_hide_light") - 1;
  // Read: gone again (not kept into a save).
  Run("DeleteLocalInt(OBJECT_SELF, \"nwn5e_hide_light\"); DeleteLocalInt(OBJECT_SELF, \"nwn5e_hide_dark\");", id,
      "hide light");
  return light < 0 ? 2 : light;
}

// rules_perception.cpp: whether a searching creature keeps a cone (search_cone) rather than seeing all round.
bool SearchConesOn() { return SearchConeOn(); }
// rules_perception.cpp: whether the drawn cones are shortened by light (so darkness inside one is seen at -5).
bool LightDrawnCones() { return LightConesOn(); }

void InstallStealthWatch() {
  g_investigate = g_config.heard_investigates && g_config.perception == rules::RuleVariant::kFaithful;
  if (!g_config.stealth_marker && g_config.stealth_rings <= 0 && !g_investigate) return;
  g_clear_line_of_sight = reinterpret_cast<ClearLineOfSightFn>(EngineExport(ee::kClearLineOfSight));
  rules::IdleLookTuning look;
  look.min_seconds = g_config.idle_look_min_seconds;
  look.max_seconds = g_config.idle_look_max_seconds;
  look.min_degrees = g_config.idle_look_min_degrees;
  look.max_degrees = g_config.idle_look_max_degrees;
  look.hold_seconds = g_config.idle_look_hold;
  g_look = rules::SaneIdleLook(look);
  g_look_dice.seed(static_cast<uint32_t>(GetTickCount64()));
  g_compute_height = reinterpret_cast<ComputeHeightFn>(EngineExport(ee::kComputeHeight));
  rules::GlanceTuning glance;
  glance.min_degrees = g_config.search_glance_min_degrees;
  glance.max_degrees = g_config.search_glance_max_degrees;
  glance.min_ms = g_config.search_glance_min_ms;
  glance.max_ms = g_config.search_glance_max_ms;
  g_glance = rules::SaneGlance(glance);
  if (AddCreatureUpdateListener(&Update)) {
    Log("stealth watch: while a player character hides - markers %s, rings on the nearest %d, heard -> investigate %s",
        g_config.stealth_marker ? "on" : "off", g_config.stealth_rings, g_investigate ? "on (2024)" : "off");
    // #9 c's launch line: its key and what it does.
    if (!ConesOn()) {
      Log("stealth watch: vision cones in slices off - no calm cones (stealth_rings, perception, hiders_need_search, "
          "vision_cone)");
    } else if (!CutsOn()) {
      Log("stealth watch: vision cones in slices, not cut at walls - %s",
          !g_config.cone_walls ? "cone_walls=0" : "NO CNWSArea::ClearLineOfSight / ComputeHeight export");
    } else {
      Log("stealth watch: vision cones cut at walls - cone_walls=1: %d-degree slices round the creature (%d for the "
          "%d-degree calm cone), each its line of sight (CNWSArea::ClearLineOfSight, to 1 m over the ground there), "
          "1-50 m in %d steps, rows %d-%d and %d-%d; the nearest %d hostiles, measured %d positions an update, %d "
          "sight lines a second at most",
          static_cast<int>(rules::kConeSliceDegrees),
          rules::ConeSliceSpan(rules::DrawnConeDegrees(g_config.vision_cone)).count,
          rules::DrawnConeDegrees(g_config.vision_cone), rules::kConeSliceLengthCount, rules::kConeSliceRow,
          rules::kConeSliceRowLast, rules::kConeSliceRearRow, rules::kConeSliceRearRowLast, g_config.stealth_rings,
          kPositionsPerUpdate, kTestsPerSecond);
    }
    // #9's light-shortened slices: their launch line.
    if (!LightConesOn()) {
      Log("stealth watch: cones shortened by light off (cone_light=%d, stealth_light=%d) - full reach in any light",
          g_config.cone_light ? 1 : 0, g_config.stealth_light ? 1 : 0);
    } else {
      Log("stealth watch: cones shortened by light - cone_light=1: each slice to the farthest point it could spot you "
          "(dim light or brighter, or darkness within its darkvision - feat 228 or the darkvision visual 182, 18 m), "
          "contiguous out to a lit patch, sampled every 1 m; full reach in a lit area outdoors or carrying a light");
    }
    // The searching cone's launch line.
    if (!SearchConeOn()) {
      Log("stealth watch: searching cones off (search_cone=%d) - a searching enemy sees all round (its ring)",
          g_config.search_cone);
    } else {
      Log("stealth watch: searching cones - search_cone=%d search_glance_min_degrees=%d search_glance_max_degrees=%d "
          "search_glance_min_ms=%d search_glance_max_ms=%d: a searching enemy's %d-degree cone on its facing; standing, "
          "it glances %d-%d degrees (first toward where it heard you), holding %.1f-%.1f s; it sees a hider only inside "
          "its cone (a d20 Perception roll)",
          g_config.search_cone, g_config.search_glance_min_degrees, g_config.search_glance_max_degrees,
          g_config.search_glance_min_ms, g_config.search_glance_max_ms, rules::DrawnConeDegrees(g_config.search_cone),
          g_glance.min_degrees, g_glance.max_degrees, g_glance.min_ms / 1000.0, g_glance.max_ms / 1000.0);
    }
    InstallLightGem();  // #9 a: its own launch line
    // #9 d's launch line.
    if (!g_config.idle_look) {
      Log("stealth watch: idle looks off (idle_look=0) - calm enemies keep facing one way");
    } else if (!IdleLookOn()) {
      Log("stealth watch: idle looks - idle_look=1 but off: no calm vision cones (perception, hiders_need_search, "
          "vision_cone)");
    } else {
      Log("stealth watch: idle looks - idle_look=1 idle_look_min_seconds=%d idle_look_max_seconds=%d "
          "idle_look_min_degrees=%d idle_look_max_degrees=%d idle_look_hold=%d: calm hostiles within %.0f m of a "
          "hiding player character turn left or right, hold the look and turn back to their post",
          g_look.min_seconds, g_look.max_seconds, g_look.min_degrees, g_look.max_degrees, g_look.hold_seconds,
          rules::kIdleLookReach);
    }
  }
}
