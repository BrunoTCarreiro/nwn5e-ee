# nwn5e Bench, stage 1 - Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or
> superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** One start file and one page ("nwn5e Bench", port 8760) that hosts the five benches as areas, carries work
between them (Edit in VFX Bench and back, with development rows for saved effects), gives them one game connection and
the console steps as buttons, and gives the Spell & Attack Bench and Texture Import a clear path, a hierarchy and plain
words.

**Architecture:** A Node hub (`hub/server.js`) starts or reuses each bench server on its usual port and serves a page
that shows each bench's own page in an iframe at its own origin. A shared script (`common/hub_link.js`) in every hosted
bench talks to the hub by `postMessage`; outside the hub it does nothing. The Spell Bench's server makes development
visualeffects rows for saved VFX drafts in its looks folder, as it does for sound copies.

**Tech Stack:** Node 18+ (no dependencies), plain browser JS, the benches' `checks/` (Node scripts printing
`ok`/`FAIL` lines) and headless Chrome page checks through `mocap_bench/checks/cdp.mjs`'s `launch`.

**Spec:** nwn5e-ee `docs/superpowers/specs/2026-11-28-nwn5e-bench-design.md` (approved by the owner, 2026-11-28:
"Approved and yes" - rows for saved effects are in stage 1). Read it first.

**Where:** the code is nwn5e-tools, worktree `C:\Users\Bruno\Desktop\Projects\nwn5e-tools\.claude\worktrees\bench-hub`
(branch `bench-hub` from local `main`). `anim_helper\bin` and `anim_helper\cache` are git-ignored: copy them in from the
main checkout before running checks that need the helper. nwn5e-ee (`docs/tests.csv`, `scripts/check_all.py`,
`docs/TOOLS-PLAN.md`) is the worktree `C:\Users\Bruno\Desktop\Projects\nwn5e-ee\.claude\worktrees\bench-hub`. Checks that
read nwn5e-ee take `--ee <that worktree>`.

## Global Constraints

- Node 18+, no npm dependencies, servers bind 127.0.0.1 only; Windows (`tasklist`, `cmd`).
- Ports: hub 8760; Recipe 8765, VFX 8766, Mocap 8767, Spell 8768, Texture Import 8770; text review 8771; test runner 8772.
- Every old `.bat` keeps working; a bench started alone behaves as before except for the words and structure this plan
  changes. Hub-only controls carry class `hub-only` (hidden outside the hub); controls the hub takes over carry
  `hub-hidden` (hidden inside it).
- The hub's own host and origin checks follow the benches': Host must be `127.0.0.1:<port>` or `localhost:<port>`;
  writes need the hub's own Origin.
- Jobs: exactly `ship-spell`, `ship-beam`, `ship-area`, `update-data`, `restart`; a name argument matches
  `/^[a-z0-9_]{1,32}$/`; each asks once; one runs at a time; `update-data` is refused while `nwmain.exe` runs and never
  deletes; nothing builds the DLL.
