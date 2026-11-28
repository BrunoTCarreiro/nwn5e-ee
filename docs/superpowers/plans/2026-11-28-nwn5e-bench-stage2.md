# nwn5e Bench, stage 2 - the VFX Bench's path, hierarchy and words - Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or
> superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The VFX Bench gets one numbered path per mode (Effects: 1 Pick or start, 2 The effect, 3 Its parts, 4 Try it,
5 Save; Models - the Composer: 1 Pick or start, 2 The model, 3 Its parts, 4 Variants, 5 Save and build), each step's
controls together in the panel, a selected part's card in a fixed order, the glossary's words, no browser dialogs, and
the Composer as its own entry in the nwn5e Bench hub.

**Architecture:** A re-organisation of the existing page in place (the spec's approach 1): the same app code, its cards
tagged with the steps they belong to and shown by one `setStep`, moved into groups, menus and folds; words changed;
`confirm()` replaced by the bench's own box (`choose`). The hub learns one new message, `mode`, so one bench (one frame)
can have two rail entries.

**Tech Stack:** Node 18+ (no dependencies), plain browser JS, the benches' Node checks (`ok`/`FAIL` lines) and the
headless Chrome page checks through `mocap_bench/checks/cdp.mjs`'s `launch`.

**Spec:** nwn5e-ee `docs/superpowers/specs/2026-11-28-vfx-bench-path-design.md` (approved by the owner, 2026-11-28:
"approved, go with your recommendations"). Read it first - its "What must not change" list binds every task. Its
"Claude's calls" section settles From parts, Models' bar, step 5, the Composer's variants, an open area, and Loop/Speed.

**Where:** the code is nwn5e-tools, worktree `C:\Users\Bruno\Desktop\Projects\nwn5e-tools\.claude\worktrees\bench-hub-2`
(branch `bench-hub-2` from local `main` aa97a70). The page is `vfx_bench/public/` (`index.html`, `app.js`,
`composer_page.js`, `style.css`); its page checks are `vfx_bench/browser_check.mjs` (172 steps, `--hub` part included),
`vfx_bench/beam_browser_check.mjs` (14) and `vfx_bench/composer_check.mjs` (116). Every check's exact command:
`python -I scripts/check_all.py --list` in nwn5e-ee (`C:\Users\Bruno\Desktop\Projects\nwn5e-ee`); run them with the
worktree as the tools folder, `--ee C:\Users\Bruno\Desktop\Projects\nwn5e-ee` and `--build
C:\Users\Bruno\Desktop\Projects\nwn5e-ee\build` (the checks copy from the real build, never write into it). Known and not
this work: `check_chunks.js` fails when run from a worktree (it looks for `../../nwn5e-ee`).

## Global Constraints

- Node 18+, no npm dependencies; servers bind 127.0.0.1 only; ports unchanged (hub 8760, VFX 8766).
- A re-organisation and re-wording: every behaviour, file the bench writes, and check result stays. An element id a check
  uses keeps its id when its control moves (move the element, don't re-create it); a renamed label changes in the checks
  in the same task.
- The owner's decisions that bind the page (spec, "What must not change"): the preview always visible and the timeline
  under it in every step; the timeline's three sections, name tags, eye, fold arrow, keys, unchanged; copies share a row;
  From parts adds nothing until its Add; after Add it keeps driving what it added and Play in game warns about a mix still
  being tried; New = an empty effect, Duplicate = a copy to rename; the Composer is a mode of this bench; lights' own
  timing, flicker live; undo for every change.
- The effect steps, ids and labels exactly: `pick` "1 Pick or start", `effect` "2 The effect", `parts` "3 Its parts",
  `try` "4 Try it", `save` "5 Save". The Models steps: `pick` "1 Pick or start", `model` "2 The model", `parts` "3 Its
  parts", `variants` "4 Variants", `save` "5 Save and build".
- The bar, effect mode, in order: Library, the name, New, Duplicate, Save, Ship... (`hub-only`) | Undo, Redo | Play in game,
  Stop in game (`hub-hidden`, as now). Models mode: Library, the project's title, New, Save and build | Undo, Redo | Play in
  game, Stop in game.
- Words (spec, "The words"; `common/words.md`): emitter = what makes particles; a beat = a row on the timeline; Copy (inside
  the effect) / Duplicate (a new effect); the Library's tabs Saved, nwn5e, Game, Areas; the Composer's parts tabs
  Placeables, Items, Mine, Shapes; "Re-read the list" (a list's Reload) / "Reload from its file" (a project's); "From parts"
  (was "Build from parts", "Its look, from parts"); "+ Emitter from parts" (was "+ new beat"), "+ Plain emitter", "+ Light",
  "+ Mesh"; the emission chip "Line to a target" (was "Beam to a target"; its id `beam` unchanged); notes one line, the
  rest behind a "?".
- No `alert(`, `confirm(` or `prompt(` anywhere in `vfx_bench/public/` - the bench's own box (`choose`, `#choice-box`)
  asks, in the hub and outside it.
- Hub-only controls carry class `hub-only`; controls the hub takes over carry `hub-hidden`.
- Commits: in the worktree, only your own paths, messages naming nwn5e-ee #190, ending with
  `Claude-Session: https://claude.ai/code/session_01RVG6eBPy2SmVfyPaK5wvvq`. Never push. No game files committed.

## Review Focus

1. **Leaving unsaved work** (New, opening another effect, leaving an area, Effects/Models while the project is unsaved):
   the box asks; Cancel keeps everything exactly as it was, the choice to drop it drops it - Task 1 pins it.
2. **A part selected on the timeline while step 2 or 4 is showing:** the path moves to 3 Its parts and shows its card (a
   selection is never invisible); Esc deselects and stays in step 3 - Task 3 pins it.
3. **An area open:** step 2 shows the area and, under it, the slot's effect being edited; step 3 that effect's parts -
   Task 2 pins it.
4. **The hub's Effects/Models entry clicked while the Composer's project has unsaved changes:** the bench asks in its box;
   on Cancel it stays in Models and tells the hub so (the rail follows the bench) - Task 6 pins it.
5. **Old words left in a rare message** (a status line, a title, a server refusal): the words check finds every one, not
   only what a page check happens to show - Task 1 pins it.

---

### Task 1: The words, and the box instead of `confirm`

**Files:**
- Modify: `vfx_bench/public/index.html`, `app.js`, `composer_page.js`, `parts.js` (the chip's label only)
- Create: `vfx_bench/check_words.js`
- Modify: `vfx_bench/browser_check.mjs`, `beam_browser_check.mjs`, `composer_check.mjs` (only the labels they match)
- Modify: `common/words.md` (the VFX words: the glossary rows; the "Also fixed" rows; the review list)

**Interfaces:**
- Produces: `leaveOk(): Promise<boolean>` in `app.js` (was synchronous) - every caller awaits it; `comp.leaveOk():
  Promise<boolean>`; `composer_page.js`'s mount takes `ask` (app.js passes `choose`) for its four questions.
- `choose({ title, text, detail, choices })` (app.js) is unchanged: the box for every question.

- [ ] **Step 1: Write the failing words check** `vfx_bench/check_words.js`, the pattern of
  `spell_bench/checks/words_check.js` (a comment-only line skipped; a `KEPT` list for deliberate exceptions, empty unless a
  task needs one). Files: every `.js`, `.html`, `.css` in `vfx_bench/public/` plus `vfx_bench/server.js`. It fails on:
  - `OLD` -> what says it now: `"Build from parts"` -> "From parts", `"Its look, from parts"` -> "From parts", `"+ new beat"`
    -> "+ Emitter from parts", `"+ plain emitter"` -> "+ Plain emitter", `">+ light<"` -> "+ Light", `">+ mesh<"` ->
    "+ Mesh", `"Beam to a target"` -> "Line to a target", `">Yours<"` -> "Saved / Mine", `">Reload<"` -> "Re-read the
    list / Reload from its file", `"Back to effects"` -> "Effects" (Task 4 removes it; listed now, kept by `KEPT` until
    Task 4 - the task that removes it drops the `KEPT` line).
  - Any `alert(`, `confirm(` or `prompt(` call (`/\b(alert|confirm|prompt)\s*\(/` on a non-comment line).
- [ ] **Step 2: Run it** - `node vfx_bench/check_words.js` - FAIL, naming each old word and each `confirm(` (app.js 575,
  576, 2472, 2484, 3984; composer_page.js 365, 1942, 1954, 1980).
- [ ] **Step 3: Change the words** in `index.html`, `app.js`, `composer_page.js`, `parts.js` (the visible texts and their
  titles; ids and the chip's id `beam` unchanged). "Its look, from parts" (the mix card's title for a selected beat, in
  `renderMix`) becomes "From parts: <name>".
- [ ] **Step 4: Replace every `confirm`** with `choose`. Leaving: title "Unsaved changes", text "Leave the area <name>
  without saving its changes?" / "Drop the unsaved changes to <name>?" (as now), choices `[{ value: "drop", label: "Drop
  them" }]` (Cancel keeps). Replace your part: `[{ value: "replace", label: "Replace it" }]`; Remove your part:
  `[{ value: "remove", label: "Remove it" }]`; the game model's name: the hub's box everywhere (drop the
  `link && link.inHub` branch); the Composer's project-changed-on-disk questions: `[{ value: "over", label: "Save over it"
  }]`; Reload from its file: `[{ value: "reload", label: "Reload from its file" }]`. `leaveOk` and its callers (`open`,
  New, the area's Back to the effect, the Composer's project select and New project, Back to effects) await it.
- [ ] **Step 5: Run the words check** - PASS. Then add page-check steps to `browser_check.mjs` (effect part) and
  `composer_check.mjs`:
  - "leaving unsaved work asks in the bench's box": change the effect's Seconds, press New - `#choice-box` is open with
    "Drop them" and Cancel; Cancel - the effect, its Seconds and its name are as before, the box closed; New again, "Drop
    them" - the new effect is open.
  - the same with an area changed and the area's "Back to the effect"; and in the Composer, a part moved, the project
    select changed: Cancel keeps the project and the select's value.
  - "no alert, confirm or prompt": the page's `window.alert/confirm/prompt` replaced by throwing stubs before the steps
    (the `--hub` part already does this; do it for the whole effect part and the Composer check).
