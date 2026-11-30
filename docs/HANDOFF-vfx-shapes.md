# Handoff: new base 3D shapes in the VFX Composer (#203)

Written 2026-11-30 at local `main` 98b260ce. The owner asked (2026-11-30): "give me another hand-off for adding new
base 3d shapes to the VFX composer". **Which shapes isn't decided yet:** #203 carries `needs-decision`. Start by asking
the owner, info first (CLAUDE.md "An issue's life" 2), then build on the lean path. This is tools-stream work: its
notes and decisions go in docs/TOOLS-PLAN.md, not PLAN.md.

## Read first

- CLAUDE.md: the process. The tools stream is now this same session's (one session since 2026-11-21).
- docs/TOOLS-PLAN.md, "## The Composer's shapes: the dome (2026-11-17, #39)" (about line 1860). It covers:
  - the calls, S1-S5, the owner's answers and the limits;
  - the S5 ruling;
  - the Top radius (TR) section (about line 2485): how a shape field is added, with "byte for byte" for the old shapes.
- The design: docs/superpowers/specs/2026-11-16-vfx-bench-composer-design.md, its "Addendum 2026-11-17: basic shapes"
  and "(b)".
- `gh issue view 203 --repo BrunoTCarreiro/nwn5e-ee`: the questions below, as filed.

## What exists

- **Six types** (`SHAPE_TYPES`, floatdisk.js line 654): dome, sphere, cylinder (Top radius), cone (point up), disc and ring.
  - Each is both-sided (inside first), with its base at z 0.
  - Mapping is Wrapped (Repeat around / up) or From above.
  - Colour, Opacity, Glow and Blend (Additive possible); Texture is Soft (`n5s_` + 12 hex of colour, generated, build output and never committed), None, or a library texture.
- **One implementation, nwn5e-ee `tools/data/floatdisk/floatdisk.js`:**
  - `SHAPE_TYPES`, `SHAPE_LABELS`, `SHAPE_KEYS`, `SHAPE_FIELDS` (a type's fields, the card's order), `SHAPE_INFO` (label, bounds, step, title), `SHAPE_FLAT`;
  - `shapeDefaults` (about line 721), `readShape` (746: refuses unknown types and fields), `cleanShape` (765: only non-defaults written);
  - `profileOf` (825) and `shapeModel` (892).
  - **Every shape is a turned profile:** a 2D outline (r, z, v) spun round the vertical axis. A torus or a capsule fits that path. A box, a cube, a line or a flat spell cone doesn't, and needs a second mesh path in `shapeModel` (faces, normals, UVs and the box lo / hi), feeding the same output.
  - The same file serves the page, reader.js, both generators and build_derived, so a new type reaches Save, Play in game, a placeable's .mdl and a spell mesh with no route change.
