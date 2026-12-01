# Handoff: the Wizard (#47) after 0.100.0 - its tests, then Part 2

Written 2026-12-01 at local `main` (0.100.0 installed, builds 1c and 1d). The next stage starts from the owner's
results on the 0.100.0 rows; Part 2 (levels 10-20) waits for the owner's go ("Never auto-advance", CLAUDE.md).

## Read first

- CLAUDE.md (the process: issues, the test board, worktrees, "Needs you", versions - a fix bumps the patch: 0.100.1).
- docs/PLAN.md, "The 2024 Wizard (#47)": the decisions (Q1-Q7, all A) and "Built 0.100.0".
- `gh issue view 47 --repo BrunoTCarreiro/nwn5e-ee --comments`: the Built 0.100.0 comment and its caveats.

## What 0.100.0 built (where)

- **1c:** `!features` rows (rules/class_features.cpp `Wizard()`); Scribe Scroll 945 / Summon Familiar 303 off Wizard
  characters (rules::NwnOnlyWizardFeats, core/rules_features.cpp's sync; cls_feat_wiz.if_classfeat2024.txt); a saved
  specialist a generalist (rules::WizardSchoolSync; CNWSCreatureStats::GetSchool / SetSchool, recon in ee_layout.h;
  record nwn5e_wizard_school); Find Familiar lends feat 303 to the engine's SummonFamiliar (core/rules_familiar.cpp);
  `!test` key `school`.
- **1d:** Evocation Savant (rules/wizard.* EvocationSavantPicks ... ProfileSavantTaken; record nwn5e_savant_taken;
  core/spells_page.cpp's page count, title and Evocation-only offer; core/prepare_spells.cpp's Spellbook tab; `!test`
  key `savant`); Potent Cantrip (rules/evoker.*, core/rules_cantrips.cpp: n5c_missed, Cast's last loop); Sculpt Spells
  (rules::SculptedCreatures, core/rules_spells2024.cpp SculptedTargets in FromCaster, Shatter, Fireball, Lightning
  Bolt).
- Profiles: specialistwizard, evokerwizard, savantwizard, savantwizard6.

## Open tests (the owner's)

WF-1 to WF-4, PC-1 to PC-3, SS-1 to SS-3, ES-1 to ES-3 (`python -I scripts/tests_board.py list open`). Things to watch
in the logs when the owner says "check the logs":
- ES-1: a line "a Wizard's level-up page that isn't the player character's" means spells_page.cpp's PageSavant player
  check (the client creature found by id | 0x80000000) missed the player.
- WF-3: if the level-up page still hides Illusion, the client's school didn't follow the server's (the recon said the
  object update carries it - mask 0x1000); the fallback is a hook on the client's school read or resending the update.
- WF-4: a "no familiar" line means SummonFamiliar needs more than feat 303.
- SS-x: the 'sculpted - no save, no damage' entries in the spells2024 line; allies far away count as seen when in line
  of sight and not invisible.

## Known gaps (in the Built comment; candidates for follow-ups if the owner wants them)

- Acid Splash's served School is NWN's C (2024: Evocation): not sculpted.
- Potent Cantrip not on Sorcerous Burst, Produce Flame's Hurl or True Strike (multiclass only).
- Evasion doesn't make Potent Cantrip's half zero.
- NWN mode gives back the school but not the removed feats (X1).

## Next, in order

1. The owner's results: `tests_board.py set` each, fixes on #47 (0.100.x), retest rows superseding failed ones.
2. When the rows pass and the owner accepts: PLAN.md's acceptance line, rows Passed, close nothing yet (#47 is the
   whole Wizard) - remove `needs-test`.
3. Part 2 (Spell Mastery 18, Signature Spells 20, Empowered Evocation 10, Overchannel 14; Q7 A: window marks and an
   Overchannel radial button) only on the owner's go, from a fresh session.

## Don't touch

The owner's uncommitted files in the main checkout: data/tests/barbarian.txt, tools/data/composer/*.json.