- [ ] **Step 6: Update the labels the checks match** (the chip "Line to a target", tab "Saved", the + buttons) and run
  `browser_check.mjs`, `beam_browser_check.mjs`, `composer_check.mjs`, `check_parts.js` - all PASS.
- [ ] **Step 7: `common/words.md`**: add the VFX rows to the glossary (emitter, a beat, Copy vs Duplicate, Re-read the list,
  Reload from its file, From parts) and to "Also fixed" (Saved, Mine, the + buttons, Line to a target); the new box
  labels ("Drop them", "Replace it", "Remove it", "Save over it", "Reload from its file") go in "Wording for the owner to
  review". Commit.

### Task 2: The bar, the step bar, and steps 1, 2, 4 and 5 (effect mode)

**Files:**
- Modify: `vfx_bench/public/index.html`, `app.js`, `style.css`
- Modify: `hub/benches.js` (the vfx `path`), `vfx_bench/browser_check.mjs` (the `--hub` part's steps and labels)

**Interfaces:**
- Produces (app.js): `HUB_STEPS` = the five effect steps (Global Constraints; `hub/checks/paths_check.js` reads it by this
  name); `setStep(id: string): void`; `state.step` (the effect mode's step, `"pick"` at start).
- `setStep(id)`: sets `document.body.dataset.step = id`; toggles class `off-step` on every `.frame-panel [data-steps]`
  element whose space-separated `data-steps` doesn't include `id` (style.css: `.off-step { display: none !important }`),
  never touching `hidden` (the selection logic keeps it); marks the step bar's button `aria-current="step"`; sends
  `link.step(id)` when in the hub. The hub's `step` message and the step bar's buttons both call it.
- Consumes: Task 1's `leaveOk(): Promise<boolean>`.

- [ ] **Step 1: Write the failing page-check steps** (`browser_check.mjs`, effect part):
  - "the bar": the bar's buttons in order are exactly Library, New, Duplicate, Save, Undo, Redo, Play in game, Stop in game
    outside the hub (Ship... is `hub-only`); `#fx-type` and `#fx-seconds` are inside `#effect-card`, not the bar;
    `#composer-open` is not in the bar.
  - "the step bar": `#vfx-steps` holds Effects / Models (the mode, `#composer-close` / `#composer-open`) and the five
    buttons with the exact labels; at start step 1 is current.
  - "each step shows its panel": step 1 shows `#pick-card` only; step 2 `#effect-card` (and `#area-card` with an area
    open); step 3 the selection's cards as today; step 4 `#try-card`; step 5 `#save-card`. The stage canvas and
    `#timeline` are visible in all five.
  - "step 2's groups": `#effect-card` holds, in order, the headings What kind (Type, Seconds), Where it sits (On the
    character's, the upright/turns box), How long (the three lengths), Sound and shake (Sound with Hear it, Camera shake
    with After and For), and a `<details>` More holding Permanent (until Stop) and `#draft-box`; the beam box shows under
    What kind when Type is Beam.
  - "an area in step 2": open an area from the Areas tab, a slot's Edit its effect - step 2 shows `#area-card` above
    `#effect-card`, which shows that slot's effect's settings.
  - "step 4": `#try-card` holds Walk, Figure, Backdrop, Soft particles and `#fx-budget`; Loop and Speed stay in the
    transport with Restart, Pause and Key.
- [ ] **Step 2: Run them** - FAIL.
- [ ] **Step 3: The bar** (index.html): order as in Global Constraints; `#fx-type` and `#fx-seconds` move into
  `#effect-card`; a `#ship` button, class `hub-only`, label "Ship...", calls `hubShip()`; `#composer-open` and
  `#composer-close` leave the bar (Step 4 puts them in the step bar). Keep `#save`, `#bar-new`, `#duplicate`, `#undo`,
  `#redo`, `#play`, `#stop` ids.
- [ ] **Step 4: The step bar**: `<nav id="vfx-steps">` at the top of `.frame-panel` (sticky): the mode pair - `#composer-close`
  labelled "Effects", `#composer-open` labelled "Models", the current one pressed (`aria-pressed`) - then the mode's step
  buttons (`data-step="<id>"`). Each panel card gets `data-steps`: `#pick-card` "pick"; `#area-card`, `#effect-card`
  "effect"; `#sel-card`, `#mesh-card`, `#nodes-card`, `#lights-card`, `#emitters-card`, `#mix`, `#emitter-card` "parts";
  `#try-card` "try"; `#save-card` "save". Selecting anything (`select`) calls `setStep("parts")`.
- [ ] **Step 5: The new cards** - `#pick-card`: what's open in one line (its name, Saved / nwn5e / Game / Area, its type)
  and "Pick another in the Library, or New / Duplicate in the bar."; step 1 also opens the drawer and focuses `#search` (as
  the hub's `pick` did). `#try-card`: Walk, Figure, Backdrop, Soft particles moved from the transport (ids kept), and
  `#fx-budget` moved from `#effect-card`. `#save-card`: where Save writes (`vfxedit\saved\<name>.vfx`) and one line: "A
  spell uses it through the Spell & Attack Bench (Edit in VFX Bench), which gives it a row." with a "?"; step 5 focuses
  `#save`. `#effect-card` regrouped as Step 1 says (the existing fields moved, not re-made; its long `#fx-note` becomes one
  line and a "?").
- [ ] **Step 6: The hub**: `HUB_STEPS` the five; `hubStep` calls `setStep` and keeps each step's extra (pick: drawer and
  search; try: plays and restarts; save: focuses Save); its `ship` branch goes (Ship... is the bar's). `hub/benches.js`'s
  vfx `path` = the five labels. The `--hub` part's "says ready with its six steps" becomes five, "the steps open their
  panels" checks the new panels, "the bar's shared words" the new bar.
- [ ] **Step 7: Run** `browser_check.mjs`, `beam_browser_check.mjs`, `composer_check.mjs` (unchanged in Models), `node
  hub/checks/run.js` (paths_check), `node vfx_bench/check_words.js` - all PASS. Commit.

### Task 3: Step 3 - the parts list, + Add, the "..." menu, From parts

**Files:**
- Modify: `vfx_bench/public/index.html`, `app.js`, `style.css`, `vfx_bench/browser_check.mjs`

**Interfaces:**
- Consumes: `setStep`, `state.step` (Task 2).
- Produces: `renderPartsList(): void` (fills `#fx-parts`); `openFromParts(at?: number): void` (shows From parts for a new
  emitter, `at` its start - the playhead when omitted); `state.fromParts` (`{ at }` or `null`).

- [ ] **Step 1: Write the failing page-check steps:**
  - "the parts list": `#fx-parts` in `#parts-home` (data-steps "parts") lists the effect's parts under the headings
    Emitters (a group of copies as one line with "×n"), Lights, Meshes, Nodes, each line with its timing ("0.1 - 0.9 s") or,
    for a node, what it hangs under; a click selects it, as its tag on the timeline does (the same `state.selection`).
  - "+ Add": `#part-add` opens a menu of Emitter from parts, Plain emitter, Light, Mesh, Node, Wind; Plain emitter adds as
    `#em-add` does; Light, Mesh, Node as `#lt-new`, `#mesh-new`, `#nd-add`; Wind opens From parts at its Wind section.
  - "From parts adds nothing until Add": `+ Emitter from parts` (timeline foot) - `#mix` shows under the list with "Try it in
    the preview" off, the effect's emitter count unchanged; `#mix-add` adds one at the playhead and selects it; its card
    shows with `#mix` inside its Look group, still driving it (the #163 slider step passes as before). A double-click in an
    empty place of a row opens From parts with that time (Add puts it there); nothing is added by the double-click.
  - "the menu": the selected part's head (`#sel-card`) has `#part-menu` ("..."): for an emitter Copy, Remove, Move up, Move
    down (`#em-copy`, `#em-del`, `#em-up`, `#em-down`, moved into the menu) and "Keep its look as yours..." (opens From parts
    in its Look group and focuses `#mix-own-name`); a light Remove (`#lt-del`); a node Remove (`#nd-del`); a mesh Refresh
    from the mesh (`#mesh-refresh`), Remove (`#mesh-del`). The menu is the page's own (no dialog), closes on Esc or a click
    outside.
  - "a selection is never invisible": in step 2, click a tag on the timeline - step 3 is current and the part's card shows;
    Esc - nothing selected, still step 3, the list showing.
  - the head words: "Emitter: <name>", "Emitter: <name> ×n", "Copy: <name> (of <group>)", "Light: x", "Node: x", "Mesh: x"
    (the word "Beat:" gone from the head).
- [ ] **Step 2: Run them** - FAIL.
- [ ] **Step 3: Build it**: `#parts-home` card (data-steps "parts") holding `#fx-parts` and `#part-add`; `renderSelection`
  shows `#parts-home` always in step 3, and with nothing selected only it (and `#mix` while `state.fromParts`); the lights
  and nodes cards lose their own lists and Add/Remove rows from view (`#lights`, `#nodes` lists hidden; their fields stay,
  shown for a selected light or node); the timeline foot's buttons: `#beat-new` "+ Emitter from parts" calls
  `openFromParts()`, `#em-add` "+ Plain emitter", `#lt-new` "+ Light", `#mesh-new` "+ Mesh"; the foot's long note becomes one
  line ("A tag selects its row; drag a bar to time it; a diamond is a key.") and a "?" with the rest.
- [ ] **Step 4: From parts' place**: `#mix` stays one element, moved by `renderSelection` between `#parts-home` (no
  selection, `state.fromParts` set) and the emitter card's Look group (an emitter selected: a `<details>` "From parts",
  open right after its Add and while the card drives it). Its "Add as a new emitter" (`#mix-add`) and Wind's "Add wind"
  (`#wind-add`) add at `state.fromParts.at`, then clear it.
- [ ] **Step 5: Run** the page checks (all three) and `check_words.js` - all PASS (update the old steps that clicked
  `#em-copy` etc. directly to open the menu first, and those that expected `#mix` with nothing selected). Commit.

### Task 4: Each part's card in one order: its name and menu, Timing, Look, then folds

**Files:**
- Modify: `vfx_bench/public/app.js` (`GROUPS`, `renderFields`, `renderLights`, `renderNodeFields`, `renderMeshCard`),
  `index.html` (`#sel-card`, `#mesh-card`), `style.css`, `vfx_bench/browser_check.mjs`

**Interfaces:**
- Consumes: Task 3's head and menu.
- Produces: the cards' order below; group summaries "Emission" and "Its own motion" keep their text (checks match them).

- [ ] **Step 1: Write the failing page-check step** "each card's order": for an emitter, a light, a mesh and a node, the
  card's headings read, in order:
  - emitter: Timing (Starts after, On for; Move all keys, Its time, Delete keys) - Look (open: today's Texture and Look
    groups' fields, Texture first) - folded Emission, Motion, Its own motion, More (today's Kind, Point to point, Lightning,
    each a sub-heading inside it);
  - light: Timing (Starts after, On for, Fade in, Fade out; Move all keys, Delete keys) - Look (Colour, Radius,
    Brightness, Casts shadows, Flickers) - folded Place (Hangs under, Position);
  - mesh: Timing (Starts after, On for, Fade in, Fade out; Move all keys, Delete keys) - Look (Scale, Tint) - folded Place
    (Hangs under, Position, Turn), Its own motion (Drop in, Make it spin, Breathe);
  - node: Timing (Move all keys, Delete keys) - folded Place (Hangs under, Position, Turn), Its own motion (Drop in, Turns a
    second, Wobble, Make it spin, Make it orbit).
- [ ] **Step 2: Run it** - FAIL.
- [ ] **Step 3: Re-order** - move the existing fields (ids, `data-key`, `data-keyprop` kept) into these groups; the fold
  states stay remembered as `state.openGroups` remembers them now; the key row (`#key-row`) sits in Timing for every kind;
  the light card's "Clear its keys" becomes "Delete keys" (the owner retired Clear for Delete keys, #179).
- [ ] **Step 4: Run** the three page checks and `check_words.js` - all PASS. Commit.

### Task 5: The Composer's path (Models)

**Files:**
- Modify: `vfx_bench/public/index.html`, `app.js`, `composer_page.js`, `style.css`, `vfx_bench/composer_check.mjs`

**Interfaces:**
- Consumes: `setStep` (Task 2), the step bar's mode pair.
- Produces: `MODEL_STEPS` (app.js, the five Models steps of Global Constraints); `state.modelStep` (`"pick"` on entering);
  `setStep` serves both modes (the step bar shows the open mode's steps; `off-step` by the open mode's step).

- [ ] **Step 1: Write the failing steps** (`composer_check.mjs`):
  - "Models' bar": in Models the bar's buttons are Library, New, Save and build, Undo, Redo, Play in game, Stop in game, and
    `#comp-title` shows the project's title; there is no Duplicate and no Ship....
  - "Models' steps": the step bar shows Effects / Models (Models pressed) and the five Models labels; step 1 shows
    `#comp-pick-card` (`#comp-project`, `#comp-reload` "Reload from its file", `#comp-where`, `#comp-branch`); step 2 the
    kind's card (`#placeable-card` or `#mesh-card-c`) and `#guide-card`; step 3 `#part-card` and `#stage-card` (the Parts
    drawer open); step 4 `#variant-card`; step 5 `#comp-save-card` (`#comp-built`, `#comp-last`) and focuses
    `#composer-save`. The variant tabs show on the stage in every step.
  - "the part's card": `#part-card`'s head is the part's name with a "..." menu (`#part-drop` Drop it, `#part-duplicate`
    Duplicate, `#part-remove` Remove, moved into it), then Place (x, y, Height, Turn, Scale, Tilt x, Tilt y), Look (Tint,
    Texture, Its colour, Blend), then folded Shape (`#part-shape`), Colours (`#part-colours`), Texture motion
    (`#part-motion`), More (Note) - each fold shown only when it is today.
  - "Library in Models": the bar's Library goes to step 1.
  - "Effects and back": Effects with a project unsaved asks in the box (Task 1); Cancel stays in Models; Effects with
    nothing unsaved returns to the effect as it was (the effect's step as it was).
- [ ] **Step 2: Run them** - FAIL.
- [ ] **Step 3: Build it**: `#comp-card` splits into `#comp-pick-card` (data-steps "pick") and `#comp-save-card` ("save");
  `#comp-project` moves into `#comp-pick-card`; `#comp-new` stays in the bar labelled "New" (its title says New project);
  `#composer-save` stays in the bar ("Save and build"); `#comp-title` (text) where the effect's name is. `#guide-card`,
  `#placeable-card`, `#mesh-card-c` "model"; `#part-card`, `#stage-card` "parts"; `#variant-card` "variants". The words
  check's `KEPT` line for "Back to effects" goes (the label is gone).
- [ ] **Step 4: Run** `composer_check.mjs`, `browser_check.mjs`, `check_composer.js`, `check_words.js` - all PASS. Commit.

### Task 6: The hub's two entries - Effects and Models

**Files:**
- Modify: `common/hub_link.js`, `common/checks/hub_link_check.js`
- Modify: `hub/benches.js`, `hub/server.js` (the state's bench fields), `hub/public/hub.js`, `hub/public/hub.css` if needed,
  `hub/checks/paths_check.js`, `hub/checks/browser_check.mjs` (and its fake bench, `hub/checks/fake/`), `hub/README.md`
- Modify: `vfx_bench/public/app.js`, `vfx_bench/browser_check.mjs` (`--hub` part)

**Interfaces:**
- Produces: a message `mode` both ways. Hub to bench: `mode { id }` (`"effects"` or `"models"`). Bench to hub: `mode { id,
  steps }` - the mode it is in now and its steps, sent after every mode change (its own toggle or the hub's), and once
  after `ready` when it starts in Models. `HubLink`: `"mode"` in `TO_BENCH` and `TO_HUB`; `link.mode(id, steps)`;
  `on.mode(id)`.
- `hub/benches.js` vfx: `modes: [{ id: "effects", area: "Effects", makes: "Build and time an effect: particles, beams and
  lights.", path: <the five effect labels> }, { id: "models", area: "Models", makes: "Put a placeable or a spell mesh
  together from the game's parts.", path: <the five Models labels> }]`, its `area` "Effects" the rail's group heading.
  `hub/server.js` passes `modes` in `/api/state`.

- [ ] **Step 1: Write the failing checks:**
  - `hub_link_check.js`: `accept` takes `{ nwn5e: 1, type: "mode", id: "models" }` from the hub origin.
  - `paths_check.js`: for vfx, each mode's `path` equals the app's array - effects `HUB_STEPS`, models `MODEL_STEPS`.
  - `hub/checks/browser_check.mjs` (the fake bench answers `mode` with `mode { id, steps }`): the rail shows the group
    Effects with two entries, Effects and Models; Home shows a card per mode; clicking Models opens the same frame (one
    iframe for the bench) and sends `mode { id: "models" }`; after the bench's answer the header shows the Models steps and
    the rail marks Models; a bench that answers `mode { id: "effects" }` (it stayed) leaves the rail on Effects; the hash is
    `#vfx` / `#vfx/models` and reloading with `#vfx/models` opens Models.
  - `vfx_bench/browser_check.mjs --hub`: the hub's `mode { id: "models" }` opens the Composer and the bench sends `mode {
    id: "models", steps }` with the five Models steps; `mode { id: "effects" }` with the project unsaved asks in the box -
    Cancel sends `mode { id: "models" }`; the bench's own Effects/Models toggle sends `mode` too.
- [ ] **Step 2: Run them** - FAIL.
- [ ] **Step 3: Build it**: `hub_link.js` (the type, the shorthand, the handler); `app.js` (`on.mode` runs what the toggle
  runs; every mode change sends `link.mode`); `hub/server.js` (`modes`); `hub/public/hub.js`: a bench with `modes` builds
  its group heading and one rail entry and one Home card per mode (`data-bench`, `data-mode`), `openArea(id, mode)`, the
  bench's told mode `b.mode` (what the rail marks once known; the wanted one before), the header's area name and steps from
  the mode, the hash `#<id>/<mode>` for a mode other than the first; a `mode` message updates `b.steps` and `b.mode` and
  re-renders. `hub/README.md`: the message and the entries.
- [ ] **Step 4: Run** `node common/checks/run.js`, `node hub/checks/run.js`, `hub/checks/browser_check.mjs`,
  `vfx_bench/browser_check.mjs` (whole, `--hub` part included), `composer_check.mjs` - all PASS. Commit.

---

## After the tasks

The controller (not a task): every check of `check_all.py --list` for the tools (the page checks, the Node checks, the
hub's, common), then the final whole-branch review; then screenshots of each step for the owner, the Built note in
nwn5e-ee `docs/TOOLS-PLAN.md`, the test rows on the board (each with its `nwn5e_bench.bat` setup), and a local ff of
nwn5e-tools `main`.
