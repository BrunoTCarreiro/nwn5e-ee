# Handoff: the caster classes, Phase 4 (2026-11-29)

For a fresh session. The owner (2026-11-29, remoting): "Start caster classes". That means Phase 4's class
conversions, #41 Bard, #43 Druid, #44 Paladin, #45 Ranger, #46 Sorcerer, #47 Wizard and #48 Warlock. #42 Cleric is
done and accepted, and it is the template.

**State at handoff:**
- nwn5e-ee `main` is 5c096bc and nwn5e-tools `main` is 1b998d7, both local and not pushed.
- The game has 0.99.156 installed.
- Open tests waiting for the owner, from the last stage (docs/HANDOFF-test-fixes.md): KB-1b to KB-9b, DT-6c,
  CV3-5b to CV3-7b, SW9-12b, SW9-15b. If the owner reports results, record them (`tests_board.py set`) before
  anything else.

## What exists already

- **Spell slots and preparation (#36, accepted):** the 2024 slots, cantrips, the prepared counts, upcasting and the
  combined multiclass pool. Also the Prepare spells window. See docs/PLAN.md "Phase 4 — Spellcasting" (line ~134) and
  `rules::SpellSlots2024` / `PreparedSpells2024` / `SpellGain2024`.
- **The spells (#39, open):** SRD 5.2 spells rewritten level by level for every class. Levels 1-3 are built (the
  builds 1a-4d, level 2's 1a-1b and level 3's 1a-2); the class briefs keep only their features. Spells are
  not part of this stage unless a class feature needs one (Vicious Mockery for the Bard: decided A on 2026-10-19; see
  #41's body and PLAN.md line ~141).
- **The Cleric (#42) as the template:** PLAN.md "The 2024 Cleric (#42)" (line ~2614), src/rules/cleric.{h,cpp},
  src/core/rules_cleric.cpp, the Cleric's rows in `rules::ClassFeatures2024` (src/rules/class_features.*).
  - Brief questions: Q1 parts (features of levels 1-7 first, then a part per spell level), Q2 choice features as
    served feats in the bonus list with a bonus slot, Q3 2024 against NWN where they differ, Q4 the button (a menu on
    an existing radial entry, its uses on the resource panel).
  - The owner answered "A on all".
- **Test profiles** for casters are in data/tests: level1bard, cantripbard, conditionbard, masshealbard;
  level1sorcerer, level2sorcerer, cantripsorcerer, breathsorcerer, drainsorcerer; cantripwizard, level2wizard,
  firewizard, counterwizard, illusionwizard, listwizard, familiarwizard, diskwizard, drainwizard; level1paladin,
  level2paladin, radialpaladin, revivepaladin; level1ranger, reviveranger; areadruid, bladedruid, cantripdruid,
  radialdruid.
- **The non-caster classes (Phase 3)** are the pattern for martial features: PLAN.md "Phase 3 — the non-caster
  classes (CM9)" (line ~5176): Barbarian, Monk, Rogue, and the Fighter's.

## The stage

This is open design: each class needs the owner's decisions. So it is the brief-first path, not the lean build path.
CLAUDE.md "Working lean": brainstorming then writing-plans, once per epic. A class's brief is its decision pass, as
Cleric's was.

1. **Which class first.** My pick for the owner is **Wizard (#47)**:
   - its spells are the most built (eight test profiles);
   - its features are compact (SRD 5.2.1: Spellcasting with a spellbook, Ritual Adept, Arcane Recovery, Scholar,
     Memorize Spell, Spell Mastery, Signature Spells; the Evoker its one SRD subclass);
   - nothing structural is missing.

   Then Sorcerer, Bard, Druid (Wild Shape is the big one), Paladin and Ranger (half casters, with Phase 3's martial
   pieces). Warlock comes last: see below. Ask once, and give the pick.
2. **The brief** for that class (CLAUDE.md "An issue's life" step 2): what the 2024 class has (SRD 5.2.1 only, never
   the private layer's PHB text), how NWN has it now (classes.2da, cls_feat_*, the engine's own features), the
   questions with options and a recommendation, batched in one "Needs you" block. Read the SRD 5.2.1 class text.
   Rules questions mean the 2024 versions (memory: answer from SRD 5.2, not NWN's data).
3. **On the owner's picks:** record them in PLAN.md (quoted, dated) and on the issue; then build part by part as
   Cleric did. Each part: rules in src/rules with tests and a mutation check of the new rule tests (recompile only the
   mutated file); one review by a reviewer that runs test.bat; launch check; install (`kVersion` once per install);
   test rows on the board, each self-contained (its `!test` profile, `!spawn`, the Test Grounds spot), grouped by
   class, actions through the quickbar or radial rather than `!` commands; a Built comment; `needs-test`.

## Things known to need a decision

- **Warlock (#48):** NWN:EE has no Warlock base class. It means a new class row (classes.2da, its tables, a class
  feat list, a spell list and Pact Magic: slots that all share one level and come back on a Short Rest). #36's slot
  code has no Pact Magic. Brief it last, and say in the brief how big it is.
- **NWN's own class features** that the 2024 class lacks (for example the Sorcerer's familiar, the Bard's songs,
  the Druid's animal companion and shapes): keep them, remove them in faithful mode, or fold them in. Cleric dropped
  its domains in faithful mode (CM9).
- **Subclasses:** SRD 5.2.1 gives one per class (College of Lore, Circle of the Land, Oath of Devotion, Hunter,
  Draconic Sorcery, Evoker, Fiend Patron). NWN's existing class choices (Sorcerer and Wizard schools, the Ranger's
  favoured enemy) need an answer.
- **Every rule has two modes** (faithful 2024 and NWN). New features with no NWN counterpart are faithful only.
- **The NWN-mode tests rule:** never ask the owner to switch a rule to NWN mode for a test.

## Pointers

- CLAUDE.md (process, gh commands, the test board); docs/CHARGEN.md (creation); docs/PRIVATE-LAYER.md (what stays
  private).
- Worktrees: `python -I scripts/stage_worktrees.py new <name>` (both repos from local main; `cd` into nwn5e-ee
  before EnterWorktree); `land` and `drop` at the end. In the worktree, test.bat and build.bat run by full path with
  `NWN5E_PRIVATE=<main checkout>\private`.
- Never auto-advance. After the first class's brief, wait for the owner's picks; after a class is built, the owner
  picks the next one.
