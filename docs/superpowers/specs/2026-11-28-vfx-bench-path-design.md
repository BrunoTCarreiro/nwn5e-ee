# nwn5e Bench stage 2 - the VFX Bench's path, hierarchy and words (#190)

2026-11-28. Stage 2 of the nwn5e Bench (stage 1's design: `2026-11-28-nwn5e-bench-design.md`, its rules in section 7).
The owner picked it ("then start with 1") after testing stage 1 (NB-1..4, NB-8 passed).

## Intent and why

The owner's complaint (2026-11-28) holds most for this bench: "there wasn't a clear path and options to do what each
bench was supposed to do, options are scattered all over the place without much of a hierarchical organization,
unlcear labels." The VFX Bench is the largest (about 31,000 lines) and the one the recon found most scattered: a bar
that mixes file actions, the effect's settings and game actions; a panel that swaps between unrelated cards when
something is selected; the same thing named two ways ("beat" and "emitter"; "Copy" and "Duplicate"; "Reload" for two
actions; "Yours" for three lists); management buttons above contents; long notes; blocking browser dialogs.

Stage 2 gives it what the Spell Bench got in stage 1: one numbered path, each step's controls together, essentials
first and the rest folded, a thing's management in one menu beside its name, one-line notes with a "?", the
glossary's words - for both of its modes (effects, and the Composer).

## What must not change (the owner's own decisions; the recon's record)

- **The preview is always visible, and timing comes first** (2026-11-15: "the previews shoudl always be visible,
  organizing timing for the effects/attacks or major motions for the mocap should be first and foremost"; "there has
  to be a way to keep the preview panel in view while the I change setting in the emitter panel"). The stage and the
  timeline stay on screen in every step.
- **The timeline's shape** (#179, 2026-11-21/22): three sections (start, loop, end); name tags that select their row,
  an eye on beats and copies only, the fold arrow left of the tag, the selected tag inverted, nodes first; keys as
  diamonds ("Key what you see": automatic keys, Move all keys); the bar is an emitter's timing.
- **Copies added together share one row; selecting a group edits what they share** ("1.A"); undo for every change
  ("2.A").
- **Build from parts adds nothing until the owner asks** (d50fff4: "there needs to be an action by the user 'new
  emitter' or something before a new effect is added"); after Add the card keeps driving what it added, and Play in
  game warns about a mix still being tried (#163, "A plus the warning").
- **New and Duplicate** keep their meanings ("a 'new' button that creates an empty effect"; Duplicate: "using an
  existing effect as the base for a new effect ... that you can change the name of").
- **The Composer is a mode of the VFX Bench, not a separate bench** ("go with A and those outputs"); its kinds
  (Placeable, Spell mesh), the guide circle, per-part colours, back faces hidden.
- **Lights' own timing; flicker applies live** (no Apply).
- Every behaviour, file and check result stays: this is a re-organisation and re-wording.

## Goals

- The effect mode as a path: **1 Pick or start · 2 The effect · 3 Its parts · 4 Try it · 5 Save** (Ship is in the bar
  beside Save, as in the Spell Bench). The timeline (timing) is under the stage in every step.
- The Composer as its own path: **1 Pick or start · 2 The model · 3 Its parts · 4 Variants · 5 Save and build**.
- One panel per step; a selected part's card in step 3 in a fixed order (its name and menu, Timing, Look, then the
  rest folded) - the panel never swaps to unrelated cards.
- No browser dialogs anywhere in the bench (the in-page box everywhere).
- The words: one per idea, in `common/words.md`, decided with the owner where they are the owner's.

## Non-goals

- New effect features; changes to the timeline's look or behaviour; the Mocap and Recipe benches; a separate
  Composer bench (the owner rejected it).

## Approaches

1. **Re-organise the page in place (recommended, the Spell Bench's way).** The same app code, its cards regrouped
   into steps, menus and folds, words changed, the checks updated. Low risk; every feature keeps working.
2. **Rebuild the VFX page on a new layout.** Cleaner in the end, but at 31,000 lines it would stop all VFX work for a
   long time and risk what is tested. Not worth it for a re-organisation.

## The design (approach 1)

### The bar
`[Library]  <effect name>  ...  [New] [Duplicate] [Save] [Ship...] | [Undo] [Redo] | [Play in game] [Stop in game]`
- The effect's own settings (Type, Seconds) leave the bar for step 2. The Composer button leaves the bar: the mode is
  switched from the step bar's start ("Effects | Models", below) and from the hub.
- Ship... (hub only, as in the Spell Bench) offers the jobs the effect can use (a beam, an area) and otherwise says
  shipping it is Claude's.

### The step bar (the panel's top)
`Effects | Models` (the mode), then the mode's steps. Effect mode:
- **1 Pick or start** - opens the Library drawer (Saved, nwn5e, Game, Areas; search) with New and Duplicate.
- **2 The effect** - the whole effect: Type (Stays on / Plays once / Beam), Seconds (how long Play in game shows it),
  On the character's, Turns with the character, Animation lengths (start / loop / end), Camera shake (after, for),
  Sound (Hear it); a beam's From and Far end when it's a Beam; an area's settings when an area is open (with its
  slots - "Edit its effect"). More: Permanent (until Stop), the draft text.
- **3 Its parts** - one list of what the effect is made of, grouped: Emitters (each with its copies), Lights, Meshes,
  Nodes; **+ Add** with Emitter from parts / Plain emitter / Light / Mesh / Node / Wind. Selecting a part (here or on
  the timeline) shows its card below the list:
  - its name, and a "..." menu with Copy, Remove, Move up, Move down (and for an emitter: Keep its look as yours);
  - **Timing** (starts after, on for, its time, Move all keys, Delete keys);
  - **Look** (an emitter: particle, texture, colour, size, opacity; a light: colour, radius, brightness, flicker; a
    mesh: tint, fade);
  - then folded: Emission, Motion, Its own motion, Kind, Point to point, Lightning (an emitter); position and turn
    (a light, a mesh, a node).
  - "From parts" (today's Build from parts) opens from + Add (and from an emitter's menu: Change its look from parts),
    with its chips and "Try it in the preview"; it never adds by itself.
- **4 Try it** - the preview's options (Loop, Walk, Figure, Backdrop, Soft particles, Speed) and the budget line;
  Play in game / Stop in game are in the bar (the hub's own buttons in the hub).
- **5 Save** - Save, and what Save writes (where, the row it gets for the Spell Bench).

Models (the Composer): **1 Pick or start** (the project list, New project), **2 The model** (the kind's card and the guide),
**3 Its parts** (the Parts drawer - Placeables, Items, Mine, Shapes - and the selected part's card: its name and menu;
Place - position, height, turn, scale, tilt; Look - tint, texture, colour, blend; then folded: the shape's settings,
colours, texture motion), **4 Variants** (the variant tabs, Copy the previous one in), **5 Save and build**.

### The hub
The hub's Effects area gets the two modes as its entries: **Effects › Effects** and **Effects › Models** (one bench,
its mode chosen by the entry), with each mode's steps in the header. (The owner's choice below.)

### The words (into `common/words.md`)
- **Emitter** - what makes particles; **a beat** - a row on the timeline (an emitter or its copies, a light, a mesh).
  (The owner's choice below: both are the owner's words.)
- **Copy** - another copy inside the effect (a beat's copy); **Duplicate** - a new effect (or project) from this one.
- **Library** - the list of effects to open; its tabs **Saved** (yours, saved), **nwn5e**, **Game**, **Areas** (was
  "Yours"); the Composer's parts tabs **Placeables, Items, Mine, Shapes** (was "Yours").
- **Re-read the list** (was "Reload" on a list) / **Reload from its file** (was "Reload" on a project).
- **From parts** (was "Build from parts" / "Its look, from parts"); **Emitter from parts** (was "+ new beat"),
  **Plain emitter** (was "+ plain emitter").
- The emission chip "Beam to a target" becomes "Line to a target" ("Arc to a target" stays), so "Beam" means only the
  effect type.
- Notes: one line, the rest behind a "?".

### No dialogs
Every `confirm` (the recon's list: leaving an unsaved area or effect, replacing or removing your part, the
project-changed and reload questions) becomes the in-page box (`#choice-box`), outside the hub too.

### Checks
- The VFX Bench's page check (172 steps), beam check (14) and Composer check (116) updated for the moved controls and
  words, keeping what each step proves; new steps for the path (each step shows its panel; a selected part's card
  order; "+ Add"'s menu; no dialog anywhere).
- The hub's paths check and guide labels for both modes; the Spell Bench's words check pattern for the VFX Bench.

### Stages inside this stage
1. The bar, the step bar and step 2 (the effect), the words, no dialogs.
2. Step 3 (its parts: the list, + Add, the part card's order) and step 4.
3. The Composer's path; the hub's two entries.

## Claude's calls (from the builder check)

- **From parts never adds by itself** (the owner's d50fff4): "+ Emitter from parts" under the timeline (and + Add's
  entry) opens From parts in step 3, with Try it in the preview; only its **Add as a new emitter** adds, at the
  playhead. A double-click in a row opens From parts at that time. After Add, the new emitter's card shows with its
  From parts choices inside its Look group, still driving it (#163, "A plus the warning").
- **Models' bar:** Library opens the project list (step 1); no Duplicate and no Ship... there (a project copy would be
  a new feature; Save and build is its ship). New is New project.
- **Step 5** only says how an effect gets a row for a spell (the Spell Bench's Edit in VFX Bench makes it); no new
  cross-bench work.
- **The Composer's variants:** the variant tabs stay on the stage in every step (parts belong to the variant shown);
  step 4 holds the variant's card (name, Copy the previous one in, Remove); step 2 is **The model** - the kind's card
  (a Placeable's row, use point, walk; a Spell mesh's names) and the guide; "On the stage" sits with the parts in
  step 3. The Composer's path: 1 Pick or start, 2 The model, 3 Its parts, 4 Variants, 5 Save and build.
- **An open area:** step 2 shows the area (name, shape, size, its slots with Edit its effect) and, under it, the
  settings of the slot's effect being edited; step 3 edits that effect's parts - as today, regrouped.
- **Loop and Speed stay with the transport** (Restart, Pause, Key) under the timeline - timing first; step 4 holds
  Walk, Figure, Backdrop, Soft particles and the budget line.

## Left to the builder
- The look; the exact order of fields inside a fold; one-line notes' wording (within the glossary).

## The owner's choices

*Decided (owner, 2026-11-28: "approved, go with your recommendations"): both as recommended - an emitter makes particles, a beat is any row on the timeline; the Composer is its own hub entry, Effects › Models.*
1. **"Beat" and "emitter"** (both yours): **(recommended)** emitter = what makes particles, beat = any row on the
   timeline; the add buttons say what they add ("Emitter from parts", "Plain emitter", "Light", "Mesh"). Or: one word
   for both (say which).
2. **The Composer in the hub:** **(recommended)** its own entry, Effects › Models (still one bench, a mode); or
   reached only from the VFX Bench (Effects | Models at its step bar's start).