- Draft rows: visualeffects 2106-2199 and progfx 916-999 (the look overlay's range, `src/data/look_rows.h`), in
  `BUILD\spellbench\looks\visualeffects.drafts.look.txt` and `progfx.drafts.look.txt`; the sound copies' file is never
  touched.
- Words (the glossary, `common/words.md`): New / Save / Ship / Update the game's data / Delete / Remove / Play in game /
  Stop in game / Preview: Play, Pause, Restart / the caster / the target / a piece / a variant / the scene. A button says
  what happens.
- Commits: in the worktree, only your own paths, messages naming nwn5e-ee #190, ending with
  `Claude-Session: https://claude.ai/code/session_01RVG6eBPy2SmVfyPaK5wvvq`. Never push. No game files committed.

## Review Focus

1. **A bench already running on its port** (started by its own `.bat`): the hub uses it, says so, and leaves it running
   when the hub stops - Task 2 pins it.
2. **A hand-off while the VFX Bench has unsaved work:** nothing is lost - the VFX Bench refuses the `open` and the hub
   says "The VFX Bench has unsaved changes: save or discard them there first" - Task 7 pins it.
3. **The same draft brought back twice, or after an edit:** it keeps its row (no second row); a full range answers 409
   with a message, never a row outside 2106-2199 - Task 4 pins it.
4. **Update the game's data while the game runs, or with a file only in `build\data`:** refused while running; a file
   only in `build\data` stays - Task 3 pins it.
5. **A message from another origin, or a malformed one:** ignored by both sides, nothing thrown - Tasks 1 and 5 pin it.

---

### Task 1: The link script

**Files:**
- Create: `common/hub_link.js` (a browser global `HubLink`, and `module.exports` under Node)
- Create: `common/checks/hub_link_check.js`; Modify: `common/checks/run.js` only if it lists checks by name

**Interfaces:**
- Produces: `HubLink.connect({ bench, steps, on })` -> `link`. `bench` is one of `spell vfx texture mocap recipe`;
  `steps` an array of `{ id, label }`; `on` handlers for hub messages: `step(id)`, `play()`, `stop()`, `open(what)`,
  `use(slot, effect)`, `refresh()`, `game(status)`, `jobDone(result)`. `link.inHub` (boolean); `link.send(type, data)`;
  shorthands `link.step(id)`, `link.dirty(bool)`, `link.saved(what)`, `link.editIn(bench, what, ret)`,
  `link.job(name, args)`, `link.played(text)`.
- In the hub when the page's URL has `?hub=<port>` and `window.parent !== window`; the hub origin is
  `http://127.0.0.1:<port>`. In the hub it adds class `in-hub` to `<html>` and a style rule hiding `.hub-hidden`;
  outside it a rule hiding `.hub-only`.
- Every message is `{ nwn5e: 1, type, ...data }`. Received: only from the hub origin, only with `nwn5e === 1` and a known
  `type`; anything else is ignored. On connect in the hub it sends `ready { bench, steps }`.
- The types. Hub to bench: `step { id }`, `play`, `stop`, `open { what, handoff }`, `use { slot, effect }`, `refresh`,
  `game { status }`, `job-done { name, ok, text }`. Bench to hub: `ready { bench, steps }`, `step { id }`, `dirty
  { value }`, `saved { what }`, `edit-in { bench, what, ret }`, `job { name, args }`, `played { text }`, `refused
  { why }`. The hub page (Task 5) uses `HubLink.accept` with the bench's origin for what it receives.
- Pure helpers exported for the check: `HubLink.accept(event, hubOrigin)` -> the message or `null`;
  `HubLink.hubPort(search)` -> port number or `0`.

- [ ] **Step 1: Write the failing check** `hub_link_check.js`: `accept` takes a well-formed message from
  `http://127.0.0.1:8760` and returns it; returns `null` for origin `http://127.0.0.1:9999`, for `nwn5e: 2`, for an
  unknown `type`, for a string or `null` data; `hubPort("?hub=8760")` is `8760`, `hubPort("")` and `hubPort("?hub=x")`
  are `0`.
- [ ] **Step 2: Run** `node common/checks/hub_link_check.js` - expect FAIL (no module).
- [ ] **Step 3: Implement** `common/hub_link.js` (UMD-style: `window.HubLink` and `module.exports`).
- [ ] **Step 4: Run** the check - expect every line `ok`.
- [ ] **Step 5: Commit** `common/hub_link.js common/checks/hub_link_check.js`.

### Task 2: The hub server, its benches and its start file

**Files:**
- Create: `hub/server.js`, `hub/benches.js`, `nwn5e_bench.bat` (repo root), `hub/README.md`
- Create: `hub/checks/server_check.js`, `hub/checks/run.js` (runs `hub/checks/*_check.js`, as spell_bench's run.js)

**Interfaces:**
- `hub/benches.js` exports `BENCHES`: `[{ id, area, title, dir, port, makes, path }]` in rail order - `texture`
  (Textures, Texture Import, `texture_import`, 8770), `vfx` (Effects, VFX Bench, `vfx_bench`, 8766), `recipe`
  (Recipes, Recipe Bench, 8765), `mocap` (Mocap, Mocap Bench, 8767), `spell` (Spells & attacks, Spell & Attack Bench,
  8768); `makes` is one line for the home card; `path` is the guide's steps for benches that don't send their own
  (mocap, recipe: `["Pick or record a take", "Clean it", "Fit it to the body", "Save"]` and `["Pick a base animation",
  "Mix, time and trim", "Save"]`). `LINKS`: `tests` (`test_runner\server.py`, 8772), `text` (`text_review\server.py`,
  8771, `--ee`). `argsFor(bench, { build, game, ee })` -> the bench's own options (`--port --no-open`, `--build`,
  `--game` where it takes one, `--ee` for vfx).
- `hub/server.js` options: `--port 8760`, `--build`, `--game`, `--ee`, `--no-open`, `--no-spawn` (use only what runs),
  `--bench <id>=<port>` (repeatable; checks point the hub at stand-ins). On start: for each bench, GET
  `http://127.0.0.1:<port>/api/state` (1 s timeout); answering -> `{ up: true, started: false }`; else spawn
  `node <dir>\server.js ...argsFor` and wait up to 20 s for it. On exit (SIGINT, console close) it kills only the
  children it started.
- Routes: `GET /` (the page), `/hub.js`, `/hub.css`, `/common/*`; `GET /api/state` -> `{ benches: [{ id, port, up,
  started, stale }], links: [{ id, port, up }], game, jobs }` (`stale`: the bench's own `/api/state` says its code
  changed since it started - the page then offers "Restart the benches"); `POST /api/link-start?id=<tests|text>` -> starts that Python
  tool on its port (python from PATH) or `{ error: "Python isn't on PATH" }`; `POST /api/restart` -> stops and starts the
  children it started (409 while a job runs). Host and Origin checks as the benches'.

- [ ] **Step 1: Write the failing check** `server_check.js`: start two stand-in HTTP servers answering `/api/state`
  (ports 18801, 18802); start the hub on 18860 with `--no-open --bench spell=18801 --bench vfx=18802 --no-spawn`;
  assert `GET /api/state` lists spell and vfx `up: true, started: false` and the others `up: false`; a request with Host
  `evil:18860` gets 403; `POST /api/restart` without the hub's Origin gets 403; after the hub process is killed both
  stand-ins still answer.
- [ ] **Step 2: Run** `node hub/checks/run.js` - expect FAIL.
- [ ] **Step 3: Implement** `hub/benches.js`, `hub/server.js`, `nwn5e_bench.bat` (as `spell_bench.bat`: a Node check,
  `node "%~dp0hub\server.js" %*`), `hub/README.md` (what it is, the start file, the options, the ports).
- [ ] **Step 4: Run** - expect `ok` lines; then by hand `nwn5e_bench.bat --no-open` against a copy of the build starts
  the five benches (each answers `/api/state`), and closing it stops them.
- [ ] **Step 5: Commit.**

### Task 3: The game status and the jobs

**Files:**
- Create: `hub/game.js`, `hub/jobs.js`; Modify: `hub/server.js`
- Create: `hub/checks/game_check.js`, `hub/checks/jobs_check.js`

**Interfaces:**
- `hub/game.js`: `statusFrom({ running, spellAge, vfxAge })` -> `{ state: "off" | "menu" | "ready", links: { spell,
  vfx } }` (ages in seconds of `BUILD\spellbench\bench\alive.txt` and `BUILD\vfxedit\bench\alive.txt`, `Infinity` when
  missing; fresh is under 6 s; `running` false -> `off`; running with no fresh link -> `menu`, shown as "running - load
  a character"). `readGame(build)` -> the same, from `tasklist /FI "IMAGENAME eq nwmain.exe" /NH` and the two files'
  mtimes. The server polls it every 2 s; `GET /api/game` returns it.
- `hub/jobs.js`: `JOBS` (the five names); `check(name, args)` -> `{ ok, why }`; `commandFor(name, args, ctx)` ->
  `[file, ...args]` (`ship-spell`: `node spell_bench\ship.js <name> --ee <ee> --build <build>` plus `--game` when
  given; `ship-beam`/`ship-area`: `node vfx_bench\ship_beam.js|ship_area.js <name> --ee <ee> --build <build>`);
  `updateData(ee, build)` -> `{ copied, kept }` (copies each file under `<ee>\data` whose size or mtime differs into
  `<build>\data`; deletes nothing); `run(name, args, ctx)` -> a job `{ id, name, state: "running" | "done" | "failed",
  output }`. Routes: `POST /api/job { name, args }` -> `{ id }` or 400/409 with `{ error }`; `GET /api/job?id` -> the
  job; at most one running (409 "a job is running"); `update-data` 409 "the game is running - close it first" when
  `readGame` says so.

- [ ] **Step 1: Write the failing checks.** `game_check.js`: `statusFrom` gives `off` (not running, fresh files),
  `menu` (running, ages 7 and Infinity), `ready` with `links.spell` true only (running, spell 1, vfx 9). `jobs_check.js`:
  `check("ship-spell", { name: "Chromatic_Orb" })` and `check("rm", {})` and `check("ship-beam", { name: "a b" })` are
  not ok; `commandFor("ship-spell", { name: "x" }, ctx)` ends `["x", "--ee", ctx.ee, "--build", ctx.build]`;
  `updateData` on temp folders copies a changed file, leaves an unchanged one, and keeps a file only in the target;
  `run("update-data", {}, { ...ctx, running: () => true })` is refused with "the game is running - close it first"
  (`ctx.running` is how `run` asks whether the game runs; the server passes `readGame`'s).
- [ ] **Step 2: Run** `node hub/checks/run.js` - FAIL.
- [ ] **Step 3: Implement** `hub/game.js`, `hub/jobs.js` and the routes in `hub/server.js`.
- [ ] **Step 4: Run** - `ok`. Also extend `server_check.js`: `POST /api/job { name: "rm" }` is 400.
- [ ] **Step 5: Commit.**

### Task 4: Development rows for saved effects (the Spell Bench's server)

**Files:**
- Create: `spell_bench/draft_rows.js`, `spell_bench/checks/draft_rows_check.js`
- Modify: `spell_bench/server.js` (a route; `/api/effect` also reads `vfxedit\saved`), `spell_bench/ship.js` (refusal)

**Interfaces:**
- `draft_rows.js` exports `VFX_FILE = "visualeffects.drafts.look.txt"`, `PROGFX_FILE = "progfx.drafts.look.txt"`,
  `VFX_RANGE = [2106, 2199]`, `PROGFX_RANGE = [916, 999]`, `COLUMNS` (`Label Type_FD OrientWithGround Imp_HeadCon_Node
  Imp_Impact_Node Imp_Root_S_Node Imp_Root_M_Node Imp_Root_L_Node Imp_Root_H_Node ProgFX_Duration SoundImpact
  SoundDuration ShakeType ShakeDelay ShakeDuration`), `readRegistry(vfxText, progfxText)`, `ensureRow(registry, draft,
  taken)` -> `{ row, progfx, created }`, `writeFiles(registry)` -> `{ vfx, progfx }` texts, `draftOfRow(registry, row)`
  -> the draft's name or `""`.
- `draft` is `{ name, type: "D" | "F" | "B", attach, sound, shake }` from the saved `.vfx` (read it with
  `vfx_bench/public/core.js`'s own parser, as `ship_beam.js` does). The row's values follow `dev/vfx_editor.cpp`
  `PointPreviewRow`: `Type_FD` D/F; the model (the draft's name) in the four `Imp_Root_*_Node` columns for `root` and the
  hands, in `Imp_HeadCon_Node` for `head`, in `Imp_Impact_Node` for `impact`; the sound in `SoundDuration` (D) or
  `SoundImpact` (F); the shake columns as the draft's. A `B` draft: `Type_FD B`, `ProgFX_Duration` its progfx row, the
  sound in `SoundDuration`, and a progfx row `Label Type Param1 Param2` = `NWN5E_Draft_<name> 7 <name> cast01`. Label
  `N5DRAFT_<name>` (at most 32). A comment line `# <row> draft <name>` keys the registry; the same name keeps its row
  (values rewritten). `taken`: rows non-empty in the served table (`G.servedTable`) that the registry doesn't hold.
- Route: `POST /api/draft-row` (own Origin; body `{ name }`, `/^[a-z0-9_]{1,16}$/`) -> 200 `{ row, type, created,
  model }` (`model`: `vfxedit\saved\<name>.mdl` exists), 404 `{ error: "no saved effect <name>" }`, 409 when the range is
  full; afterwards the catalog cache is dropped (as `?fresh=1`). `GET /api/effect?model=<name>` also answers from
  `vfxedit\saved\<name>.vfx`.
- `ship.js` refuses a look whose parts name a row `draftOfRow` knows: "<look> uses the draft effect <name> (row <n>):
  ship the effect first".

- [ ] **Step 1: Write the failing check** `draft_rows_check.js`: an F draft at `impact` gets row 2106 with
  `Imp_Impact_Node` = its name and `SoundImpact` its sound; the same name again keeps 2106 (`created` false); with 2106
  in `taken` a new draft gets 2107; a D draft at `root` fills all four root columns; a B draft gets a progfx row 916 and
  `ProgFX_Duration 916`; written and read back, the registry is equal; with every row of 2106-2199 taken `ensureRow`
  throws "all taken"; `draftOfRow` names the draft of 2106 and `""` for 61. Extend `ship_check.js`: a look using a
  draft row is refused with that message.
- [ ] **Step 2: Run** `node spell_bench/checks/run.js --ee <ee>` - FAIL.
- [ ] **Step 3: Implement** `draft_rows.js`, the route, the `/api/effect` fallback, the `ship.js` refusal.
- [ ] **Step 4: Run** - every check passes. Extend `server_check.js`: `POST /api/draft-row` for a saved fixture draft
  answers a row in 2106-2199, and `/api/catalog` then lists it.
- [ ] **Step 5: Commit.**

### Task 5: The hub page

**Files:**
- Create: `hub/public/index.html`, `hub/public/hub.js`, `hub/public/hub.css` (built on `common/frame.css`'s colours)
- Create: `hub/checks/browser_check.mjs` (stand-in benches: tiny servers serving a page that loads
  `/common/hub_link.js` - served by the stand-in from the repo - and records what it receives on `window.got`)

**Interfaces:**
- Consumes: Task 1's messages; Task 2 and 3's routes.
- The page: the rail (Make: Textures, Effects, Animations - Recipes, Mocap -, Spells & attacks; Check: Tests, Text
  review; Jobs), Home (a card per area from `BENCHES`: title, `makes`, the path), the header (the open area's steps: a
  bench's from its `ready`, else `path` as a guide that can't be clicked; the current step lit from `step` messages),
  the game group (the status in words: "Game: not running" / "Game: running - load a character" / "Game: ready"; Play
  in game and Stop in game, enabled only for `spell` and `vfx`, sending `play` / `stop` to the open area), the Jobs
  panel (each job's output; "Ship ... into nwn5e? It moves the draft into the nwn5e-ee checkout; committing it is
  Claude's." asked once; a finished ship offers "Update the game's data"), a dot on a rail entry while its bench says
  `dirty`.
- Frames: created on first visit, kept (hidden) when another area opens; `src` `http://127.0.0.1:<port>/?hub=<hub
  port>`. Messages are accepted only from the known bench origins.
- The hand-off: on `edit-in { bench: "vfx", what, ret }` the hub opens Effects, sends `open { what, handoff: true }`,
  and shows the strip "Editing <ret.label>. Save it in the VFX Bench, then [Back to the spell]" (Back disabled until the
  VFX Bench sends `saved`, or refused if it answers `refused { why }` - the why is shown). Back opens Spells & attacks
  and sends `use { slot: ret.slot, effect: <the saved what> }`.
- Links: Tests and Text review call `/api/link-start` and open the tool in a new tab, or show its error.

- [ ] **Step 1: Write the failing page check** (headless Chrome via `launch`): the hub with two stand-ins (spell, vfx):
  Home shows five cards; opening Spells & attacks shows its frame and, after its `ready`, its steps in the header;
  a `step` from it lights that step; clicking a header step sends `step` to it; Play in game sends `play` to the open
  area only; an `edit-in` from the spell stand-in opens Effects, the vfx stand-in receives `open`, Back is disabled
  until the vfx stand-in sends `saved`, then Back opens Spells & attacks and the spell stand-in receives `use` with the
  slot; a message posted from a third origin changes nothing; Mocap's header shows its guide steps, not clickable.
- [ ] **Step 2: Run** `node hub/checks/browser_check.mjs` - FAIL.
- [ ] **Step 3: Implement** the page.
- [ ] **Step 4: Run** - pass. A screenshot of Home and of an area is written to `%TEMP%` for the report.
- [ ] **Step 5: Commit.**

### Task 6: The Spell & Attack Bench in the hub, and its way back

**Files:**
- Modify: `spell_bench/public/index.html` (load `/common/hub_link.js`; `hub-hidden` on `#play #stop #link`; a `Ship...`
  button `hub-only`), `spell_bench/public/app.js` (connect; handlers), `spell_bench/public/editor.js` ("Edit in VFX
  Bench" beside the cast effect, beam and hit pickers, `hub-only`)
- Test: `spell_bench/checks/browser_steps.mjs` (or a new `browser_hub.mjs` step file the page check runs)

**Interfaces:**
- Consumes: `HubLink` (Task 1), `POST /api/draft-row` (Task 4).
- Steps sent with `ready`: `cast "1 Cast"`, `projectile "2 Projectile"`, `hit "3 Hit"`, `effect "4 Lasting effect"`,
  `try "5 Try it"`; the tab shown sends `step`. Handlers: `step(id)` shows that tab; `play`/`stop` press the bench's own
  buttons (their game answer goes back with `played`); `use(slot, effect)`: `slot` is `cast_vfx | beam | hit`; for a
  saved effect it posts `/api/draft-row { name }`, re-reads the catalog (`?fresh=1`), sets the slot's select to the row
  through the card's own change path (so pieces, undo and Save work as for a pick), and says "Picked <name> (row <n>).
  Play in game shows it after the game has written its model and restarted." when `model` is false or new; a type that
  doesn't fit the slot (a beam for the hit) is refused with a status line. `refresh()` re-reads state and catalog.
- "Edit in VFX Bench" sends `editIn("vfx", { source, name }, { bench: "spell", slot, label })`: `source` `saved` for a
  draft row (by `draftOfRow` through the catalog entry's model), `nwn5e` for an `n5_` model nwn5e serves, else `game`;
  `name` the model; `label` e.g. "the Hit of chromatic_orb (Fire)". The missile has no button (a missile isn't an
  effect the VFX Bench makes).
- `Ship...` sends `job("ship-spell", { name })`; refused with a status line while the look has unsaved changes.
  `dirty` follows the bench's unsaved state.

- [ ] **Step 1: Write the failing page steps:** opened with `?hub=<port>` inside a test page that hosts it in an iframe
  (the check serves that host page): it sends `ready` with the five steps; `#play` is hidden and `Ship...` shown;
  `use { slot: "hit", effect: { source: "saved", name: <fixture draft> } }` makes the hit select the draft's row and the
  catalog list it; a `use` of a beam draft for `hit` is refused; outside the hub `Ship...` and the Edit buttons are
  hidden and `#play` shown.
- [ ] **Step 2: Run** the page check - FAIL.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** `node spell_bench/checks/run.js --ee <ee>` and `node spell_bench/checks/browser_check.mjs --ee
  <ee>` - all pass.
- [ ] **Step 5: Commit.**

### Task 7: The VFX Bench in the hub

**Files:**
- Modify: `vfx_bench/public/index.html` (load `/common/hub_link.js`; `hub-hidden` on `#play #stop` and the game status;
  the bar's words), `vfx_bench/public/app.js` (connect; handlers; `saved` after a Save; the hand-off's copy name),
  `vfx_bench/server.js` only if `/common/hub_link.js` isn't served yet
- Test: `vfx_bench/browser_check.mjs` (new steps)

**Interfaces:**
- Steps: `pick "1 Pick or start an effect"` (opens the library drawer), `shape "2 Shape it"` (the panel's "Build from
  parts" card), `time "3 Time it"` (the timeline), `try "4 Try it"` (the preview's Restart), `save "5 Save"` (focuses
  Save), `ship "6 Ship"` (a beam: `job("ship-beam", { name })`; an area: `job("ship-area", { name })`; else the status
  "Shipping this kind of effect is Claude's for now").
- `open({ what, handoff })`: if the bench has unsaved changes it sends `refused { why: "The VFX Bench has unsaved
  changes: save or discard them there first" }` and opens nothing; else it opens `what` as `?open=` does; with `handoff`
  and a `game` or `nwn5e` source the Name becomes a free copy name (the server's own free-copy rule - the 409 answer of
  `/api/save` - or `<name>_2`, `_3`... not taken by saved, shipped or game names, at most 16 characters) so Save never
  replaces a model other spells use. After a successful Save it sends `saved { source: "saved", name, type }`.
- Bar words: "Open" -> "Library"; Type options "Stays (D)" -> "Stays on", "Plays once (F)" -> "Plays once", "Beam (B)"
  -> "Beam"; "Play in game" and "Stop in game" as they are. `dirty` follows its unsaved state.

- [ ] **Step 1: Write the failing page steps:** hosted with `?hub=`: `ready` carries the six steps; `open { what:
  { source: "game", name: <a game model in the fixture library> }, handoff: true }` opens it with a Name that isn't the
  game model's; Save then sends `saved` with that name; with an unsaved change, `open` sends `refused` and the effect on
  the stage is unchanged; the bar says "Library".
- [ ] **Step 2: Run** `node vfx_bench/browser_check.mjs --ee <ee> --build <a copy of the build>` - FAIL.
- [ ] **Step 3: Implement.** Update the VFX Bench's other checks for the renamed words.
- [ ] **Step 4: Run** the VFX Bench's checks (`check_all.py`'s "bench ..." commands) - all pass.
- [ ] **Step 5: Commit.**

### Task 8: The Spell & Attack Bench's path, hierarchy and words

**Files:**
- Modify: `spell_bench/public/index.html`, `phases.js`, `editor.js`, `app.js`, `style.css`, `hints.js` as needed;
  `spell_bench/README.md`
- Test: the page check's steps (`browser_steps.mjs`, `browser_pieces.mjs`) updated, plus new steps below

**Interfaces:** the ids the checks and Task 6 use stay (`look variant save play stop undo redo cards card-*
piece-*`); new: `#steps` (the step bar), `[data-phase="try"]` (the scene moved in), `.piece-line`, `.piece-menu`.

What changes (the spec's section 7):
- The panel's heading "The caster (you)" goes; the tabs become the step bar `1 Cast | 2 Projectile | 3 Hit | 4 Lasting
  effect | 5 Try it` (4 shows "Coming with the spell pieces' stage 3"). The scene drawer's contents move into step 5
  and the drawer and its "Scene" button go (the frame runs without a drawer); the stage hint stays.
- Each phase's piece bar becomes one line: the piece select, "used by <n> spells" (or "only this spell"), and a "..."
  menu holding New, Save the piece, Copy it for this spell only, Rename, Delete with the title and new-name fields
  inside the menu. A plain look shows "This spell's look is one file. [Split it into pieces]" once, at the top of step
  1.
- Folded under `<details class="more"><summary>More</summary>`: Cast - the conjure presets and the six table visuals;
  Projectile - height, rises for, falls for, speeds up toward the end, leaves from, darts fan, a dart every; the
  essentials (missile or beam, flies, speed, when it leaves, the beam's hold, from, apart) stay open.
- The Projectile step's groups in order: What flies (missile, beam), Its flight / Its beam, When it leaves, Sounds as
  it leaves, Leap (Chromatic Orb). The card "4 · Target" becomes the Leap group. Card numbers ("1 ·", "2 ·" ...) go.
- Notes: one line each; the rest behind a "?" that opens it (`hints.js` if it fits).
- Words: "Give it its own" -> "Edit this variant only"; "Make my own copy" -> "Copy it for this spell only"; "Save
  piece" -> "Save the piece"; "+fx" -> "Sound effects"; "♪ comes with it" -> "its own sound"; "The rule runs" ->
  "the spell takes effect"; "+ a new look for a spell..." -> "New spell look..."; "Start" -> "New"; "■ Stop" -> "Stop
  in game"; "Editing X: the shared settings" -> "Editing every variant without its own" / "Editing <variant> only".
  The timeline's lanes keep their names; its hint line says "drag" once.

- [ ] **Step 1: Write the failing page steps:** the step bar has the five steps in order and no "The caster (you)";
  step 5 holds `#formation #count #enemy #leaps #miss #darts`; there is no drawer toggle; on a spell of pieces each
  phase shows one `.piece-line` and its New/Save/Copy/Rename/Delete only inside `.piece-menu`; the Projectile step's
  "More" is closed and holds `#card-flight-height`; no text "Make my own copy", "Give it its own", "+fx", "The caster
  (you)" anywhere on the page.
- [ ] **Step 2: Run** the page check - FAIL.
- [ ] **Step 3: Implement**; update the existing steps' selectors and texts where the words changed (keep what each
  step proves).
- [ ] **Step 4: Run** the bench's Node checks and page check - all pass. Screenshot each step for the report.
- [ ] **Step 5: Commit** (README's "The phase tabs" / "Pieces" sections say the new path and words).

### Task 9: Texture Import in the hub, its path and words

**Files:**
- Modify: `texture_import/public/index.html`, `texture_import/public/app.js`, `texture_import/server.js` (serve
  `/common/hub_link.js`), `texture_import/README.md`
- Test: `texture_import/check.js`, `texture_import/browser_check.mjs`

**Interfaces:** steps `image "1 Image"`, `name "2 Name"`, `look "3 Look"`, `save "4 Save"` (each scrolls to and
focuses its field); `dirty` while a picked image is unsaved. Words: "Game's ovr" -> "The game's override folder
(ovr)"; the result says "Use it in the VFX Bench: its Textures list shows it now." (no restart line); the four step
headings shown on the page as "1 Image", "2 Name", "3 Look", "4 Save to".

- [ ] **Step 1: Write the failing checks:** the page shows the four numbered headings; hosted with `?hub=` it sends
  `ready` with the four steps; the result text has no "Restart".
- [ ] **Step 2: Run** `node texture_import/check.js` and the page check - FAIL.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** - pass.
- [ ] **Step 5: Commit.**

### Task 10: The glossary, the docs, the check lanes, the tests and the report

**Files:**
- Create: `common/words.md` (the glossary: each word, what it means, the words it replaces)
- Modify: nwn5e-tools `README.md` (the hub first in the table; how to start it); nwn5e-ee `scripts/check_all.py` (the
  hub's checks: `hub\checks\run.js` beside the others, `hub\checks\browser_check.mjs` in the server lane);
  `docs/TOOLS-PLAN.md` (Built); `docs/tests.csv` (through `python -I scripts/tests_board.py add`, then `export`)

- [ ] **Step 1:** Write `common/words.md` and the README changes.
- [ ] **Step 2:** Add the lanes to `check_all.py`; run every changed bench's checks and page checks, and the hub's.
- [ ] **Step 3:** Deliberate breaks of the new rules (the origin check, the job list, `update-data`'s refusal and
  no-delete, the draft row's reuse and range, the hand-off's refusal on unsaved work, the in-hub hiding), each alone in
  a scratch copy - each must fail a check.
- [ ] **Step 4:** An independent review of both branches; fix what it finds.
- [ ] **Step 5:** Test rows for the owner (self-contained, grouped: the hub alone; the hub with the game - `!test
  anims`, the bench's dot; the hand-off and draft rows with the game): start and switch areas; the game status in its
  three states; Play in game from the hub (spell, vfx); each job (the ship jobs write into the real checkout, so their
  rows use a throwaway look named `zz_hub_test` and say that Claude removes it afterwards); Edit in VFX Bench and back
  with a draft row, then Play in game after a restart; the Spell Bench's path; Texture Import's path. Add, export,
  commit `docs/tests.csv`.
- [ ] **Step 6:** Commit both worktrees, fast-forward both local `main`s, post the Built comment on #190 (what, files,
  checks, the matrix, caveats), board -> Needs test, `needs-test`.
