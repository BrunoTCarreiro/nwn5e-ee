# nwn5e Bench - the benches behind one hub (#190)

2026-11-28. Issue #190. The tools live in nwn5e-tools; this design and the decisions live here (docs/TOOLS-PLAN.md,
"One bench").

## Intent and why

The owner, 2026-11-28, after the Spell & Attack Bench's piece tests: "everything passes for the bench tests, but the UX
is a bit cumbersome. eventually we should think of merging all the benches into one nwn 5.5e conversion bench with a
common entry point and communication between the different sub areas to streamline the experience". Asked what was
cumbersome: "there wasn't a clear path and options to do what each bench was supposed to do, options are scattered all
over the place without much of a hierarchical organization, unlcear labels."

So the work has two halves, and the second matters as much as the first:
1. **One place:** one start file, one page, an area per bench, and work carried between areas instead of by hand
   (restarting consoles, finding the thing again, console commands).
2. **A clear path in each bench:** what the bench is for, the steps to its product in order, each step's options
   grouped under it (the essentials first, the rest folded away), and plain labels that mean one thing everywhere.

## What exists today

Seven local tools in nwn5e-tools, each its own `.bat`, server and browser tab (the recon of 2026-11-28):

| Tool | Port | Makes | Shares `common/` | Game link |
|---|---|---|---|---|
| Spell & Attack Bench (`spell_bench`) | 8768 | a spell's look (`build\spellbench\looks`, pieces) | frame, history, timeline | yes |
| VFX Bench (`vfx_bench`, + Composer) | 8766 | effects (`build\vfxedit\saved`), areas, composed meshes | frame, history, timeline | yes |
| Texture Import (`texture_import`) | 8770 | game-ready TGAs in the game's `ovr` | none | no |
| Mocap Bench (`mocap_bench`, on hold) | 8767 | recipes from motion capture | frame only | no |
| Recipe Bench (`recipe_bench`, on hold) | 8765 | animation recipes | none | no |
| test runner (Python) | 8770 (clashes with Texture Import) | - | - | - |
| text review (Python) | 8771 | - | - | - |

- Every Node server binds 127.0.0.1, answers 403 unless the Host is its own `127.0.0.1:<port>`, takes writes only from
  its own Origin, and its pages fetch absolute `/api/...` paths. No CORS, frame or CSP headers. A server whose port is
  taken opens the browser at the copy already running and exits. A server whose code changed since it started answers
  409 to every call but `/api/state` until it is restarted.
- **The game link** (Spell and VFX only): the page polls `/api/game` every 2 s; the game (a development build, a
  character in play) writes `bench\alive.txt` every 2 s and answers request files (`spellbench\bench\request.look`,
  `vfxedit\bench\request.vfx`) through `status.txt`.
- **Between benches today:** Texture Import writes into the game's `ovr`, which the VFX Bench lists. Recipes appear in the
  Spell Bench after a page reload. An effect saved in the VFX Bench has **no visualeffects row**, so the Spell Bench
  can't pick it: a beam needs `ship_beam.js`, `build.bat` and two restarts; other effects need Claude.
- **Console-only steps:** `spell_bench\ship.js`, `convert_looks.js`; `vfx_bench\ship_beam.js`, `ship_area.js`,
  `ship_sound.js`; nwn5e-ee's `build.bat`; restarting a bench after its code changed.
- **The pages** (the recon's inventory): the Spell & Attack Bench sets one thing in two far places (the leap's count in
  the scene, its timing on the Projectile tab; times in cards and on the timeline), puts a piece's management (New, Save
  piece, Make my own copy, Rename, Delete) above what the piece is, and names one word two ways ("Target" is the chosen
  creature and the leap). The VFX Bench's bar mixes file actions, the effect's settings and game actions, "Open" toggles
  a drawer, "Yours" names three lists, "beat" and "emitter" are one thing. Starting something new is "New", "New
  effect", "New project", "Start", "Create", "Make it" or "+ a new look for a spell..." depending on the bench.

## Goals

