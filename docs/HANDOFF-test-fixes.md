# Handoff: the failures the test runner found (2026-11-29)

For a fresh session. The owner asked (2026-11-29): "write a handoff for the fixes". The owner's results for these tests
sat in the test runner's workbook until 2026-11-28 (#192). They are now on the board:
- **Failed:** KB-2 to KB-9, CV3-5 to CV3-7, SW9-12 and SW9-15.
- **Open, with the owner's words:** KB-1 and DT-6b.
They are also on #39, #166 and #9. Each failure below is a feature already built and tested once. The test rows say
what should happen, so this is the **lean path** (CLAUDE.md "Working lean"): no design pass. For each fix: reproduce,
fix, unit tests (+ a mutation check of the new rule tests), one review, launch check, install, retest rows.

**State at handoff:**
- nwn5e-ee `main` 562adc3 and nwn5e-tools `main` 1b998d7, both local, not pushed.
- The game has 0.99.154 installed.
- `build\nwn5e.log` holds only the owner's last session. The logs of these runs are likely gone, so reproduce first.

## Fix 1 - Kept bodies: the body disappears (#39, KB-1 to KB-9, written for 0.99.151)

- **The owner:** KB-1 "Body disappears. Loot is correct"; KB-2 to KB-9 "Fail" (no words).
- **Expected (KB-1):**
  - About 5 s after death the Remains bag appears where the creature lies, and the body stays beside it.
  - The log has `kept where it fell (area 0x...: 1 of 40)` and `its bag (SpawnBodyBag: N droppable items noted, ...)`.
- **One cause, most likely.** KB-2 to KB-9 all need the kept body: Revivify within the minute, after the minute, leave
  and come back, the cap, a module removing or keeping the body, save and load. Fix KB-1 first; then retest all nine.
- **Code:**
  - `src/core/rules_body_keeping.cpp`, `src/rules/body_keeping.h` (the rules and their unit tests);
  - `src/core/rules_dying.cpp` (the death path);
  - `src/core/test_commands.cpp` (`!bodies`).
- **Plan:** docs/PLAN.md, the kept-bodies notes (search "kept bodies", around line 4000-4215: keeping, the bag, letting
  go by `SetIsDestroyable(TRUE, ...)`, the cap, loading a save).