- **The page, nwn5e-tools `vfx_bench/public/`:**
  - composer.js: placing a shape sized to the guide, `cleanShapeOf` (metres fields to the millimetre from SHAPE_INFO's "(m)" labels, whole fields whole), and `liftOf` (flat shapes 2 cm up);
  - composer_page.js: the parts list's Shapes tab, its thumbnails, and the card built from SHAPE_FIELDS / SHAPE_INFO, each field one undo step and refused out of bounds;
  - view.js draws front faces only and tiles textures past 1, as the game does.
  - The card needs no change for a new type's fields if they're in SHAPE_FIELDS / SHAPE_INFO (S5's promise, held by TR).

## Questions to ask first (as on #203; recommend A)

- **Q1, which shapes:**
  - A: the SRD 5.2 areas of effect the Composer lacks, so spell areas can be shown as they are:
    - **Cube** (Thunderwave);
    - **Line** (Lightning Bolt: a long, narrow box from its start);
    - a **flat Cone** from its point (Burning Hands, Cone of Cold; the SRD's cone is as wide at its end as it is long).
  - B: A plus a general Box and a Torus.
  - C: the owner's list.
- **Q2, how an area shape sits:**
  - A: the Line and the flat Cone start at the part's point and reach forward (+y), so they read as cast from where they're placed. Their fields are Length, Width (the Line's), Height, plus Segments for the Cone. The Cube rests on the ground, centred, with a Side.
  - B: centred like the others.
- **Q3, faces:**
  - A: closed and both-sided, like the others, so you see it from inside and out.
  - B: open at the ground.
- **Mapping for the flat types:** state a default and ask only if unsure. Wrapped round the sides and From above on top is the obvious reading. A dome's soft "bright at the edge" look (S5's ruling) on a cone means brighter at its far edge.

Record the picks quoted, with the date, in TOOLS-PLAN.md (a new section after the TR one) and as a #203 comment. Then remove `needs-decision` and set the board to In progress.

## Building it

- **Worktrees:** `cd` into nwn5e-ee, then `python -I scripts/stage_worktrees.py new <name>` makes both repos' worktrees.
  - floatdisk.js and its checks are in nwn5e-ee; the page and its checks are in nwn5e-tools.
  - Do one repo's changes per EnterWorktree (cd into that repo's main checkout first).
  - In a worktree, run one plain git command per call: the guard refuses compound ones, so write a python script to a file, then run it.
  - Finish with ExitWorktree keep, then `land <name>` and `drop <name>`.
- **Line endings:** files are CRLF on disk. Use the Edit tool or python byte replacement, never `sed -i`.
- **Old shapes stay byte for byte.** The six types' models, .mdl text, drafts, written shapes and soft texture names must not change. Pin a few in floatdisk's check, as TR did.
- **Each new type gets:**
  - its fields with bounds and titles (plain words; see common/words.md in nwn5e-tools);
  - defaults never written;
  - `readShape` refusing other types' fields;
  - its mesh (faces out outside and in inside, by face and by signed volume, as TR checked);
  - From above UVs within 0..1;
  - its box (for the view buttons' frameBox);
  - the Composer's lift if it's flat.
- **Checks** (see the READMEs; each new check seen failing first, plus a mutation check of the new mesh code in a temporary copy):
  - nwn5e-ee: `node tools\data\floatdisk\check.js`, `node tools\data\floatdisk\check_build.js`, and `node tools\data\composer\check.js` / `check_build.js`;
  - nwn5e-tools: `node vfx_bench/check_composer.js` and `node vfx_bench/composer_check.mjs` (the browser walk: add a step per new type, as S5's otherShapes and TR's cylinderTopRadius did); `browser_check.mjs` should be unchanged.
- **Agents:** vfx_bench internals and mesh code are "hard", so use Opus. Give one type or one piece per agent, with a hand-back past about 150 tool calls; at most 2-3 at a time. One review that runs the checks; fixes go back to the author by SendMessage.
- **Bench UI rules** (memory, feedback "tool UIs"): numbered steps, folded extras, one word per idea (common/words.md), no browser dialogs.
- **No DLL change and no install** are expected: shapes are tools only, and the game sees a shape through the generators' meshes. If one is needed (draw order, transparencyhint), announce it first.
- **Don't touch** the owner's uncommitted files in nwn5e-ee's main checkout: `tools/data/composer/zotbord.json`, `tools/data/composer/zotruth.json` and `data/tests/barbarian.txt`.

## After building

- **#203's Built comment:** what changed, files, commits, the checks' before and after, caveats; then `needs-test`, and the board to Needs test.
- **Test rows,** written as steps, one per line, self-contained:
  - stream `animation`, version `nwn5e-tools <hash>`;
  - Setup: open the nwn5e Bench (nwn5e_bench.bat), then VFX Bench, Composer;
  - one row per new type (add, the card's fields, inside and out, Mapping), plus one Play in game row and one `!vfxarea <effect> 0.6 1 0` row like SHP-3 / SHP-4;
  - add them with `python -I scripts/tests_board.py add <csv>`, then `export` and commit docs/tests.csv from a worktree;
  - the owner runs them in the test runner.
- **Restarting:** the bench needs a restart (vfx_bench.bat, or the hub) to load the new page.
- **The owner pushes;** never push.

## Context

- Shapes started with Zone of Truth's dome (`n5_zotruth`, not yet shipped; Q5 "no, for now"). The owner's zotruth / zotbord compositions are drafts.
- The SRD area shapes would let later spells (#39's levels) show their areas exactly. That's the reason for Q1 A.
- Open tests on the board (not this stage's): `python -I scripts/tests_board.py list open`.