- One start file (`nwn5e_bench.bat`) and one page (`http://127.0.0.1:8760/`), "nwn5e Bench".
- An area per bench - Spell & Attack, VFX, Texture Import, Mocap, Recipe - in the order the work flows; the test runner
  and the text review as links on the home page.
- Hand-offs: "Edit in VFX Bench" from a Spell Bench card and back with the result picked; one game connection for every
  area (one status, Play in game / Stop in one place); the console steps as buttons.
- In stage 1, a clear path, a hierarchy and plain labels for the Spell & Attack Bench (the one the owner just used) and
  Texture Import, and the path shown for every area.

## Non-goals (stage 1)

- Rewriting the benches into one app, or moving their insides together (shared components come piece by piece later).
- Restructuring the VFX Bench's page (stage 2: it is 31,000 lines and needs its own design pass), or the Mocap and Recipe
  benches (on hold).
- Changing what any bench makes: file formats, the game's behaviour, the looks.
- Shipping effects other than beams and areas from a button (that stays Claude's, as now).

## Anti-goals (what would make it a failure even if it works)

- A hub that is one more layer of clutter: another bar of buttons on top of each bench's own bar.
- A bench that no longer runs on its own `.bat` (every old start file keeps working, unchanged in what it does).
- A button that can overwrite the owner's work, build while the game runs, or run anything but the listed steps.
- The same idea named two ways in what a stage changes: the glossary (section 7) reaches every bench stage by stage,
  and what a stage renames it renames in every bench it touches.
- Losing a bench's saved layout or open document (each keeps its port, so its browser storage stays).

## Constraints

- Node 18+, no dependencies, 127.0.0.1 only; Windows (cmd, `tasklist`).
- Each bench's host and origin checks stay as they are.
- nwn5e-ee is a public repo: no game files, logs or saves committed.
- Never build into `build\` while `nwmain.exe` runs.
- The owner's data in `build\` is never overwritten without asking.
- Every behaviour has a check (each bench's `checks/`), in `scripts/check_all.py`.

## Approaches

1. **A hub of frames (picked by the owner: "1A").** The hub page shows each bench's own page in a frame at its own
   origin, and talks to it by `postMessage` through a small shared script each bench loads. The benches run as now, so
   nothing they do breaks, and they can be reorganised one at a time.
2. **A hub that proxies every bench under one port.** One origin is neater for the browser, but every bench's Host and
   Origin checks and absolute paths (`/api`, `/common`, `/lib`) would have to be rewritten, and each bench's saved
   layout (its origin's storage) would be lost. Dropped: high churn for no gain the owner sees.
3. **One app (the owner's "B").** Dropped by the owner: at this size it would stop other tool work for a long time and
   risk what is tested.

## The design

### 1. Starting it

- `nwn5e_bench.bat` (nwn5e-tools root) runs `node hub\server.js` with the usual options (`--build`, `--game`, `--ee`,
  `--port 8760`, `--no-open`) and opens the browser at the hub.
- The hub server starts each Node bench as a child on its usual port with `--no-open` and the same `--build`/`--game`.
  A bench already running on its port (started by its own `.bat`) is used as it is. Closing the hub's console stops the
  children it started, not the others.
- The Python tools start only when their link is clicked: the text review on 8771, the test runner on **8772** (8770 is
  Texture Import's). If Python (or the test runner's openpyxl) is missing, the link says so instead of failing.
- **Restart the benches** (a button): stops and starts the children - what "close any open Spell Bench console, start
  spell_bench.bat" asks today - and is offered by itself when a bench answers 409 (its code changed).

### 2. The page

```
+---------------------------------------------------------------------------------------------------------+
| nwn5e Bench | Spells & attacks: 1 Cast  2 Projectile  3 Hit  4 Lasting effect  5 Try it |  * Game: ready  [> Play in game] [ Stop ] |
+-------------+-------------------------------------------------------------------------------------------+
| MAKE        |                                                                                           |
|  Textures   |                                                                                           |
|  Effects    |                the area: the bench's own page, in a frame                                 |
|  Animations |                                                                                           |
|   Recipes   |                                                                                           |
|   Mocap     |                                                                                           |
|  Spells &   |                                                                                           |
|   attacks   |                                                                                           |
| CHECK       |                                                                                           |
|  Tests  ->  |                                                                                           |
|  Text   ->  |                                                                                           |
| Jobs (1)    |                                                                                           |
+-------------+-------------------------------------------------------------------------------------------+
```

- **The rail** lists the areas in the order the work flows (a texture goes into an effect, an effect and an animation
  into a spell), grouped Make / Check. A dot beside an area means it has unsaved work (the bench says so through the
  link). The rail folds to icons.
- **Home** (the hub's first page, and the title's link): "What do you want to make?" - a card per area: what it makes,
  where it goes, and its path in a line. The two Python tools sit under "Check".
- **The area header** shows the area's path: its steps in order, the current one lit; clicking a step takes the bench
  there (through the link). It is the bench's own path, not a copy of its controls.
- **The game group** (right): one status for every area and Play in game / Stop, which act on the area open. Areas
  with nothing to play show the status only.
- **Jobs** (the rail's foot): the console steps run here, one at a time, with their output; a finished job says what it
  wrote and what to do next ("Restart the game to use it").
- Inside the hub each bench hides what the hub now holds (its own game dot, Play in game and Stop) and keeps the rest.
  On its own `.bat` it shows everything, as now.

### 3. The link between the hub and a bench

A shared `common/hub_link.js`, loaded by every bench page. Outside the hub (no parent frame) it does nothing.

- Hub to bench: `step <id>` (go to a path step), `play`, `stop`, `open <what>` (a look, an effect), `use <slot> <effect>`
  (pick an effect in a Spell Bench slot), `refresh` (re-read lists).
- Bench to hub: `ready <bench> <path steps>`, `step <id>` (the step the user is on), `dirty <bool>`, `saved <what>`,
  `edit-in <bench> <what> <return>` (a hand-off), `job <name> <args>` (ask the hub to run a listed job), `game <state>`.
- Messages carry a version; each side checks the other's origin (`http://127.0.0.1:<the known port>`) and ignores
  anything else.

### 4. One game connection

- The hub server works out one status and sends it to the page and every bench: **not running** (no `nwmain.exe`),
  **running - load a character** (the process, but no fresh `alive.txt`), **ready** (a fresh `alive.txt`; it names
  which links answer: spells, effects). It reads the process list and both benches' `alive.txt` itself, every 2 s.
- Play in game / Stop in the hub ask the open area's bench to do what its own buttons do; the bench reports the game's
  answer back, shown beside the status.
- The benches' own polling stays (they still run alone), but inside the hub they hide their dots.

### 5. Jobs: the console steps as buttons

Only these, each with fixed arguments the hub fills in, never free text:

| Job | Runs | Offered in | Refused when |
|---|---|---|---|
| Ship this spell | `spell_bench\ship.js <name> --ee <EE>` | the Spell Bench's Save step | the look is unsaved; ship.js's own refusals |
| Ship this beam | `vfx_bench\ship_beam.js <name> --ee <EE>` | the VFX Bench (a beam) | ship_beam's refusals (the game hasn't written its model) |
| Ship this area | `vfx_bench\ship_area.js <name> --ee <EE>` | the VFX Bench (an area) | its refusals |
| Update the game's data | copies nwn5e-ee's `data\` into `build\data` (a copy: nothing there is deleted) | the Jobs panel, and after a ship | `nwmain.exe` runs |
| Restart the benches | stop and start the children | the Jobs panel, and on a 409 | a job is running |

- A job asks once before it runs ("Ship chromatic_orb into nwn5e? It moves the draft into the nwn5e-ee checkout"), runs
  one at a time, shows its output live, and keeps the last few in the panel.
- A ship writes into the nwn5e-ee checkout; committing it stays Claude's (the panel says so).
- **No DLL build from a button (Claude's call, from the builder check):** a ship only needs its files in `build\data`
  (the Spell Bench reads shipped looks there; the game reads the rows there at its start), so the job copies `data\`,
  as an install does. Building and installing the DLL stays Claude's, as docs say (the committed tree, the version
  bump, the launch check, the logs kept). `build.bat`'s own copy mirrors (deleting what `data\` hasn't); the job
  doesn't.

### 6. "Edit in VFX Bench", and back

1. On the Spell Bench's effect pickers (the cast effect, the missile, the beam, the hit), **Edit in VFX Bench** sends
   `edit-in vfx <the effect> <return: look, row, slot>`.
2. The hub opens the Effects area on that effect (`?open=game:<model>` / `nwn5e:` / `saved:`, which the VFX Bench
   already reads) with a strip: "Editing the Hit of chromatic_orb (Fire). Save it, then Back to the spell."
3. Saving in the VFX Bench (as itself, or as a copy when it is shipped) sends `saved`; the strip's **Back to the
   spell** lights.
4. Back returns to the Spell Bench, which picks the saved effect in that slot (`use`), and the preview plays it.

Step 4 needs the saved effect to have a visualeffects row. **This is the owner's choice (below).** With rows for saved
effects, every effect comes back picked at once; without them, only an effect that already has a row (the game's,
nwn5e's) comes back picked, and a saved one says what it needs (a beam: Ship this beam, then Update the game's data; others: Claude).

### 7. A clear path, a hierarchy, plain labels

**The rules, for every bench:**
- **A path:** the bench's steps from nothing to its product, in the order of the work, shown as numbered steps (the
  hub's header, and the bench's own step bar). Each step's controls are together; nothing about one step lives in
  another's place.
- **A hierarchy:** in a step, the essentials first; the rest under a folded "More" (presets, table columns, rarely
  changed numbers). Management of a thing (rename, copy, delete) lives in one menu beside its name, not above its
  contents. Notes are one line; longer help opens on a "?".
- **Plain labels, one word per idea:** a glossary in `common/words.md`, used by every bench:
  New (start one) / Save (keep your draft) / Ship (put it into nwn5e) / Update the game's data (what's shipped, into the build) / Delete (gone) /
  Remove (taken out of this) / Play in game - Stop / Preview: Play, Pause, Restart / the caster / the target / a piece
  / a variant / the scene. A button says what happens ("Copy this piece for this spell only", not "Make my own copy").

**The Spell & Attack Bench (stage 1):**

```
[ Spell: chromatic_orb v ] [ Variant: Fire (1156) v  (editing: every variant without its own) ]   [Undo] [Redo] [Save] [Ship...]
 1 Cast | 2 Projectile | 3 Hit | 4 Lasting effect (later) | 5 Try it