- **First look:** reproduce KB-1 (Test Grounds; `!go field`; `!test guardiancleric`; `!spawn nw_orcb loot`; kill it).
  - No `kept where it fell` line: the keep never ran.
  - The line is there: something removes the body afterwards (the engine's decay order, the bag spawn, a destroy).

## Fix 2 - A hidden character is never found or heard (#166 CV3-5 to CV3-7, written for 0.99.127; #9 SW9-12 and SW9-15, written for 0.99.125)

**The owner:**
- CV3-5 "passive perception was not enough to see me?" (expected: the feet only, no cover; you're found).
- CV3-6 "passive perception 1, I stay hidden".
- CV3-7 "stays hidden again".
- SW9-12 "somehow they can't hear me?".
- SW9-15 "Skeleton never sees me, even 2 meters in front of them".

**The common thread:** a guard never finds a hidden character, even with no cover, so the search (Stealth against
passive Perception, hearing) looks at fault, not the cover. The rows were written for 0.99.125 and 0.99.127, but the
owner ran them by 2026-11-26 on a later build. A change since may be the cause: check `git log` on the files below
from 0.99.125 on (the light gem, the cones cut at walls, darkvision).

**SW9-15 may be half expected.** Its row says the guard without darkvision "never sees you, even straight in front", in
the dark. The question is whether the skeleton should have darkvision: the SRD 5.2 Skeleton has Darkvision 60 ft. Read
the row's log line (`cone drawn - darkvision ...` or `no darkvision ...`) and where nwn5e takes a creature's
darkvision from (NWN's data; 2024 stat blocks are Phase 8, #66). If the skeleton's "no darkvision" is NWN data, say so
to the owner rather than change it alone.

**Code:**
- `src/core/rules_perception.cpp` and `src/core/stealth_watch.cpp` (the cones; the 2024 Stealth against passive
  Perception; line of sight; hearing and the investigate walk);
- `src/core/stealth_ghost.cpp`;
- `src/core/rules_cover.cpp` and `src/core/object_cover.cpp` (cover);
- `src/core/light_sources.cpp` (the cones' reach by light).

**Plan:** docs/PLAN.md around line 8104 ("Rows CV3-*") and #9's own sections and comments.

**Issue home:**
- CV3 belongs to #166 (open).
- #9 is closed (accepted). Per the process, a cause found for SW9-12 or SW9-15 gets a follow-up issue (`type:follow-up`,
  `area:stealth`), linked from #9 and #166. If it is one cause with CV3, put it on #166 and say so on #9.

## Fix 3 - An NPC's Vampiric Touch never uses Again (#39 DT-6b, written for 0.99.152)

- **The owner:** "Doesn't seem to be doing Vampiric Touch: Again". DT-6b is itself the retest of DT-6, whose repeat
  hadn't run either.
- **Expected:**
  - About once a round the log says `Vampiric Touch: Again by chance (...%): d100 N - used, its action this round` (or
    `not this round`), and on "used" rounds a second touch.
  - Out of reach: `Again not tried this round - the creature it attacks is beyond its reach`.
- **Code:** `src/core/rules_spells2024.cpp` around 7173-7221. That is the NPC's Bonus Action repeat by chance:
  `rules::NpcBonusRepeatChance`, the "fighting" condition (that flag or an attack target), and the log line at 7221.
  Also `src/rules/spells2024.cpp` and `.h`.
- **Plan:** docs/PLAN.md around line 4516 (DT-6: the repeat didn't run; the orc did nothing for its first four
  `!castat 188`).
- **A clue:** Call Lightning's NPC Again passed (CL-7b, same mechanism), so compare the two spells' hook-up (the
  touch's reach check, how `!castat 188` gives the spell to the melee orc). Reproduce DT-6b (Test Grounds; `!go field`;
  `!test drainwizard`; `!spawn nw_orca`; `!castat 188`) and look for any `by chance` line at all.

## The owner's notes on passed tests - not fixes

Recorded on #39, #166, #9 and #186. Each is a possible follow-up; none is decided. Ask the owner before building any.
- **FB-1:** "Crates did not catch fire. Flames on the bookshelf should be made more visible".
- **SGP-2 (Spirit Guardians picker):** "only as many slots as there are characters nearby?".
- **CV4-1 and CV4-2:** should Half Cover under a table, or Three-Quarters behind a crate in bright light, hide you?
- **CV4-3:** "the occlusion cones should extend further out".
- **SW9-18:** "trees are treated as being a bit too wide".
- **HE-1f:** Silent Image's Move "casting needs to change".
- **HE-1e:** "the setup for this test is irrealistic"; SW9-7: "very hard to get the ear to show".
- **BP-1:** "looks like just one beam".

## How to run the stage

- **Worktrees:** `python -I scripts/stage_worktrees.py new test-fixes` (both repos from local main; EnterWorktree after
  `cd` into nwn5e-ee); `land` and `drop` at the end.
- **Order:** Fix 1, then Fix 3 (both small, both #39), then Fix 2 (the widest). One commit per fix, naming its issue.
- **Checks before "built":** `test.bat`; a mutation check of each new rule test (recompile only the mutated file); a
  launch check (close the game after, check it's gone); install by the game session's flow. The flow: `kVersion` once
  per install; build to the one scratch folder; install only when `nwmain.exe` isn't running; back up the logs.
- **Tests:** new retest rows with the new version (e.g. KB-1b), each self-contained (its `!test` profile, `!spawn`, Test
  Grounds spot). The old row becomes Superseded, its note naming the retest. Then `export` and commit
  `docs/tests.csv`. A Built comment per issue (version, what changed, files, the matrix); `needs-test`.
- **Never auto-advance:** after these three, the owner picks. Their last list: the caster classes' 2024 conversions
  (Phase 4, #41-#48) or creatures to 2024 stat blocks (Phase 8, #66-#69); #33 and #125 wait on their decisions.
