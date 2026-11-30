# Handoff: the Wizard (#47), builds 1c and 1d

Written 2026-11-30 at local `main` dfc746ca (0.99.164 installed). The owner's go: "write a handoff here for a new
session to start the wizard build 1c and 1d". That is the go for both builds; the pick for every question is already
recorded (below). Build them on the lean path (CLAUDE.md "Working lean"), with no brainstorming or plan file.

## Read first

- CLAUDE.md: the whole process (issues, the board, the test board, worktrees, "Needs you", versions).
- docs/PLAN.md, "The 2024 Wizard (#47)" (around line 2696): the brief, the decisions, and builds 1a, 1b and #202.
- `gh issue view 47 --repo BrunoTCarreiro/nwn5e-ee --comments`.
- SRD 5.2.1 Wizard, pp. 77-79, and the Evoker, p. 82. Use SRD wording only; no Player's Handbook text in public places.

## The decisions that cover these builds (owner, 2026-11-29: "Wizard first, A on all")

- **Q1 A:** Part 1 is levels 1-6, in builds 1a-1d:
  - **1c:** NWN's features out, and the `!features` rows.
  - **1d:** Evocation Savant, Potent Cantrip and Sculpt Spells.
  - Part 2 (levels 10-20) comes later; don't start it.
- **Q4 A (1c):**
  - Scribe Scroll becomes NWN-only. Scribing comes later, as SRD crafting for any caster (SRD 5.2.1 p. 103).
  - Summon Familiar is out for Wizard levels; Find Familiar (#39 4c) replaces it.
  - A specialist becomes a generalist, with no opposition-school ban.
  - NWN mode keeps all of them.
- **Q6 A (1d):**
  - **Evocation Savant:** extra Evocation-only picks on the level-up Spells page. Two of level 2 or lower at Wizard 3, then one at each new slot level: 5, 7, 9, 11, 13, 15, 17.
  - **Sculpt Spells:** automatic. The chosen creatures are the party and the friendly creatures the caster sees in the area, 1 + the spell's level of them, nearest first.
- **Faithful only.** Evoker features have no NWN counterpart. NWN mode keeps NWN's Wizard.

## Already built (don't redo)

- **Spellcasting (#36):**
  - the Spellbook item;
  - the Prepare spells window;
  - the level-up Spells page (prepare_spells.cpp Parts 3b-1 and 3b-2: a Wizard's picks go into its book).
- **No School step in faithful:** chargen_ui.cpp, about line 440 (`no_school`).
- **The Evoker named at 3:** rules/class_features.cpp `SubclassName`, from CM10.
- **Find Familiar:** #39 4c.
- **Ritual rules:** #38.
- **Build 1a, 0.99.157:** Arcane Recovery and Memorize Spell (rules/wizard.*, core/rules_wizard.cpp).
- **Build 1b, 0.99.158:** Ritual Adept and copying a scroll's cost.
- **#202, 0.99.163-164:** after a Short Rest the window shows only what can change. Accepted 2026-11-30.

## Build 1c: NWN's features out, and the `!features` rows

Follow the Cleric's 1c (#42; see PLAN.md, and grep "#42 1c"):

1. **The `!features` rows.** rules/class_features.cpp has a table per class (Fighter(), Barbarian(), Rogue(), Monk(), Cleric()) chosen in `ClassFeatures2024`; the Wizard has none yet. Add `Wizard()` for levels 1-20, each row with what nwn5e does:
   - Spellcasting: built.
   - Ritual Adept, Arcane Recovery, Memorize Spell: built.
   - Scholar: SK2.
   - Wizard Subclass at 3: the Evoker.
   - Evocation Savant, Potent Cantrip and Sculpt Spells: "not yet" in 1c, then "built" in 1d.
   - ASIs, Epic Boon (#16) at 19.
   - Spell Mastery, Signature Spells, Empowered Evocation, Overchannel: Part 2, not yet.

   Check the expected rows with the Cleric's test (grep `ClassFeatures2024` in tests/rules).
2. **NWN's Wizard feats out in faithful.** Add their ids to `rules::NwnOnlyClassFeats` (rules/class_features.cpp, about line 390), with names in `NwnOnlyClassFeatName`. rules_features.cpp's sync takes them off characters in faithful, and NWN mode gives them back. The ids:
   - Scribe Scroll and Summon Familiar: from cls_feat_wiz.2da / feat.2da. Find them in the game data and don't guess.
   - The specialist school's feats or effects, if any.

   Careful: a feat id other classes also get (Summon Familiar is the Sorcerer's too) needs the Monk-style per-class rule (`NwnOnlyMonkFeats`: only from characters with that class's levels). The Sorcerer isn't converted yet (#46), so decide this by the rule and note it.
3. **The specialist.**
   - **A new faithful character** has no School step already.
   - **A saved specialist (a pre-nwn5e character):** make it a generalist in faithful (no opposition ban): the school field read as General, or the engine's ban check hooked. Find where NWN applies the ban (CNWSCreatureStats school, the spells known filter) and keep the smallest change that works.
   - Log one line per character changed.
4. **Familiar.** In faithful the Wizard's Summon Familiar radial entry and feat go; Find Familiar is the way. Check a Wizard with an existing NWN familiar (a saved one) doesn't break.
5. **Tests:**
   - unit tests for the rows and the list;
   - mutations;
   - `!test` profiles (grep data/tests/*wizard*.txt; there's a Wizard 3 `ritualwizard`; add a level-up or a saved-specialist profile if needed);
   - test rows as steps (CLAUDE.md "The test board").

## Build 1d: the Evoker's level 3 and 6

1. **Evocation Savant (Wizard 3, the Evoker).**
   - Two free Evocation spells of level 2 or lower go into the book at 3, then one free Evocation spell at each new Wizard slot level.
   - Q6 A: as extra picks on the level-up Spells page, restricted to Evocation (spells.2da School "V").
   - Look at how prepare_spells.cpp counts the page's new places (Part 3b-1, `HasEmptyPlaces`, `MoveWizardBook`) and add the Savant's places, Evocation only. A character who levelled past 3 before this build should get its missing picks at its next window.
   - A pure rule in rules/wizard.*: `EvocationSavantPicks(wizard_level)` and the school filter, with tests.
2. **Potent Cantrip (Wizard 3).** When the Evoker casts a damaging cantrip at a creature and misses the attack roll or the target succeeds on the save, the target takes half the cantrip's damage but no other effect.
   - Find nwn5e's cantrip damage paths: rules/cantrips.h, rules_spell_attack.cpp (the spell attack roll) and the saves in rules_spells2024.cpp / the cantrip scripts.
   - Note that a cantrip refused by #201's Total Cover (`SpellAttackRefusedByCover`) is no attack, so no half damage.
3. **Sculpt Spells (Wizard 6).** On the Evoker's Evocation spells that affect creatures it can see, 1 + the spell's level of them, chosen automatically (Q6 A), automatically succeed on the save and take no damage where a success would take half.
   - The chosen are the party, then friendly creatures seen in the area, nearest first.
   - Area saves run through nwn5e's save roll (rules_save_roll.cpp) and the spells2024 area code. Fireball, Shatter, Burning Hands and Lightning Bolt are the test cases.
   - Look at Spirit Guardians' "unaffected" handling (PLAN.md B2-1) for a pattern.
   - Log each sculpted creature once per cast.
4. **Texts:** generated player texts go in data/text/en.txt marked `generated`; regenerate docs/TEXT-REVIEW.md with `scripts/text_review.py`.

## Process reminders (this session's lessons)

- **Versions** (CLAUDE.md step 4, decided 2026-11-30): a feature install bumps the minor, so 1c is **0.100.0** and 1d 0.101.0 (or one install, 0.100.0, if both land together). Fixes bump the patch.
- **Worktrees:** `python -I scripts/stage_worktrees.py new <name>`, then EnterWorktree with the path (after `cd` into nwn5e-ee's main checkout). In a worktree, run one plain git command per call; the guard refuses compound commands (write a python script to a file, then run it). Finish with ExitWorktree keep, `land`, `drop`.
- **Test and build:**
  - Tests: `cmd //c "set NWN5E_PRIVATE=<main>\private&& <wt>\test.bat"`.
  - Build: add `set NWN5E_TOOLS=...\nwn5e-tools&& set NWN5E_OUT=<job tmp>\scratch_build&&` (one reused scratch folder).
  - Install only when `tasklist` shows no nwmain.exe. Use the launch-check script from the memory note "launch check and install steps"; a background `while tasklist | grep -qi nwmain; do sleep 20; done` waits for the owner to close the game.
- **One review per task,** by an agent that runs test.bat and build.bat; fixes go back to the author by SendMessage. Use Opus for rules or engine C++.
- **Test rows:**
  - Write them as steps, one per line, and self-contained (Install, New Game - Test Grounds, `!go`, `!test <profile>`).
  - Add them with `tests_board.py add`, then `export` and commit docs/tests.csv from a worktree.
  - The owner runs them in the test runner (it reads the board).
  - A `!test` rebuild rest leaves no Long Rest's change open now (0.99.164).
- **Don't touch** the owner's uncommitted files in the main checkout: data/tests/barbarian.txt and tools/data/composer/*.json.
- **The owner pushes;** never push.

## Open tests waiting on the owner (not this stage's)

HUB-1, RUN-1 to RUN-3 and VXT-1 to VXT-4 (the benches), plus #39's older rows: `python -I scripts/tests_board.py list open`.