+---------------------------------------------------------------+
| 2 Projectile - what flies from the caster to the target       |
|  Piece: [ chromatic_orb_projectile v ]  used by 2 spells  [...]|
|  What flies:  (o) a missile  ( ) a beam  ( ) nothing          |
|   Missile [ orb of fire v ] [Edit in VFX Bench]               |
|   Flight  [ homing v ]  speed [12]   > More (height, rise...) |
|  When it leaves: 0.1 s after the spell takes effect           |
|  Sounds as it leaves  [+ Add a sound]                         |
|  Leap (Chromatic Orb): leaves again after [0.3] s             |
+---------------------------------------------------------------+
```

- Steps: **1 Cast** (motion, the effect on the caster, its sounds), **2 Projectile** (what flies, when, its sounds, the
  leap), **3 Hit**, **4 Lasting effect** (stage 3 of the spell pieces), **5 Try it** (the scene: formation, enemies,
  forced leaps, a miss, darts - today's left drawer, moved into the path; the preview and Play in game), then **Save**
  and **Ship** in the bar.
- The piece line: the piece's name, who uses it, and a menu (New, Save the piece, Copy it for this spell only, Rename,
  Delete) instead of the button block above the contents.
- A plain look: "This spell's look is one file. [Split it into pieces]" once, at the top of step 1 - not on every tab.
- Words fixed: card "4 · Target" becomes the Leap group; "The caster (you)" goes (the step names say it); "+fx" becomes
  "Sound effects"; "Give it its own" becomes "Edit this variant only"; "the rule runs" becomes "the spell takes
  effect"; "Scene" becomes step 5.
- Times stay draggable on the timeline; the card shows the same value and says "(or drag it on the timeline)".

**Texture Import (stage 1):** its page already runs in the work's order; it gets the path (1 Image, 2 Name, 3 Look, 4
Save), plain words ("Game's ovr" -> "the game's override folder (ovr)"), and a result that says what comes next ("Use it
in the VFX Bench: [Effects]") without the restart the README says isn't needed.

**The VFX Bench (stage 1):** the hub link, its path in the hub's header (1 Pick or start an effect, 2 Shape it, 3
Time it, 4 Try it, 5 Save, 6 Ship) - each step opens the existing panel that holds it - the hand-off strip, and its
game controls hidden in the hub. Its bar's words that other benches share follow the glossary ("Open" becomes
"Library"; New, Save, Play in game, Stop in game as everywhere). The rest of its page - structure and words - is stage
2, after the owner has used the Spell Bench's new path and said what works.

**Mocap and Recipe:** shown as they are (on hold): no link script, their path in the header as a guide only (not
clickable), their words unchanged until they come off hold.

### 8. Checks and tests

- `hub/checks/`: the server (starting and reusing children, the port map, the status from the process and the alive
  files, the job list and its refusals, nothing outside the list runs), and a page check in headless Chrome (areas
  switch, the header follows a bench's step, Play routes to the open area, the hand-off goes there and back with a
  stand-in bench).
- Each changed bench's own checks updated (the Spell Bench's 13 checks and page check, Texture Import's).
- All in `scripts/check_all.py`; deliberate breaks of the new rules each fail a check.
- Test rows on the board for the owner: start and switch, the game status, Play from the hub, each job, the hand-off,
  the Spell Bench's path and Texture Import's.

### 9. Stages

1. **This one:** the hub, the link, one game connection, the jobs, the hand-off, the Spell & Attack Bench's and Texture
   Import's paths and words. Then it waits for the owner's tests (the owner, "5").
2. The VFX Bench's path, hierarchy and words (its own design pass first).
3. Mocap and Recipe when they come off hold; shared pieces (one picker, one sound row, one transport) where two benches
   do the same thing.

## Left to the builder

- The hub's look (it follows `common/frame.css`), the rail's icons, the job panel's layout.
- The message names' exact spelling and the version field.
- The order of controls inside a step, within the rules above; the exact wording, within the glossary.
- How a bench reports its path steps (a list it sends with `ready`).

## Claude's calls (from the builder check)

- **The hand-off always saves a copy:** an edited game or nwn5e effect comes back under a new name (the VFX Bench's own
  copy naming); it never replaces a model other spells use.
- **No DLL build from a button:** section 5.
- **The VFX Bench's shared words in stage 1, the rest in stage 2:** section 7.
- **The VFX path steps open its existing panels; Mocap and Recipe show their path as a guide only:** section 7.

## The owner's choice

*Decided (owner, 2026-11-28: "Approved and yes"): yes - rows for saved effects are in stage 1.*

**Rows for saved effects in stage 1?** (it decides what step 4 of the hand-off can do)
- **Yes (recommended):** every effect saved in the VFX Bench and picked through the hand-off gets a development-only
  visualeffects row (a `*.look.txt` overlay in `build\spellbench\looks`, as the Spell Bench's sound copies already
  are; a beam gets its progfx row too), so the Spell Bench picks it at once and Play in game shows it after a game
  restart. The game takes overlay rows only in visualeffects 2100-2199 and progfx 910-999 (`src/data/look_rows.h`):
  the orbs hold 2100-2105 and 910-915 and the sound copies take from 2106, so drafts share about 90 effect rows and 84
  projectile rows with the sound copies - no game change. More would need the range widened in the DLL (later, if it
  fills). It is the start of #165 part 1 / spell pieces stage 3, so it isn't wasted. To verify in game: that the game
  finds the draft's model in `vfxedit\saved` through the development layer's folder alias. A spell that uses a draft
  row is refused by Ship until the effect is shipped.
- **No:** the way back picks only effects that already have rows; your own saved effects wait for #165 part 1.
