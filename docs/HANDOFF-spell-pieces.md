# Hand-off: a spell as four reusable phase pieces (#189)

Written 2026-11-27 for the session that builds it. It names the real files and functions, read on that day (nwn5e-ee
`main` at 4ee0c84, nwn5e-tools as it sat beside it). Marks: **Verified** = read in the code; **Proposal** = a design for you
to confirm; **Not verified** = a guess to check first. Public repo, SRD only: no game file is quoted here, only names.

## 1. Goal and the owner's decisions

**The idea (owner, 2026-11-27, #189):** "is there some way to make the creation of the spells in the spell bench more
intuitive? Like breaking the spell animation in different chunks: Casting - Motion, Sound and VFX, Projectile - VFX and
Sound, Hit - VFX and Sound, Effect - VFX and Sound", then "I'd like to be able to create each of those separately, save them
and then go "Long cast with blue particles" -> "lightning beam" -> "blue light with shadows and green smoke" -> "blue glow with
zappy sounds". each of those being selected from an appropriate list of saved effect for each respective phase".

**Decided (owner, 2026-11-27: "go with your picks and then make a hand-off for the next session to pick up and build this").**
Recorded in #189's second comment and in docs/TOOLS-PLAN.md, "A spell as four reusable phase pieces":
- A spell's look is four references - Cast, Projectile, Hit, Effect - each to a named, saved piece from that phase's own list.
  A piece bundles what its phase needs, including its own timing.
- **References, not copies.** Editing a piece changes every spell that uses it; a "Make my own copy" button changes it for one
  spell only. A shipped spell takes its pieces along, by name.
- **Made inside the Spell & Attack Bench,** a tab per phase, using the pickers that exist (recipes, effects, sounds, flights,
  beams), so a piece is seen in the context of the whole spell.
- **A piece carries its own timing** (its length and its start within its phase: a hit's delay, a beam's hold); the spell only
  places the phases in order.
- **Stages:** (1) the piece format and library, the look as four picks, Cast and Hit first; (2) Projectile - flights as saved
  pieces, and the beam attack (#186 part b); (3) Effect, with the condition looks (#165). Existing looks convert into four
  pieces each.

**The beam decisions that stage 2 must honour** (owner, 2026-11-24, #186; "I'll accept your recommendations, note them down,
bt we won't build them yet", TOOLS-PLAN "Beam effects", the last paragraph): several beams staggered about 0.25 s apart, each
with its own hit or miss; a hold time on the look ("beam for N seconds"), any fade keyed in the beam's own effect.

**Linked issues:** #189 (this), #186 (beams; part b is the beam attack), #165 (condition looks - the Effect phase's cousin),
#155 (the Spell & Attack Bench, pieces 1 and 2a: the look and the flights), #171 (the target-count markers; its colours are
the owner's for Magic Missile blue, Scorching Ray orange, Eldritch Blast violet - useful default colours for pieces), #185
(Save over a shipped name, the name-clash precedent), #162 (a look on the caster, Personal rows, the smites), #168 (player
text rules).

**Never auto-advance (CLAUDE.md).** Finishing a stage is not permission to start the next; the owner picks. Each stage below
ends with what to ask.

## 2. How the Spell & Attack Bench works today (nwn5e-tools/spell_bench/)

**Verified.** Start: `spell_bench.bat` (Node 18+, no dependencies), http://127.0.0.1:8768/, options `--build`, `--game`,
`--port`, `--no-open`, `--no-libraries`. Its README is spell_bench/README.md (read it).

### 2.1 The files

| File | What it is |
|---|---|
| `server.js` (440 lines) | The HTTP server and the only writer of disk. Paths, the API, Play in game's request file. |
| `public/index.html`, `style.css` | The page: the benches' shared frame (`../common/frame.js`, `frame.css`): bar, scene drawer, 3D stage, card panel, timeline. |
| `public/app.js` (638) | Page state (`state.info`, `state.catalog`, `state.look`, `state.row`, `state.scene`), loading, the body rig, recipe clips (`recipeClip`, `loadClips`), `computeFrame(t)` (everything the stage and timeline show at time t), `openLook`, `startLookFor`, `fillLooks`. |
| `public/editor.js` (750) | The cards (`renderCards`), their edits (`edited`), undo/redo history, the timeline wiring (`timelineRows`), sound rows, `effectWithSound`, presets (`loadPresets`, `savePreset`, `applyPreset`), Save / Play in game / Stop (`post`, the three button handlers) and the game-link poll (`pollLink`). |
| `public/look.js` (584) | The look as data: `readLook`, `writeLook`, `partsFor`, `onCaster`, `timeline(...)` (the lanes' bars and markers), `hitTiming`, `formationSpots`, `leapOrder`, `overlays` (spells.look.txt), `readPreset`/`conjurePreset`/`applyPreset`, `castWarnings`, `setTableColumn`, `snap`. Runs in the page (`window.SpellLook`) and under node (`module.exports`). **Mirrors the C++ reader byte for byte.** |
| `public/flight.js` (130) | The flight kinds (homing, arc, straight, rise_dash), their settings (`Flight.RANGES`, `DEFAULTS`, `KINDS`), the segments, `mirvFlightSeconds`. Mirrors `src/data/anim_flight.cpp`. |
| `public/stage.js`, `particles.js`, `effects.js`, `sound.js` | The 3D stage; the effect drawing lifted from the VFX Bench; one VFX Bench `Sim` per effect event (drafts from `/api/effect`); the Web Audio sound player with the sound effects. |
| `public/timeline.js` | The Spell Bench's thin timeline; the shared one is `../common/timeline.js`. Lanes (const `LANES`): Animation, Cast VFX, Attack, Hit VFX, Sounds. |
| `public/picker.js`, `hints.js` | The filter box for long dropdowns (remembers its last filter per dropdown id); hints about sounds and recipes (a name's kind, length, who uses it). |
| `game_data.js` (348) | The game's KEY/BIF reader, 2DA tables with nwn5e's served rows over them (`servedTable`, `gameValues`), `catalog({gameDir, buildDir})` (the cards' lists) and the sounds as PCM WAV. |
| `effect_copies.js` | Visualeffects row copies with another sound (rows 2106-2199), `visualeffects.sounds.look.txt` (`FILE`). |
| `folders.js` | `LOOK_NAME` (`^[a-z0-9_]{1,32}$`), `writeWhole` (temp file then rename), `readFolder` (every `.look` that reads), `writeOverlay` (regenerates `spells.look.txt` from the folder's looks). |
| `ship.js` | Moves an accepted look into a checkout's `data/looks/` (see 2.5). |
| `spell_script.js` | What an NWN spell's impact script fires (first projectile row, first VFX_IMP/FNF): a new look for an NWN spell starts from it. |
| `checks/*_check.js`, `run.js`, `browser_check.mjs`, `browser_steps.mjs` | The checks (2.6). |

### 2.2 The look file and where looks live

One `.look` text file per spell, `key = value`, `#` comments; keys: `name`, `rows` (the spells.2da rows it dresses),
`rule_at`, `clip`/`clip_base`/`clip_seconds`, `conj_clip`/`conj_clip_base`, `release`, `leap_for`, `leap_after`, then the
"parts": `cast_vfx`/`cast_vfx_at`/`cast_vfx_for`, `missile`, `hit`, `leap_beam` (visualeffects rows, 0 none), the flight keys
(`flight`, `flight_speed`, `flight_height`, `flight_rise`, `flight_fall`, `flight_speedup`, `darts_fan`, `darts_stagger`,
`launch`), `sound = <cast|release|hit> <seconds> <resref> [pitch= shift= muffle= echo= reverb= volume= voice=]`, and
`table.<Column> = <value>` (spells.2da presentation columns, 18 allowed). A `[<row>]` line starts a variant: it copies the
parts so far; later lines are parts keys only; its first `sound` line clears the copied sounds (`sound = none` for none).
The reader refuses unknown keys, bad resrefs (1-16 of a-z 0-9 _), times outside 0-10 s, a release before `rule_at`, a section
for a row the look doesn't list. The canonical writer (`WriteSpellLook` / `writeLook`) writes numbers with at most 3 decimals,
and writes the flight keys only when not the default. `clip = (none)` (`NO_CLIP`) is "no animation".

- **Bench drafts:** `build\spellbench\looks\<name>.look` (Save), plus the generated `spells.look.txt` overlay and
  `visualeffects.sounds.look.txt` beside them. Today that folder holds `chromatic_orb`, `invisibility`, `magic_missile`.
- **Shipped looks:** `data\looks\` in the repo, copied by build.bat (`robocopy data "%OUT%\data" /MIR`) to `build\data\looks`.
  **Today the repo ships no `.look` file**, only the row overlays `progfx.look.txt`, `visualeffects.look.txt` (the six orbs,
  rows 2100-2105) and `visualeffects.flight.look.txt` (flight twins 2190-2199). The rule-side hooks (Chromatic Orb's
  `OrbLookOf`, Magic Missile's darts) work from the owner's drafts. The tests' canonical look is
  `tests/data/fixtures/chromatic_orb.look` (and `still_smite.look`).
- **Conjure presets:** `build\spellbench\presets\<name>.json` (`{name, conj_clip, table, sounds}`), served by
  `GET /api/presets`, `POST /api/preset`, applied by `applyPreset`. **A preset is a copy applied to a look, not a reference.**
  It is the nearest precedent for a Cast piece (2.4).
- **Recipes** (the Animation lane's clips): `build\animedit\recipes\*.recipe` (the owner's, from the Recipe Bench) over
  `build\data\anims\*.recipe` (shipped; repo `data/anims/`, five today: n5_cantrip, n5_cantriplp, n5_cridle, n5_crwalk,
  n5_psnmild), merged by `server.js recipeFiles()`; the page builds a clip by `recipeClip` (formula, keyed, or assembled by
  the anim helper over `/api/assemble`).

### 2.3 Load, edit, save, preview

- **Load:** `app.js start()` calls `/api/state` (looks from the bench folder, then shipped ones not shadowed by name; skipped
  files; recipes; recipe hints; body libraries; the game link), then `/api/catalog`. `openLook(name)` fetches `/api/look?name=`
  (bench folder first, then shipped) and `L.readLook`s it; a new look comes from `lookTextFor(row)` (an NWN spell's script
  visuals) or the `DEFAULT_LOOK` constant (Chromatic Orb). The server guards every API call when its code is stale
  (`stale()` - restart it after editing `look.js` or any file in `CODE`).
- **Edit:** the card panel `renderCards()` has six cards: 1 Animation, 2 Cast VFX, 3 Attack, 4 Target, 5 Hit VFX, 6 Sounds.
  Each field fires `edited(e)` which changes `S.look` (via `parts()` = the open variant's parts), pushes history, redraws.
  Effects are picked from `S.catalog` lists: `effects` (Type_FD D or F rows), `missiles` (P rows with a progfx of Type 10),
  `hits` (F rows), `beams` (B rows); sounds from `catalog.sounds` (every WAV resref) with the game's used sounds first.
- **Picking an effect's sound:** the effect's own sound lives in its visualeffects row (SoundImpact for F, SoundDuration for
  others). `effectWithSound` / `POST /api/effect-copy` copies the row into nwn5e's 2106-2199 with the sound changed
  (`effect_copies.js ensureCopy`) and the look points at the copy; `moveOwn` moves a built-in sound into the look's own
  `sound =` lines instead (so it can have effects).
- **Save:** `POST /api/look?name=` (text/plain, origin-checked by `fromPage`), the body read by `lookBody` through
  `L.readLook` (the server refuses what the game would), written whole to `build\spellbench\looks\<name>.look`, then
  `F.writeOverlay` rewrites `spells.look.txt`. The game loads both at its next start.
- **Preview:** `computeFrame(t)` (app.js) builds the stage state and `L.timeline(...)` builds the lanes' bars and markers;
  the timeline lanes are Animation (conjure bar 0..rule_at, cast bar rule_at..clip end), Cast VFX, Attack (in flight, from
  `release`), Hit VFX (hit bars, leaps), Sounds (game sounds plus the look's `sound =` lines by anchor). Dragging the release,
  a sound or the Cast VFX bar edits the look (snaps to the clip's key times within 6 px, else a 0.05 s grid).
- **Play in game:** the button POSTs the unsaved look to `/api/play?row=...&formation=...` (the scene in the query);
  `server.js requestLine()` makes the request line, `F.writeWhole(BENCH/request.look, line + "\n" + lookText)`. nwn5e-tools'
  `dev/spell_bench_link.cpp` (dev builds only, switch `[rules] vfx_bench`) polls `<dll>\spellbench\bench\request.look`, reads
  the look with `data::ReadSpellLook`, spawns the formation, fakes the cast, and calls `PlayLookHit`/`PlayLookMiss`/
  `PlayLookLeap`/`PlayLookDarts`/`PlayLookAt`; it answers in `status.txt` and writes `alive.txt` every 2 s.
  **Consequence for this feature: Play in game sends the look's whole text, so it must be a text the game can read with no
  help from the bench's folders.** See 4.3 (flatten).

### 2.4 The catalog and what the pickers can reach (a constraint)

`game_data.js catalog()` lists only what the game serves: `visualeffects` rows of the game's table, with nwn5e's rows over
it (`build\data\rows\visualeffects*.txt`) and the looks' overlays (`build\data\looks\`, `build\spellbench\looks\`).
**A VFX Bench effect saved by the owner (build\vfxedit\saved) has no visualeffects row**, so it cannot be a look's cast VFX or
hit today: the VFX Bench's Play in game borrows reserved row 1600 (rewritten live), and #165's first part is exactly "saved
effects get visualeffects rows". Shipped effects get rows by `vfx_bench/ship_*.js` (below) and are then in the catalog.
**Not tested, but it follows from the code:** the Spell Bench can use the VFX Bench's saved effects only as rows
that exist. Stage 1 therefore either (a) offers only effects that have rows (the game's, nwn5e's shipped, the bench's sound
copies), which is what the pickers do now, or (b) builds "saved effects get rows" first. Recommended: (a) for stage 1, and
ask the owner (section 7, risk R1).

The Cast piece generalises the conjure preset: its fields (conj_clip, the conjure table columns, cast-time sounds) are the
preset's, plus the cast clip, cast VFX and cast sounds.

### 2.5 Shipping

`ship.js <name> --ee <checkout>`: copies the bench draft into the checkout's `data\looks\`, rewrites that folder's
`spells.look.txt`, moves the look's effect-copy rows (2106-2199 it uses) from the bench registry into the checkout's
`visualeffects.sounds.look.txt` (refusing a clash), deletes the bench draft (so it stops winning over the shipped copy), and
rewrites the bench's overlay. The game session commits `data\looks\` afterwards. **Precedents for building shipped effects**
(VFX Bench side, nwn5e-tools `vfx_bench/`): `ship_beam.js` (a saved beam's models into `data\files`, drafts into
`tools\data\vfx`, a visualeffects B row in 3000-3099 and a progfx Type 7 row in 616-699 into `data\rows\*.beam_<name>.txt`),
`ship_sound.js` (writes a saved effect's sound into the shipped row's column), `ship_area.js`, and the repo's
`tools/data/heat/build.js` (one master draft `tools\data\vfx\n5_heat_sizzle.vfx` -> three more drafts, the models through
`WriteVfxModel`, and `data\rows\visualeffects.sizzle.txt`, writing only changed bytes). `vfx_bench/shipped.js` (#185) lists
the model names nwn5e ships (`S.create({ee, build}).where(name)`, `S.copyName(name, taken)`) and the VFX Bench's Save warns
over a shipped name (409 unless `?overwriteShipped=1`).

### 2.6 Checks (nwn5e-tools)

`node spell_bench/checks/run.js` runs every `*_check.js` in its own process (copies, effects, flight, game_data, hints,
look, particles, server, spell_script, stage). `browser_check.mjs` (headless Edge; steps in `browser_steps.mjs`) is separate.
`look_check.js` reads `tests/data/fixtures/chromatic_orb.look` from the checkout (`--ee`, default `..\..\nwn5e-ee`) and checks
`L.writeLook(L.readLook(fixture)) === fixture`, the refusals, flight times, formations, leap order. **The Spell Bench's checks
are not in `scripts/check_all.py`** (it lists the VFX Bench's); add them there (section 6).

## 3. The game side (nwn5e-ee)

**Verified.**

- **The reader:** `src/data/anim_look.h` / `anim_look.cpp` (646 lines). `ReadSpellLook(text, &look, &error)`,
  `WriteSpellLook`, `LookPartsFor(look, row)` (the row's section, else the defaults), `LookFlies`, `LookOnCaster`,
  `LookStill`, `LookClipSwaps`, `LookHitTiming`, `LookFlightTiming`, `LaunchPoint`, and the script builders `LookCastScript`,
  `LookHitScript`, `LookMissScript`, `LookLeapScript`, `LookLeapMissScript`, `LookRowCheckScript`, `LookDistanceScript`,
  `LookPlacesScript`, `LookProgfxScript`, `LookFlown`. Structs: `LookSound`, `LookParts` (cast_vfx, cast_vfx_at, cast_vfx_for,
  missile, hit, leap_beam, sounds, table, flight, launch), `SpellLook` (name, clip, clip_base, conj_clip, conj_clip_base,
  rows, rule_at, clip_seconds, release, leap_for, leap_after, parts, variants). Key parsing: `ReadPartsKey` (anonymous
  namespace, allowed in sections), `ReadFlightKey`, `ReadSoundEffect`; the top-level keys in `ReadSpellLook` (line 307).
  The scripts are NWScript text run by `RunScriptChunk` (every effect through `DelayCommand`; the beam today is only the
  leap's: `EffectBeam(leap_beam, from, BODY_NODE_CHEST)` for `leap_for` seconds, in `LeapScript`).
- **The JS twin:** `spell_bench/public/look.js` (same rules, same messages; `readLook`/`writeLook`). The pair is held by one
  fixture: `tests/data/fixtures/chromatic_orb.look`. C++: `tests/data/anim_look_test.cpp` (`AnimLookReadsTheFixture`,
  `AnimLookWritesTheFixtureBack`, `AnimLookRefuses`, and about 30 more); JS: `checks/look_check.js`. A change to the format
  changes the fixture (or adds a second one) and **both** reader tests in the same step.
- **The flight:** `src/data/anim_flight.h/.cpp` (FlightSettings, segments, `FlightTwinForProgfx`, `FlightStart(i)`), twin
  `public/flight.js`, check `checks/flight_check.js`. A missile with a flight twin (visualeffects 2190-2199: the orbs, 181,
  503; a bench copy by its projectile row) flies an invisible carrier; the arrows (233, 245) keep the MIRV.
- **The player:** `src/core/anim_look_player.cpp/.h` (526 lines). `ReadLooks()` (line 102) reads `.look` files (non-recursive
  `LookFiles`, the exact suffix `.look`) from `<dll>\data\looks` then `<dll>\spellbench\looks`; the newest file wins per name
  within a folder, the bench's folder wins over shipped; logs `look: SKIP <file>: <why>` and `look: N spell looks loaded
  (names)`; a row in two looks logs `look: row N is in both`. `g_looks` and `g_by_row` hold them; `LookFor(row)`.
  `InstallLookPlayer()` (from `InstallAnimLayers()`, src/core/anim_layers.cpp) adds the cast listener `LookCastBroadcast`
  (the clip swap `RequestCastClip`, `LookCastScript` for the caster's parts) and the armed-smite listeners.
  The rule's one-liners: `PlaySpellLook(caster, target, row)` (returns seconds until the hit lands; the damage waits),
  `PlaySpellLookMiss`, `PlaySpellLookLeap(from, to, row, after)`, `PlaySpellLookLeapMiss`, `PlaySpellLookDarts(caster,
  targets, row)`, `SpellLookFlies(row)`, `PlaySpellLookAt(caster, x, y, z, row)`, `PlaySpellLookArmed(creature, row, armed)`.
  The rules call them from `src/core/rules_spells2024.cpp` (Magic Missile's darts at about line 897-901, Chromatic Orb's
  `OrbLookOf` at 1342 and its calls at 1419-1423, the smites' `PlaySpellLookArmed` at 3564). The look plays the hit when
  the rule runs `since_cast` after the cast began (`LookHitTiming`: `release_in = max(0, release - since_cast)`,
  `hit_in = release_in + flight`); a rule that runs late logs "the rule ran N s after the cast began".
- **Sounds with effects:** `src/data/anim_look_sound.h/.cpp` (`SoundHasEffects`, `SoundCue`, `LookCastCues`/`LookHitCues`/
  `LookLeapCues`) and `src/core/anim_sound_player.cpp` (OpenAL EFX): a `sound =` line with effects leaves the NWScript and
  plays on the sound player.
- **Row overlays (the "row server"):** `src/data/look_rows.h/.cpp` (what a looks file may change: spells presentation columns
  only; visualeffects rows 2100-2199 and progfx 910-999 only when empty; vfx_persistent 200-299) and
  `src/core/data_serving.cpp` merges `<dll>\data\looks\*.look.txt` then `<dll>\spellbench\looks\*.look.txt` after the rows
  files. **Shipped effect rows from the VFX Bench (beams 3000-3099 / progfx 616-699, sizzles) are NOT in the looks range:
  they are normal `data\rows` files**, so a piece cannot create such rows - only reference rows that already exist
  (`LookRowCheckScript` asks the game whether a row is served and logs "visualeffects row N isn't served by this install").
- **spells.2da presentation:** the `table.*` keys (`ConjAnim`, `ConjHeadVisual`, `ConjHandVisual`, `ConjGrndVisual`,
  `ConjSoundVFX`, `ConjSoundMale`, `ConjSoundFemale`, `CastAnim`, `CastHeadVisual`, `CastHandVisual`, `CastGrndVisual`,
  `CastSound`, `Proj`, `ProjModel`, `ProjType`, `ProjSpwnPoint`, `ProjSound`, `ProjOrientation`), applied through the
  overlay `spells.look.txt`; they take effect after a game restart (Save), not in Play in game.
- **The dev link:** nwn5e-tools `dev/spell_bench_link.cpp` (see 2.3), compiled into the DLL by build.bat when nwn5e-tools sits
  beside the checkout and the build isn't `public`; `tests/public_dll_check.py` keeps dev commands out of the public DLL.
- **Other lasting looks that exist outside `.look`:** `src/core/heat_look.cpp`, `low_hp_look.cpp` (the pattern #165 cites:
  check once a second, apply a duration effect tagged `nwn5e_bleed`, put it back if stripped), `stance_look.cpp`; the
  Spiritual Weapon and others. None is a spell look; the Effect phase (stage 3) joins them to the bench, it does not replace
  them.
- **Not yet in the game:** no beam in a look (only the leap's), no lasting target effect in a look, no piece reference.

## 4. Proposed design (Proposal)

### 4.1 The two things to keep apart: authored form and the game's form

The game reads `.look` and nothing else today, and Play in game ships the unsaved look as text. So the cheapest, safest
design keeps **the `.look` format as the game's one input** and makes pieces an *authoring* layer in the bench:

- **Authored form** (new): a spell file that names four pieces. This is what the owner edits and what is shipped as the
  source: `<name>.spell` (see 4.3).
- **Compiled form** (unchanged format, plus new keys in stages 2-3): the `.look` the game reads. The bench writes it every
  time it saves a spell or a piece; it is the pieces *flattened* through the existing keys.

Why this recommendation (the alternative is below): the C++ reader, the player, the fixture and the dev link keep working
untouched in stage 1; a missing or renamed piece can never reach the game (the bench refuses to compile); an old DLL still
reads the compiled looks; the "two readers in step" burden stays on the one `.look` format, which already has its fixture.
"References, not copies" holds at the spell level: editing a piece recompiles every spell that names it.

**The alternative, game-resolved references:** the `.look` carries `cast = <piece>` lines and the C++ loads
`data\pieces\<phase>\*.piece` and resolves at load. Costs: `ReadSpellLook` needs a lookup callback, every piece reader exists
twice (C++ and JS) with fixtures, Play in game must also send the pieces (or the dev link must read the bench's folder),
a missing piece is a runtime log line, an old DLL SKIPs the look. Benefit: shipped data is smaller and a piece edited by hand
in a checkout takes effect without re-running the bench. Not recommended; ask the owner only if they want pieces hand-edited
outside the bench.

### 4.2 The piece files

Format: **text, `key = value`, one file per piece**, read with the same line rules as the look (`#` comments, `name`, times
0-10 s, resrefs, `sound = ...` lines parsed by `readPartsKey`'s sound branch, flight keys by `readFlightKey`), in a new
`public/pieces.js` that reuses `look.js`'s exported helpers (export `readPartsKey`, `readSoundEffect`, `soundLine`,
`flightLines`, `isResref`, `seconds`, `number`; today they are private to the IIFE). Why text and not JSON like the presets:
the sound lines and flight keys already have one reader and one canonical writer, and the repo's other bench files are text.
Canonical writer for each (numbers with at most 3 decimals) so a piece rewrites byte for byte; a fixture per phase in
`tests/data/fixtures/` is not needed in stage 1 (the game never reads pieces) but the JS check must still round-trip them.

**Where:**
- user pieces: `build\spellbench\pieces\<phase>\<name>.piece` (phase = `cast`, `projectile`, `hit`, `effect`), beside
  `looks\` and `presets\`; written with `F.writeWhole`.
- shipped pieces: `data\pieces\<phase>\<name>.piece` in the repo (copied by build.bat to `build\data\pieces`, which the
  server reads as `SHIPPED_PIECES`, as it reads `build\data\looks`). `LookFiles` is non-recursive and looks only at
  `*.look`, so these folders are invisible to the game.
- spells: `build\spellbench\looks\<name>.spell` (authored) next to its compiled `<name>.look`; shipped `data\looks\<name>.spell`
  and `.look`. (Alternative: put the authored lines into the compiled `.look` as `#` comments - not recommended: comments are
  stripped by the writer.)
- One file per piece, one folder per phase: the phase lists the owner asked for are just `readdir`s, a name is unique per phase
  (the same name may exist in two phases), and `ship` copies exactly the files a spell names.

**Name rule:** the look's `LOOK_NAME` (`^[a-z0-9_]{1,32}$`), so the player-visible title is a separate `title =` line
(free text, 60 chars, for "Long cast with blue particles"; **player-facing text rule: the owner writes it or it is SRD; the
bench shows what the owner typed, so a title is the owner's, never generated** - no generated default titles beyond the
name). Also `phase = <cast|projectile|hit|effect>` (checked against the folder), `format = 1` (versioning, 4.6), and an
optional `note =` (the owner's words).

**Fields per phase.** Times are in the piece's own clock, **seconds from the start of its phase** (the phase's start is the
spell's job, 4.4).

- **Cast piece** (stage 1) - the generalised conjure preset plus the cast:
  `conj_clip` (recipe, `conj_clip_base` follows `table.ConjAnim`), `clip` (recipe or `(none)`), `clip_seconds` (its length, the
  piece's own), `clip_base` (castout/castpoint/...), `cast_vfx`, `cast_vfx_at`, `cast_vfx_for`, the `table.Conj*`/`table.Cast*`
  columns (the spell's own conjure/cast visuals and sounds - what a preset holds), and `sound = cast <at> <resref> ...` lines
  (at = seconds from the cast's start, as today). Recipe names are names, not copies: a Cast piece lists a recipe the Recipe
  Bench owns (4.7).
- **Hit piece** (stage 1): `hit` (the impact row), `hit_delay` (a delay after the arrival; **new**, see 4.4), `sound = hit
  <at> <resref> ...` (at counts from each hit, as `anchor hit` does today).
- **Projectile piece** (stage 2): either a **flight** (`missile`, `flight`, `flight_speed`, `flight_height`, `flight_rise`,
  `flight_fall`, `flight_speedup`, `darts_fan`, `darts_stagger`, `launch`, `sound = release ...`) or a **beam** (`beam` = a
  visualeffects B row, `beam_from = hand|chest`, `beam_for` = hold seconds 0.1-5, `beam_stagger` = seconds between beams,
  default 0.25; a beam's fade is keyed in the beam's own effect, not here). Exactly one of `missile` / `beam` is set
  (neither: "on the target", nothing flies, as `missile = 0`). `leave` = seconds after the rule runs that it leaves (today the
  look's `release`, kept >= `rule_at`).
- **Effect piece** (stage 3): `effect_vfx` (a lasting visualeffects row, D type, on the target), `effect_for` (seconds, 0 =
  as long as the rule keeps it), `effect_loop` (a looping sound resref plus the sound effects), `effect_node` if needed.
  Its rule-side meaning is the condition's / spell's, see stage 3.

Not in any piece (stay on the spell): `name`, `rows`, `rule_at`, `leap_for`/`leap_after`/`leap_beam` (Chromatic Orb's leap;
ask in stage 2 whether the leap's beam is the Projectile's), the `[row]` variants' *choice* of pieces, and any `table.*` the
spell sets that is not a Conj/Cast column (the `Proj*` columns).

### 4.3 The spell file and how a `.look` references pieces

`<name>.spell`, the same line reader, `key = value`:

```
# nwn5e spell - four pieces
name = chromatic_orb
rows = 1153 1154 1155 1156 1157 1158 1159
rule_at = 1.5
leap_for = 1
leap_after = 0.3
cast = orb_cast
projectile = orb_fire_flight
hit = orb_fire_hit
effect = none

[1155]
projectile = orb_cold_flight
hit = orb_cold_hit
leap_beam = 211
```

- A piece key's value is a piece name in that phase, or `none`. A `[row]` section may override any of the four (the variants
  Chromatic Orb needs: today `[1154]` has its own missile, hit and leap beam).
- **Compile** = `compile(spell, pieces) -> look text` in a new `public/spell.js` (runs under node and in the page), writing
  through the existing `L.writeLook` so the output is canonical. Compile rules: take the Cast piece's clip/vfx/table/sound
  keys; the Projectile piece's missile/flight/release keys; the Hit piece's `hit` and `hit` sounds (their `at` plus
  `hit_delay`); sounds concatenated in cast, release, hit order. `rule_at`, `rows`, `leap_*` from the spell. Errors: a piece
  named but missing, a phase mismatch, a piece the compiled look can't express - each a message naming spell and piece, and
  the bench **refuses to Save**.
- **Save** a spell writes both `<name>.spell` and the compiled `<name>.look` (and the overlay as today); **Save a piece**
  writes the piece, then recompiles every spell (bench folder and shipped, in memory for shipped) that names it and writes the
  compiled `.look` of each user spell; the status line says "also recompiled: a, b". A shipped spell that uses an edited
  *shipped* piece needs the owner's decision (R5).
- **Play in game** sends the compiled text of the unsaved spell: the page runs `compile` on the open spell and POSTs it to
  `/api/play` exactly as now (`lookBody` unchanged). So an unsaved piece edit plays at once.
- **Old looks:** a `.look` with no `.spell` beside it stays a "plain look": it opens and saves as today (a legacy look, shown
  in the list with a "convert to pieces" button). The game never knows the difference.

**Convert** (`convertLook(look) -> { spell, pieces }`): one function, run by a button and by a one-off script
`spell_bench/convert_looks.js`, for each look: a Cast piece from `conj_clip`, `clip*`, `cast_vfx*`, the Conj/Cast `table.*`
and the `cast` sounds; a Projectile piece from `missile`, the flight keys, `launch`, `release` and the `release` sounds
(`missile = 0` gives a "no projectile" piece named per look, or `none`); a Hit piece from `hit` and the `hit` sounds; no Effect.
Names: `<look>_cast`, `<look>_projectile`, `<look>_hit`, plus `_<row>` per `[row]` variant that differs (Chromatic Orb gives
a base trio plus a trio per differing variant, with identical pieces merged by content - **a unit check: compile(convert(look))
=== write(look)** for each look in the tests' fixtures `chromatic_orb.look` and `still_smite.look` and the owner's three
drafts; the owner's drafts are in `build\spellbench\looks`, never committed - the check reads them only when present).
A look whose parts the pieces can't express (a `table.*` not Conj/Cast/Proj; a sound with an anchor that doesn't fit) keeps the
leftover lines in the `.spell` as `extra.<key>` pass-throughs, so conversion is lossless by construction.

### 4.4 Timing: how a piece's time composes with the rule's

The rule fires at `rule_at` (the spell's: ConjTime from spells.2da, the bench's assumption; the real call is
`PlaySpellLook` at the spell's impact, and the look waits for `release`/`hit` marks from there). Today a look has absolute
`release` and `rule_at` in cast-time. The proposal keeps the compiled look absolute and makes pieces relative:

- **Cast phase** starts at 0 and lasts the Cast piece's `clip_seconds`; its sounds and VFX are at its own clock (identical to
  today's cast-relative `sound = cast` and `cast_vfx_at`).
- **Projectile phase** starts at `rule_at`; the piece's `leave` is added: `release = rule_at + leave` (keeps `release >=
  rule_at`, the reader's rule). A Chromatic Orb draft with release 1.6, rule_at 1.5 converts to leave 0.1.
- **Hit phase** starts at the arrival: `hit_in = release_in + flight` (as now); the Hit piece's `hit_delay` delays the effect
  *and* its sounds after the arrival. **`hit_delay` is new in the game** (today the hit lands at the arrival exactly, only a
  sound has its own `at`): decide whether to compile it into the sounds' and effect's `DelayCommand` (needs `LookParts` to
  carry `hit_at`, an `anim_look.cpp` change) or to not offer it in stage 1 and keep only the sound offsets. Recommendation:
  not in stage 1 (sound `at` already covers it; the effect row has its own start in the VFX Bench); add `hit_at` with stage 2
  if the owner wants it. (R2.)
- **Effect phase** starts at the arrival, like the hit.
- The spell never moves a piece; it places phases. A Cast piece longer than the row's ConjTime + CastTime triggers the
  bench's existing `castWarnings`; a Cast piece's length does not move `rule_at` (the rule's own timing is the spell's).

### 4.5 "Make my own copy"

A button on each tab, beside the piece's picker: it writes a copy of the piece under a free name (`<name>_2`, `_3`..., cut
to the name limit by the same helper idea as `shipped.js copyName` - reimplement it in `pieces.js`, do not require
vfx_bench from spell_bench) in the user folder, points the open spell's phase (or just the open `[row]` variant) at the copy,
and recompiles that spell only. Editing the copy changes that spell only. It is the only way to "edit" a shipped piece:
a shipped piece opens read-only with "Make my own copy" and "Save over" disabled (R5).

### 4.6 Versioning and missing / renamed pieces

- `format = 1` in every piece and spell; a reader that sees a higher format says so and refuses (a clear "made by a newer
  bench").
- **Rename** a piece = write the new name, rewrite every spell that names the old one, delete the old (one operation in
  `server.js`; the spells listed in the confirmation). A piece rename in a shipped folder is a commit-time operation, by hand.
- **Missing piece** when opening a spell: the spell opens with the phase shown as "missing: <name>" (red), Save is refused
  until a piece is chosen or `none`; the compiled `.look` on disk is left as it was (the game keeps playing the last good
  look). **Delete** a piece that spells use: refused, listing them.
- The bench's `/api/state` gains `pieces: { cast: [{name,title,source,usedBy}], ... }` and `skipped` for pieces that don't read.

### 4.7 Shipping bundles the pieces

`ship.js <name> --ee <checkout>` gains: read the spell's pieces (user then shipped), copy those that are user pieces into
`data\pieces\<phase>\`, copy `<name>.spell` and the compiled `<name>.look` into `data\looks\`, delete the bench drafts of the
spell **and of the pieces it took** (as it deletes the look draft: a leftover user piece would shadow the shipped one), and keep
`C.takeRows` for effect copies (extend `rowsOf` to read the compiled look, which it already does). A name clash (a user piece
named like a shipped one in the same phase) is refused with a `copyName` suggestion - the same policy as #185's Save over a
shipped name. A piece shared by two spells ships once. The recipe a Cast piece names must be shipped too: `ship.js` checks the
recipe exists in the checkout's `data\anims` (the Recipe Bench ships recipes; if not shipped, ship fails with the name).

### 4.8 Where C++ must change and where only the bench does

- **Stage 1: only the bench** (nwn5e-tools: `public/pieces.js`, `public/spell.js`, `server.js`, `folders.js`, `ship.js`,
  `editor.js`, `app.js`, `index.html`, `style.css`, checks). **No change in `anim_look.cpp`, the player or the dev link.**
  The compiled output uses only keys the C++ already reads.
- **Stage 2:** C++ changes: `LookParts` gets the beam keys (`beam`, `beam_for`, `beam_from`, and the stagger), `ReadPartsKey`
  parses them (and `WriteSpellLook` writes them, only when set), `LookCastScript`/`ArrivalScript` or a new script builder fires
  `EffectBeam(beam, caster, BODY_NODE_HAND|CHEST)` as DURATION_TYPE_TEMPORARY for `beam_for`, with `miss` as the third
  argument when the attack misses, and `PlaySpellLookDarts`-style staggering for several; `look.js` mirrors them; the fixture
  gains a beam look (a second fixture `beam_look.look`, so `chromatic_orb.look` stays a stable anchor); and the player's
  `LookFlies` / timing treat a beam as "arrives at the release".
- **Stage 3:** C++: the Effect (a lasting effect with a loop sound) - at minimum a new `effect_vfx`/`effect_for` pair on
  `LookParts` and a play call on the rule side, a persistent-effect tag and refresh like `low_hp_look.cpp` for the condition
  case. Bench: the Effect tab and preview.
- **Keeping the readers in step:** every new key lands in `anim_look.cpp`, `look.js`, the fixture file and **both** tests
  (`tests/data/anim_look_test.cpp`, `checks/look_check.js`) in the same commit, as piece 1 did. The pieces' own format is
  JS-only (the bench), so it needs only its own check (`checks/pieces_check.js`: round trip, refusals, compile/convert).

## 5. The staged build plan

Work in nwn5e-tools (its own repo, branch flow as its own `git log` shows) for the bench and in an nwn5e-ee worktree for
C++, fixtures, tests and shipped data. nwn5e-tools commits are named in the issue comment as the earlier stages did
("nwn5e-tools d0015a7, ...").

### Stage 1 - the piece format, the library, Cast and Hit, the look as four picks

Owner-visible result: the bench shows a spell as a strip of four picks. Cast and Hit are real; Projectile shows today's
Attack card (still a plain `missile`/`flight`, not yet a saved piece) and Effect shows "coming".

Tasks:
1. **Export the helpers** from `look.js` (readPartsKey, soundLine, flightLines, readSoundEffect, number, seconds, isResref,
   CONJURE_COLUMNS); no behaviour change; `look_check.js` still green.
2. **`public/pieces.js`**: `readPiece(text, phase)`, `writePiece(piece)`, a validator, `copyName`. **`public/spell.js`**:
   `readSpell`, `writeSpell`, `compile(spell, lookup)`, `convertLook(look)`. Node + page, as `look.js`.
3. **`server.js`**: constants `PIECES = build\spellbench\pieces`, `SHIPPED_PIECES = build\data\pieces`; `GET /api/pieces`
   (all phases, with `usedBy`), `GET /api/piece?phase=&name=`, `POST /api/piece` (write, then recompile dependents),
   `POST /api/piece-copy`, `POST /api/piece-rename`, `DELETE`-like `POST /api/piece-delete` (refuses when used);
   `POST /api/spell` (writes `.spell` + compiled `.look` + overlay). Add `pieces.js`, `spell.js` to `FILES` and to `CODE`
   (stale guard). Origin check `fromPage` on every write.
4. **`folders.js`**: `readPieces(folder)`, and make `readFolder` ignore `.spell` (it filters `\.look$` already). `writeOverlay`
   unchanged.
5. **The page** (`index.html`, `editor.js`, `app.js`): a strip at the top of the card panel with four tabs, Cast, Projectile,
   Hit, Effect; each tab: the piece picker (a dropdown with `title` and name, shipped marked, the picker.js filter), **New**,
   **Save piece**, **Make my own copy**, **Rename**, **Delete**, and under it the *existing* cards for that phase (Cast tab:
   cards 1 Animation + 2 Cast VFX + the cast sounds; Hit tab: card 5 Hit VFX + the hit sounds). The Projectile tab in stage 1
   keeps card 3 Attack and the Target card 4 as they are. Card 6 Sounds splits by anchor into the three phase tabs. The
   cards edit the *piece* in memory; the spell's compiled look updates live (`compile`) so `computeFrame` and the timeline
   work unchanged (`S.look` stays the compiled look). Timeline lanes stay five (no change).
6. **Conversion:** `convertLook` and the "Convert to pieces" button; `spell_bench/convert_looks.js` for a batch; convert the
   owner's three drafts on the owner's go-ahead (the originals saved as `<name>.look.orig`? Not necessary: the `.spell` and
   compiled `.look` replace them and compile(convert(x)) === x is checked).
7. **`ship.js`** per 4.7; **`checks/pieces_check.js`** (new; round trips, refusals, compile, convert on the two fixtures,
   rename and delete rules, a missing piece refused, ship into a temp checkout); add cases to `server_check.js` (the new
   endpoints), `browser_check.mjs` / `browser_steps.mjs` (open a spell, pick a piece, Make my own copy, Save, see the
   status); add `look_check.js` assertions that compiled output equals a look's writer.
8. **Add the Spell Bench's checks to `scripts/check_all.py`** (its lane list); document in `spell_bench/README.md` a "Pieces"
   section and in docs/TOOLS-PLAN.md a stage-1 "Built" paragraph (not before it is built).
9. **Sample pieces for the owner's examples** (made by hand in the bench, not generated text): only if the owner gives the
   wording; otherwise convert Chromatic Orb and let the owner name pieces.

Tests / checks to run before "built": `node spell_bench/checks/run.js`, `node spell_bench/checks/browser_check.mjs`,
`test.bat` (C++ untouched, but run it), a mutation check of each new piece rule (the missing-piece refusal, the clash refusal,
the delete-while-used refusal, compile's phase mapping): mutate only the new code, recompile only the mutated file, never
test.bat per break.

Owner's test rows (each self-contained, bench only, "the bench at nwn5e-tools <hash>", no game needed unless noted; use ids
like SP1-1; add them with `python -I scripts/tests_board.py add`):
- SP1-1 *Setup:* `spell_bench.bat`, pick look chromatic_orb (it is converted: a banner says so). *Do:* open Cast, Projectile,
  Hit tabs. *Expect:* each shows a named piece; the timeline is the same as before the conversion.
- SP1-2 *Setup:* the bench, a converted look. *Do:* in Hit pick another hit, Save piece, open a second spell that uses the
  same Hit piece. *Expect:* the second spell's hit changed too.
- SP1-3 *Setup:* the same. *Do:* in Hit press Make my own copy, change its effect, Save. *Expect:* the first spell changed, the
  second did not.
- SP1-4 *Setup:* the bench and the game (`!test anims` profile for a ranged caster - confirm the profile with the owner; the
  bench's own link needs a development build and a character in play). *Do:* Play in game on a converted Chromatic Orb.
  *Expect:* the same orb, hit and sounds as the unconverted look (the compiled text equals the old text).
- SP1-5 *Setup:* the bench. *Do:* rename a piece used by two spells. *Expect:* both spells follow; Delete a used piece is refused
  naming them.
- SP1-6 *Setup:* the bench with a checkout. *Do:* `node spell_bench/ship.js <name> --ee <checkout>`. *Expect:* its pieces
  appear in `data\pieces\...`, its drafts are gone, the bench still opens the spell from shipped.

**Ask the owner at the end of stage 1** (info first, with a recommendation each): (1) the effects the pickers can't reach
(R1: saved VFX Bench effects have no rows - build "saved effects get rows" first, or only game/shipped effects for now);
(2) `hit_delay` (R2); (3) whether the Projectile tab should already list today's flights as saved pieces (it will in stage
2); (4) piece titles: the owner's words only; (5) which of the owner's three drafts to convert now.

### Stage 2 - Projectile: flights as pieces, and the beam attack (#186 part b)

Tasks:
1. **Flights as pieces:** the Projectile tab's piece holds `missile`, the flight keys, `launch`, `leave`, `sound = release`;
   `convertLook` already produces them (stage 1 task 6) - now the tab edits them (card 3's controls move into the tab).
2. **Beam keys, C++ and JS together:** `beam = <row>`, `beam_for` (0.1-5 s; 0 or unset = default 1), `beam_from = hand|chest`,
   `beam_stagger` (0-0.5 s, default 0.25 when several), allowed in `[row]` sections. `anim_look.h` (LookParts), `anim_look.cpp`
   (`ReadPartsKey`, `WriteSpellLook`, a `LookBeamScript`), `look.js` (`readPartsKey`, `writeLook`, variants comparison like
   `flightLines`), fixture `tests/data/fixtures/beam_look.look`, `tests/data/anim_look_test.cpp` and `checks/look_check.js`.
   `LookRowCheckScript` is called for the beam row (it must be a served type B row).
3. **The player:** `src/core/anim_look_player.cpp` - at the release apply `EffectBeam(beam, caster, BODY_NODE_HAND|CHEST,
   miss)` as `DURATION_TYPE_TEMPORARY` for `beam_for` on the target (the leap already does this: `LeapScript`, `EffectBeam(...,
   BODY_NODE_CHEST)`); the hit lands at the release (nothing flies: `LookFlies` stays false for a beam, so the rule's damage
   waits `hit_in` = `release_in`); several beams staggered by `beam_stagger`, **each with its own hit or miss** (the rule asks
   per attack: add `PlaySpellLookBeams(caster, targets_and_hits, row)` modelled on `PlaySpellLookDarts`, the arrivals vector
   per beam; confirm with the owner how Eldritch Blast's rule calls it - the spell is not built yet); a miss sets EffectBeam's
   `bMissEffect` (the engine picks the point, `CalculateSpellRangedMissTarget`, TOOLS-PLAN "Beam effects" section 1) and plays
   no hit effect.
4. **Bench:** the Projectile tab's "Beam" next to "Missile": a picker over `catalog.beams` (it already lists the game's and
   nwn5e's B rows with their models and sounds); the stage draws the beam hand-to-target with the VFX Bench's sim
   (`/lib/vfx_sim.js`) for `beam_for`, then the hit; the scene's darts count gives the number of beams; the timeline's Attack
   lane shows the beam bars staggered. **A beam's fade is keyed in the beam's own effect (VFX Bench)**, not in the look.
5. **Play in game** passes through unchanged (the compiled text).
6. Docs (README, TOOLS-PLAN built paragraph), `check_all.py`, mutation check of the beam keys.

Prerequisites to verify before building (**Not verified**): the proof `!beamproof` was built on branch `beamspike`, not
installed and not merged; the VFX Bench's B type and the writer's `reattachable 1` (#186 part a1-a4) - check
`git log --all --oneline -- vfx_bench/public/beam.js` in nwn5e-tools: `ship_beam.js` and `vfx_bench/public/beam.js` exist, so
part (a) appears built, but read TOOLS-PLAN "Beam effects" for the proof's results and whether #186 was accepted. A beam
piece cannot be tested in game without a served B row (a shipped beam from `ship_beam.js`, or the game's: rows 73, 210-216,
307-313, 444, 447, 482-485).

Owner's test rows: SP2-1 a flight piece edited in the bench (the orb flies the new path in game); SP2-2 a beam piece with the
game's lightning beam row (`!test cantripwizard`-style profile - confirm), one beam, a hit; SP2-3 three beams 0.25 s apart,
two hits and a miss (the miss goes past the target, no hit effect); SP2-4 the hold time (1 s vs 3 s); SP2-5 Chromatic Orb
unchanged after the C++ change.

**Ask at the end of stage 2:** the beam's far-end glow (TOOLS-PLAN beam question 1), whether the leap's `leap_beam` becomes a
Projectile piece too, the default hold and stagger, the Eldritch Blast rule call shape (that spell waits for the Warlock).

### Stage 3 - Effect, tied to the condition looks (#165)

Tasks:
1. **Decide with the owner first (info first, recommendation given):** what the Effect is *for* a spell vs a condition. #165's
   condition looks (Poisoned's green) are tied to a *condition*, not a spell; the issue's four parts: (1) saved VFX Bench
   effects get visualeffects rows in a bench range served at the game's start (the way `src/data/look_rows.h` serves
   vfx_persistent 200-299; here a new `kLook...` range and `look_rows.cpp` validation); (2) a condition-look hook in the style
   of `low_hp_look.cpp` (once a second, a duration effect tagged, put back if stripped, nothing on the dead); (3) the VFX Bench
   previews a lasting look on a doll and can name an effect as a condition's look; (4) Poisoned's green look.
   Recommendation: stage 3 builds #165 part 1 (rows for saved effects) as its first task, because it also unblocks R1; the
   Effect piece then names such a row.
2. **The Effect piece** (`effect_vfx`, `effect_for`, `effect_loop` + sound effects) and its compiled keys in the look
   (`effect = <row>`, `effect_for`, `effect_loop`), C++ in `anim_look.h/.cpp` (key parse, write, fixture, tests, JS twin) and
   `anim_look_player.cpp` (a play call at the arrival on the target: an `EffectVisualEffect` duration effect plus the looping
   sound through `anim_sound_player.cpp`; the loop's sound needs a **stop** when the effect ends - the sound player has no
   loop today: **Not verified**, read `anim_sound_player.cpp` for a looping source and its removal; the VFX rows' own
   `SoundDuration` loop (how a beam's loop sound plays, "the looping sound, optional") is the cheap alternative: the loop
   belongs to the *row*, so an Effect piece could just name a row and copy the row with another sound by `effect_copies.js`).
3. **The bench's Effect tab:** a lasting effect on the target, previewed on the stage as the VFX Bench's Stays (D) loop;
   the sound loops. The rule (spell) decides when it ends (its duration) - the look asks the rule for the lifetime, or the
   piece's `effect_for` is a cap.
4. **A condition names a piece:** the #165 hook reads the Effect piece by name through a compiled data file the game reads
   (here the game *does* need the data: pick one - a compiled `condition_looks.txt` served from `data\looks`, written by the
   bench, which keeps the C++ out of the piece format).
5. Tests: unit tests for the new keys and the hook; a launch check (engine change); the owner's rows (a lasting effect on a
   target, the loop sound, removal when the condition ends, none on a dead creature).

**Ask at the end of stage 3:** which conditions beyond Poisoned; the effect's lifetime source (rule or piece).

## 6. Conventions the next session must follow

From CLAUDE.md and what the repo's tooling does. **Verified** unless marked.

- **Branches and commits.** Work in a worktree off `main`: `git worktree add .claude/worktrees/<n> -b <n> main` (in the
  checkout; an edit in the main checkout is refused by the guard while background work is running - the owner's memory
  note: branch from LOCAL main; fast-forward main before building). One git command per Bash call. Commit with `git commit
  --only <your paths>` (a new file needs `git add <it>` first), the message from `-F -` ending with a blank line and the
  `Claude-Session:` line given in your system reminder; commits name the issue (`feat: ... (#189)`). Never `git add -A`.
  Fast-forward main after review; **the owner pushes**. nwn5e-tools is its own repository with the same one-command rule.
- **Never auto-advance:** finishing a stage is not permission for the next one; ask the owner (info first, a recommendation
  each, no pop-up).
- **Builds.** `build.bat` with `NWN5E_TOOLS=<nwn5e-tools>` (the dev layer and the derived models need it; `build.bat public`
  leaves the dev layer out). **One reused scratch build folder** for non-installing builds (`NWN5E_OUT=<it>`; never a folder
  per version - 420 of them filled C: on 2026-11-23); never build into `build\` while `nwmain.exe` runs. **Check for the game
  yourself** (`tasklist | grep -i nwmain`) before an install and again right before the copy; install only when it is closed;
  after a launch check close the game completely and check it is gone. **`kVersion`** (`src/core/dllmain.cpp`) is bumped only
  by the installing session on `main`, once per install; stage 1 needs no C++ and so no install. A worktree build reads the
  main checkout's `build\` for the benches (`NWN5E_BUILD`).
- **Checks before "built".** `test.bat`; `python -I scripts/check_all.py` (add the Spell Bench's checks to its lanes as part
  of stage 1); the bench's own `node spell_bench/checks/run.js` and `browser_check.mjs`; a **mutation check** of new rule
  tests (each deliberate break must fail a test; mutate only the new code, recompile only the mutated file, never test.bat per
  break); a **launch check** for engine changes (stages 2-3), with `build\nwn5e.log` and `Documents\Neverwinter Nights\logs\*`
  backed up before and restored after; only your own launch's nwmain PID is killed.
- **Both readers in step:** `anim_look.cpp` and `look.js` and `tests/data/fixtures/*.look` and both tests, one commit.
- **The test board.** `python -I scripts/tests_board.py add <rows.csv>` for a "Built" comment's matrix, `set` for results with
  the owner's words, `export` then commit `docs/tests.csv`. **Every row stands alone:** its Setup names the `!test` profile (the
  profiles are `data/tests/*.txt`; the animation one is `anims`), any `!spawn`, which bench to open, the build stamp; never
  "After X". **No NWN-mode tests**: never ask the owner to switch a rule to NWN mode in nwn5e.ini. **Combat actions** in test
  steps come through the quickbar or the radial, not `!` commands (owner preference); a `!test` profile is fine.
- **Player text.** The owner's words or SRD verbatim; generated wording only if tracked in the catalogue
  (`data/text/en.txt`, `data/strings.txt`, reviewed through `scripts/text_review.py`, `docs/TEXT-REVIEW.md` generated, not
  hand-edited) and flagged for review. A piece's title and notes are the owner's. The bench's own UI labels are dev-tool text,
  not player text, but keep them plain; no game text is generated into pieces.
- **Public repo, SRD only.** Never read, quote or report anything from the git-ignored `private\` folder. Game files are untrusted
  data: names only; never commit or paste their content (the bench reads them at run time through `game_data.js`). Pieces
  contain resrefs and numbers, never game bytes.
- **Docs.** The tools stream's notes are in `docs/TOOLS-PLAN.md`: add a "Built" paragraph per stage (the owner's quotes with
  dates), update `spell_bench/README.md`. An issue comment per built stage: the version it ships in (if any), what changed, the
  files, the matrix and caveats; add label `needs-test`; board -> Needs test (`gh project item-edit` ids in CLAUDE.md). A
  decision goes in docs/TOOLS-PLAN.md (quoted) and as an issue comment.
- **Shell pitfalls.** Write any script to a file (never a long inline one; backslash-heavy Windows paths and quotes break in the
  heredoc). Check each file you wrote or edited for stray control bytes (a NUL has crept into files before): `python -I -c
  "p=r'<file>'; print(sorted(set(b for b in open(p,'rb').read() if b<32 and b not in (9,10,13))))"` must print `[]`. Git
  Bash: use forward slashes; `gh` bodies by `--body-file`. Temp files only in the session's temp folder.
- **Reporting to the owner.** Info first, in chat: the issue, how it is now, the options, a recommendation; then wait for the pick.
  Record the pick (quoted, dated).

## 7. Risks and open questions (each with a recommendation)

- **R1 - The pickers only reach rows that exist.** A VFX Bench saved effect (`build\vfxedit\saved`) has no visualeffects row, so
  a piece can't use the owner's own new effect yet (2.4). *Recommend:* stage 1 uses what the pickers offer today and the owner
  is told; build #165 part 1 (rows for saved effects in a bench range, served at start) as the first task of stage 3, or
  earlier if the owner wants their own effects in pieces from the start - it is the single biggest dependency, ask first.
- **R2 - A hit's own delay is not in the game.** Today a hit lands at the arrival; only sounds have an offset. *Recommend:* do
  not offer `hit_delay` in stage 1; revisit with the owner after seeing the Hit tab.
- **R3 - How a piece's time composes with the rule's release.** `rule_at` and `release` are absolute and the reader requires
  `release >= rule_at`. *Recommend:* 4.4 (Cast from 0; Projectile at `rule_at + leave`; Hit and Effect at the arrival); the
  Cast piece's length never moves `rule_at`; warn (existing `castWarnings`) when a piece overruns the row's cast time.
- **R4 - Previewing four phases together.** The preview needs all four pieces at once and the timeline lanes are by kind, not by
  phase. *Recommend:* keep the five lanes (they are the preview of the compiled look) and add phase colouring/labels to the
  bars; do not rebuild the timeline.
- **R5 - Shipped pieces are read-only; editing one changes shipped spells.** *Recommend:* a shipped piece opens read-only
  ("Make my own copy" is the edit path); a checkout edit of a shipped piece is a commit-time act by hand or a `ship.js --update`
  and the compiled looks that name it are recompiled by `ship.js` in the same commit (a check, `checks/pieces_check.js`, reads
  the checkout and fails when a shipped `.look` differs from `compile(.spell, pieces)`).
- **R6 - Per-variant looks (Chromatic Orb's damage types).** The variants differ in missile, hit and leap beam (and sounds).
  *Recommend:* a `[row]` in the spell may name its own pieces (4.3); the converter makes variant pieces only where they differ
  and merges identical ones by content.
- **R7 - Pieces that need game data not in the repo.** The shipped pieces name rows and sounds only; the *rows* (visualeffects
  from the game's own tables) exist only on a machine with the game. *Recommend:* the checks that read the game skip when it is
  absent (as `game_data_check.js` does); pieces store numbers and resrefs, never game bytes; never commit anything the bench
  exports from the game.
- **R8 - The Animation lane depends on the Recipe Bench.** A Cast piece names a recipe; recipes live in `build\animedit\recipes`
  (the owner's) over `data\anims` (shipped). A recipe not shipped makes a shipped piece unplayable elsewhere. *Recommend:*
  `ship.js` fails when a piece's recipe isn't in the checkout's `data\anims` (4.7); the bench marks a recipe not in this
  build as "(not in this build)" as it does today (`recipeOptions`).
- **R9 - Name clashes between user and shipped pieces.** Same phase, same name. *Recommend:* the #185 policy: the user piece
  wins in the bench list (as a bench look wins over a shipped one by name today in `/api/look`), the list shows both with a
  "shipped" tag, Save over a shipped name is refused and offers a copy name; `ship.js` refuses a clash with a different
  content.
- **R10 - Migrating the existing looks.** Three drafts of the owner's (`chromatic_orb`, `invisibility`, `magic_missile`) plus
  the fixtures. *Recommend:* convert on a button, keep the compiled `.look` identical (checked), do it on the owner's go, and
  keep a backup copy of `build\spellbench\looks` before the first batch (it is the owner's work and not in git).
- **R11 - The stale-server guard.** The server refuses every API call when any file in `CODE` is newer than its start; add the
  new modules to `CODE`, and remember to restart the bench after editing. A developer test through `browser_check.mjs` starts
  its own server.
- **R12 - Compile-on-save drift.** Two files per spell (the authored `.spell` and the compiled `.look`) can diverge if one is
  edited by hand. *Recommend:* the bench always rewrites the `.look` from the `.spell` at open when they differ and says so
  ("the look file didn't match its pieces; rewritten"), and the pieces check enforces it in the checkout.
- **R13 - A shared recipe, sound or effect row changed under a piece.** Pieces reference by name/row/resref like looks do
  today; a recipe renamed in the Recipe Bench breaks both. Not new; the bench already shows "(not in this build)".
- **R14 - The leap and the rest of "the Target card".** Chromatic Orb's leap (`leap_for`, `leap_after`, `leap_beam`) is a rule
  behaviour, not a phase. *Recommend:* leave it on the spell until stage 2; then ask whether the leap's beam is a Projectile
  piece.
- **R15 - Two places write the overlay.** `spells.look.txt` comes from the compiled looks as now; no change, but note that
  `table.*` keys in the Cast piece become the spell's through the compile (the conj/cast columns), and a Cast piece change
  needs a game restart to show in game (spells.2da), not Play in game.

## 8. Reading list and first hour

### The reading list, in order

1. `CLAUDE.md` (all of it; "An issue's life", "The test board", "Two sessions", "Rules that always hold").
2. `gh issue view 189 --repo BrunoTCarreiro/nwn5e-ee --comments` (and #186, #165 for stage 2/3).
3. `docs/TOOLS-PLAN.md`: "A spell as four reusable phase pieces (2026-11-27, #189)" (last section), "Spell & Attack Bench - piece 1"
   and "piece 2a: flight paths" (about line 1500), "Beam effects (2026-11-24, #186; research spike)" (about line 3481;
   its sections 4-5, the questions and the last paragraph "Decided, not built"), and "Save over a shipped name" (about line 220).
4. `nwn5e-tools/spell_bench/README.md`, then `public/look.js` whole, then `server.js`, `folders.js`, `ship.js`, `effect_copies.js`.
5. `src/data/anim_look.h` then `anim_look.cpp` (`ReadPartsKey`, `ReadSpellLook`, `WriteSpellLook`, the script builders), and
   `tests/data/anim_look_test.cpp` with the fixtures `tests/data/fixtures/chromatic_orb.look`, `still_smite.look`.
6. `src/core/anim_look_player.h`, `anim_look_player.cpp` (`ReadLooks`, `LookFor`, the Play* functions).
7. `public/app.js` (`state`, `openLook`, `computeFrame`, `loadClips`) and `public/editor.js` (`renderCards`, `edited`, presets,
   Save / Play) - these are what stage 1 changes most.
8. `docs/superpowers/specs/2026-11-10-spell-attack-bench-design.md` and `2026-11-10-spell-bench-flight-paths-design.md`
   (the original design, the flights).
9. `nwn5e-tools/dev/spell_bench_link.cpp` (how Play in game runs a look) and `src/data/look_rows.h` (the row ranges).
10. Precedents for shipping: `vfx_bench/shipped.js`, `ship_beam.js`, `ship_sound.js`; `tools/data/heat/README.md` and `build.js`.
11. `scripts/check_all.py` (its docstring), `docs/TEXT-REVIEW.md` (the player-text rule), `data/tests/anims.txt` (the animation
    test profile).

### First-hour checklist

1. Read the list above up to item 6. Do not start coding yet.
2. `git -C <checkout> status` and `git worktree list` (a `pieces` worktree already existed at the time of writing: see
   whether it is yours or a stale one before making another; check that `main` is current locally).
3. `tasklist | grep -i nwmain` - know whether the game runs (no installs while it does).
4. In nwn5e-tools: `node spell_bench/checks/run.js` and `node spell_bench/checks/browser_check.mjs` - note the baseline
   (what is green, what is skipped without the game). In nwn5e-ee: `test.bat` baseline.
5. Start the bench (`spell_bench.bat`), open chromatic_orb, step through the five lanes and the six cards, Save and Play in
   game once if the game is available (the owner's session decides), so you know what "unchanged" looks like.
6. Run a sanity script (a file, not inline) that reads each of `build\spellbench\looks\*.look` with `look.js` and writes it back:
   it must be byte-identical (it is the base of the conversion check).
7. Back up `build\spellbench\looks` and `presets` (the owner's work is not in git) before any conversion code runs on it.
8. Write the stage-1 piece/compile code test-first (`checks/pieces_check.js`), the file formats of 4.2-4.3, before the page.
9. Ask the owner the stage-1 question that blocks you (R1: the effects the pickers can reach) info-first with the recommendation
   before the Effect/own-effects design is touched.
10. Open the issue board item (#189) as In progress; comment as each stage is built; keep the next stage unstarted until told.
