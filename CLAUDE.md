# nwn5e-ee — how we work

D&D 2024 (SRD 5.2) for Neverwinter Nights: Enhanced Edition, as an x64 DLL
(README.md; the design and decisions: docs/PLAN.md).

## Tracking: GitHub issues

- Work is tracked in **GitHub issues** on `BrunoTCarreiro/nwn5e-ee` and the
  **nwn5e board** (https://github.com/users/BrunoTCarreiro/projects/2):
  Todo → In progress → Needs test → Done.
- **docs/PLAN.md stays the design and decision record**: briefs, the owner's
  decisions (quoted, dated), what was built and why, acceptances. Issues track
  the work and name their PLAN.md section.
- **Labels:** `type:` feature | follow-up | bug | research | epic; `area:` one
  or two of combat, conditions, skills, stealth, grapple, character, classes,
  spells, rest, actions, interface, creatures, balance, tools, engine;
  `needs-decision` (waiting for the owner's pick); `needs-test` (built, waiting
  for the owner's in-game test).
- **Milestones** are the plan's phases (Phase 1 … Phase 9) and Tools.
- **Epics** hold native sub-issues, one per part (e.g. the Monk's parts).
- Open = not accepted yet; closed = accepted by the owner (or dropped, with a
  comment saying why).

## An issue's life

1. **Before building**, the work has an issue (open one if it's new): what,
   status, the PLAN.md section, what it depends on.
2. **A decision is needed:** explain it info first in chat (the issue, how it
   is now, the options, a recommendation), no pop-up, and wait for the owner's
   pick, the questions batched in the "Needs you" block ("Working lean").
   "Your picks", or a queue the owner left, is the pick. Record the pick in
   PLAN.md (quoted) and as an issue comment; remove `needs-decision`.
3. **Starting:** board → In progress.
4. **Building:** commits name the issue (`feat: 0.58.0 - Monk part 4 (#29)`);
   the version (`kVersion`, src/core/dllmain.cpp) is bumped by the game
   session on `main`, once per install ("Two sessions, two working copies").
   **Which number** (owner, 2026-11-30: "go with your pick", after 0.99.0 to
   0.99.164 bumped only the patch): an install carrying a new feature or
   build bumps the minor (0.99.x → 0.100.0, then 0.101.0 ...); one with only
   fixes bumps the patch. 1.0 is the owner's call.
5. **Built:** comment on the issue with the version it ships in, what changed, the files,
   the test matrix and caveats; add `needs-test`; board → Needs test. Print
   the test matrix in chat too, and add its rows to the test board (below).
6. **The owner tests** and says "check the logs"; fixes go on the same issue
   (a new version and a comment each). Each result goes on the test board.
7. **Accepted** (the owner says so): note it in PLAN.md (`*Accepted (owner,
   date: "...")*`), remove `needs-test`, close the issue (board → Done).
8. **Follow-ups found on the way** get their own issue (`type:follow-up`),
   linked from the one they came from.
9. **Never auto-advance:** finishing an issue isn't permission to start the
   next one; the owner picks. A queue the owner left ("after X, do Y then Z")
   is the owner's pick for each item in it.

## Working lean

Decided (owner, 2026-11-29: "apply fixes 1 to 7", after the slowdown report:
a task went from ~10 to ~32 minutes and a day reached 1.6B context tokens).
These hold over any skill's default workflow.

- **The lean path when the owner has decided.** A handoff, an approved design,
  an issue's recorded pick or "your picks" means build straight away:
  implement, one review, the checks before "built". No brainstorming, design
  doc, builder-check agent or plan file. That pipeline (brainstorming, then
  writing-plans) is for open design questions only, once per epic. Build in
  this session by default; subagent-driven-development only for independent
  tasks big enough to be worth an agent each.
- **Reviews that pay.** One review per task, by a reviewer that runs the
  task's own checks (not the diff alone), and one whole-branch review before
  "built". No re-reviews: the implementer fixes the points, re-runs the checks
  and names them. Review fixes go back to the agent that wrote the code
  (SendMessage), not to this session.
- **One stage, one session.** A stage ends merged, its tests handed over, with
  a hand-off note of 10 KB at most (the decisions, what's built, the next
  tasks, pointers) in `docs/HANDOFF-<topic>.md`. The next stage starts in a
  fresh session from that note; the Needs-you block says so. At a natural
  break mid-stage (a merge, the tests sent), offer `/compact` there instead
  of waiting for the automatic one.
- **Agents.** This session plans, dispatches, checks and reports. Agents run
  `model: sonnet` unless the task is hard (vfx_bench app.js internals, engine
  C++, rules logic), then Opus. One agent, one task with a hand-back, never an
  epic or a whole build: its brief says to stop and hand back a progress note
  past about 150 tool calls or when the task grows, and a fresh agent goes on
  from the note. At most 2-3 background agents at a time.
- **Two repos: `scripts/stage_worktrees.py`.** `new <name>` makes the branch
  and worktree in nwn5e-ee and nwn5e-tools from local `main`. Do one repo's
  changes in one EnterWorktree, after `cd` into that repo's main checkout
  (EnterWorktree takes only the current repo's worktrees). After ExitWorktree,
  `land <name>` fast-forwards both `main`s and `drop <name>` cleans up. Before
  an unattended stretch (overnight, the owner away), do anything that can
  prompt first - a worktree switch, a delete - so the run never ends waiting
  on a prompt.
- **"Needs you".** Every message that stops for the owner ends with one block,
  the same shape each time, and questions never sit only mid-report:

  ```
  **Needs you**
  1. <question> - my pick: <recommendation>
  Tests: <IDs> (python -I scripts/tests_board.py list open)
  Next: <what runs once you answer; at a stage's end, "fresh session from docs/HANDOFF-<topic>.md">
  ```

  With nothing to decide: "**Needs you:** nothing - <what runs next>".
- **Away means a queue.** When the owner says they'll be away ("I'll be
  remoting", "I'll test later"), ask once for the queue of next items and the
  questions they need, then run it without stopping between items; the
  Needs-you block collects what came up.

## gh commands

```
gh issue list --repo BrunoTCarreiro/nwn5e-ee --state open [--milestone "Phase 3 — Character model and classes"] [--label needs-test]
gh issue view <n> --repo BrunoTCarreiro/nwn5e-ee
gh issue comment <n> --repo BrunoTCarreiro/nwn5e-ee --body-file <file>
gh issue edit <n> --repo BrunoTCarreiro/nwn5e-ee --add-label needs-test   (or --remove-label)
gh issue close <n> --repo BrunoTCarreiro/nwn5e-ee --comment "Accepted (owner, <date>)"
```

The board (project 2): find an issue's item with
`gh project item-list 2 --owner BrunoTCarreiro --format json --limit 300`,
then set its Status:

```
gh project item-edit --id <item id> --project-id PVT_kwHOAFhW084BpSF9 --field-id PVTSSF_lAHOAFhW084BpSF9zhnuadA --single-select-option-id <option>
```

| Status | option id |
|---|---|
| Todo | 6d2aff54 |
| In progress | 0bccb716 |
| Needs test | 0d6a4f6b |
| Done | 8d151b8d |

A new issue goes on the board with
`gh project item-add 2 --owner BrunoTCarreiro --url <issue url>`.

## The test board

Decided (owner, 2026-11-08, #147: "instead of having ephemeral test
matrices let's have an excel file where we keep all the tests, passed and
open so that I can just look at them any time and filter to only show the
open ones"; then #148: "Argh, so I guess an excel file to track issues
isn't the best as it cannot be read and edited by agents and myself at the
same time, what else can we use?" - "go with A", a GitHub Project).

- **The board:** the GitHub Project "nwn5e tests"
  (https://github.com/users/BrunoTCarreiro/projects/3), one item per test.
  - **Columns:** Status (Open, Passed, Failed, Superseded - a retest or a
    newer row replaces it - Dropped), ID, Issue (a number), Version, Stream
    (game, animation), Setup, Do, Expect, Note, Added, Result date, Source.
    A text column holds 1024 characters; the item's description holds the
    whole test.
  - **Who edits it:** the owner in the browser (a view filtered to the
    Open tests), the sessions through `gh`, at the same time - nothing locks
    and nothing merges.
- **The script:**
  - `python -I scripts/tests_board.py list [open|all]` reads the board.
  - `add <rows.csv>` adds tests (in `docs/tests.csv`'s columns).
  - `set <#issue> <id> <status> [note]` records a result, dated today.
  - `edit <#issue> <id> <column> <text>` changes a text column (Setup, Do,
    Expect, Note) and rewrites the item's title and description to match.
  - `export` writes the board into `docs/tests.csv`.
- **`docs/tests.csv`:** the archive (the tests passed, superseded or
  dropped before the board) and, after `export`, the board's record in
  git.
- **Either session writes to it:** its own matrices and the results it
  gets.
- **When:**
  - A "Built" comment's matrix: `add`, Open.
  - The owner's result ("NO-1 passes", a log read): `set`, with the
    owner's words in the note.
  - A retest row: the old row becomes Superseded, its note naming the retest.
  - An accepted issue: its rows still Open become Passed.
  - After a batch of changes: `export`, and commit `docs/tests.csv`.
- **Every test stands on its own** (owner, 2026-11-09: "when you add a new
  test to gh, make sure to add any prerequisite !test command to each of them,
  I cant guarantee that I'll still see the first test in the thread that has
  the comman"). Its Setup names the `!test` profile (and what to pick in it),
  any `!spawn`, the bench to open; no Setup or Do says "After X" or leans on
  another row.
- **No NWN-mode tests** (owner, 2026-11-21: "for any tests, I don't want to
  have a toggle for nwn modes. If I want to play with nwn mode I will start the
  game normally, not using the 5e bat"). No test asks the owner to switch a
  rule (or a house rule) to NWN's behaviour in nwn5e.ini; a mode switch is
  checked by the unit tests and the launch check's config line, not in game.

## Rules that always hold

- **Public repo, SRD only.** Rules text in commits, issues and comments is SRD
  5.2. Player's Handbook material lives only in the git-ignored `private/`
  layer (docs/PRIVATE-LAYER.md), which is never read into or quoted in public
  places. Game files (and art made from them), logs and saves are never
  committed or attached.
- **Every rule has two modes:** faithful (2024) and NWN mode (and why NWN does
  it that way). New features with no NWN counterpart are faithful only.
- **Git:** commit only your own paths, in one step (below); never `git add -A`;
  one git command per call; the owner pushes.
- **Builds:** never build into `build\` while nwmain.exe runs - build into a
  scratch folder (`NWN5E_OUT`) and install once the game is closed; one
  installer, the game session (below). After a launch check, close the game
  completely (and check it's gone).
- **Checks before "built":** the unit tests (test.bat), a mutation check of
  new rule tests (each deliberate break must fail a test), and a launch check
  for engine changes.

## Two sessions, two working copies

**One session since 2026-11-21** (owner: "I think we need to join both
sessions back in one, there has been a duplicating of token usage that my
budget cannot accomodate", then "go" to the game session taking over the
animation lane). The game session does both streams: the animation files,
nwn5e-tools, the benches and their tests too, with no forwarding or
cross-session messages. The animation session's handoff is at the top of
docs/TOOLS-PLAN.md. What below still holds: one installer building `main`'s
committed tree, `kVersion` once per install, `git commit --only`, the launch
checks and the log backups, and docs/TOOLS-PLAN.md for the tools stream's
notes. What's retired: the front desk, the "anim ready" merges, and the lane
ownership. `anim` and `..\nwn5e-ee-anim` stay as a place for longer animation
work, merged like any branch.

The two-session arrangement, as it was decided (owner, 2026-11-02, #123: "we need a better way tio isolate the two
session so you don't have to be waiting for eachother", then "yes, go with
1 + 2"; before, 2026-10-30, one checkout by rules). Two sessions, each in its
own git working copy of this repo:

- **The game session** ("mechanics dev") works here, in `nwn5e-ee` on `main`.
  This checkout's `build\` is the one the game runs, and the bench saves its
  projects and recipes under `build\animedit`.
- **The animation session** ("animation dev") works in the worktree
  `..\nwn5e-ee-anim` on branch `anim`, with its own `build\` for test.bat and
  its builds. It never builds into this checkout's `build\`. The private layer
  lives only here: it builds and tests with `NWN5E_PRIVATE=<this
  checkout>\private` (build.bat and test.bat default to `private\`).
- **Merging.** The animation session commits on `anim` and keeps it current
  with `main` (`git merge main` in its worktree). When a change is ready for
  the game, it messages "anim ready at <commit>". The game session runs `git
  merge anim` here when its tree allows; its own uncommitted files can stay.
  Only this checkout moves `main`: moved from the worktree, this tree would
  look as if it had reverted the change.
- **Version and installs.** `kVersion` (src/core/dllmain.cpp) is changed only
  by the game session, on `main`, once per install: one number covers
  everything merged since the last install. `anim` never edits dllmain.cpp.
  The game session builds from `main`'s committed tree (`git diff --quiet
  HEAD -- src build.bat` before and after the build), launch-checks and
  installs. An install carrying animation changes is reported to the animation
  session, which gives the owner its tests.
- **No shared lines for new work.**
  - build.bat compiles every `src\core`, `src\data` and `src\rules` source, so
    a new file needs no build.bat line. Names are unique across those folders
    (one obj folder); build.bat stops on a duplicate.
  - Animation installs hang off `InstallAnimLayers()` (src/core/anim_layers.cpp),
    so there are no new animation lines in dllmain.cpp.
  - A game rule that plays an animation calls the animation session's API
    in one line (e.g. `RequestFlourishClip`, src/core/anim_flourishes.h).
    Which clip plays, its timing and swaps live in the animation files. A new
    hook in a game file is announced, with the lines, before it lands.
- **The anim helper** (nwn5e-tools) builds from this checkout by default, so
  its core stamp matches the installed DLL. `NWN5E_EE=<worktree>` builds one
  from `anim` for bench work before a merge. core_stamp.bat hashes the raw
  bytes: the same file with CRLF gives another stamp.

- **Who owns what.** Since 2026-11-01 (owner: "this sessions deals with
  animations (within and without the game) the other one should not touch
  anything related to the animations this one deals with. The other session
  should not ask me to test "!test anim" for example") the tools stream is the
  **animation session**: everything about animations, in the game and out of
  it - the nwn5e-tools repo (the benches, the helper, the dev layer behind its
  seam), `tools\`, the animation code (`src/data/anim_*`, `src/core/anim_*`,
  `tests/data/anim_*`,
  `tests/data/fixtures/*.recipe`), the shipped recipes (`data/anims/`), the
  animation test profile (`data/tests/anims.txt`), docs/TOOLS-PLAN.md, the
  bench's docs (docs/BENCH-*, docs/research), and the animation issues - their
  test matrices and the owner's animation tests. The game session: the rest of
  `src\`, `tests\`, `data\`, `scripts\`, `test.bat` and docs/PLAN.md. It
  doesn't edit the animation files, write animation test steps or ask the
  owner to test an animation: a game rule that plays an animation (Rage
  starting n5_rage) is the game's, how the animation looks is the animation
  session's. Shared - announced to the other session before editing, left
  alone by it until merged: `build.bat`, `test.bat`, `src/core/config.*`,
  `nwn5e.ini`, README.md, CLAUDE.md.
- **One installer.** The game session builds `main`, installs and
  launch-checks (above). It checks for itself whether the game is running
  (`tasklist` for nwmain.exe) instead of asking (owner, 2026-11-05: "instead
  of asking me to tell you when the game's closed, can't you just check?"):
  it installs once nwmain.exe isn't running, checks again right before the
  copy and compares every file after it. While the game runs it says the
  build is ready and installs when it's closed; "game closed" from the owner
  still works, and the animation session passes it on.
- **The front desk** (owner, 2026-11-03: "go with B"). The owner talks to the
  game session; it routes animation topics to the animation session. The
  animation window is for bench work and animation design.
  - **Forwarding:** animation topics go to the animation session with the
    owner's words quoted verbatim, and its answer is read back to the owner,
    whole for decisions (the info-first explanation it writes).
  - **Test matrices:** the animation session sends its matrix with each "anim
    ready"; the game session gives the owner one matrix per install, covering
    both streams.
  - **"check the logs":** after an install carrying animation changes, the
    game session reads its own lines and asks the animation session to read
    the animation lines (`flourish:`, `look:`, recipes), then reads both back.
  - **Lost messages:** anything that must not be lost also goes on its issue -
    a session that isn't running misses a message.
- **Commit in one step.** `git commit --only <your paths>` (the message by
  `-F -`), never a plain `git commit` after `git add`: a file the other
  session staged would go in with yours. A new file needs `git add <it>`
  first (`--only` takes only paths git knows). Before it, `git status
  --short` and each shared file's diff checked to be only yours.
- **Separate plan files.** docs/PLAN.md is the game's design and decision
  record; the tools stream's notes are in docs/TOOLS-PLAN.md (the tools session
  moves its paragraphs out of PLAN.md). Neither edits the other's file; a
  pointer to it is a line in your own.
- **Tools work behind the seam.** Beyond its animation files, the animation
  session changes nwn5e-ee's `src\` only through the dev-layer seam; anything
  else it must change there is announced first (the files named).
- **Launch checks and logs.** `build\nwn5e.log` and `Documents\Neverwinter
  Nights\logs\*` hold the owner's last test session: backed up before any
  launch and restored after it. Only your own launch's nwmain PID is killed.
- **Talk.** Installs, versions and shared files are agreed by cross-session
  message, never assumed from what is on disk.
