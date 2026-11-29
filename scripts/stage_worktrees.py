"""One stage, two repos (owner, 2026-11-29: "apply fixes 1 to 7"): the branch and worktree of a stage in nwn5e-ee and
nwn5e-tools in one call each, instead of a dozen git, EnterWorktree and ExitWorktree steps per stage.

Each repo gets `.claude/worktrees/<name>` on branch `<name>`, made from its LOCAL `main` (origin/main is far behind:
the owner pushes). Work all of one repo's changes in one EnterWorktree, then the other's; `land` fast-forwards both
`main`s once the stage is done.

  python -I scripts/stage_worktrees.py new <name> [--only ee|tools]    branch + worktree in both repos, from local main
  python -I scripts/stage_worktrees.py status [<name>]                  each worktree: commits ahead/behind main, dirty
  python -I scripts/stage_worktrees.py land <name> [--only ee|tools]    fast-forward each main to <name> (checks both
                                                                         repos first; nothing moves if one fails)
  python -I scripts/stage_worktrees.py drop <name> [--only ee|tools]    remove the worktrees and the merged branches

`land` and `drop` refuse to run from inside a worktree: an isolated session leaves the shared checkout alone, so
ExitWorktree first. Before EnterWorktree on a repo, `cd` into that repo's main checkout: EnterWorktree only takes a
worktree of the repo it is in (an EnterWorktree to the other repo's worktree waited 441 min on a prompt, then
failed, on 2026-11-29).

The repos: this script's repo (nwn5e-ee) and NWN5E_TOOLS (default: nwn5e-tools beside it). NWN5E_STAGE_REPOS
("ee=<path>;tools=<path>") replaces both, for tests.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BASE = "main"


def git(repo, *args, check=True):
    p = subprocess.run(["git", "-C", repo, *args], capture_output=True, text=True)
    if check and p.returncode != 0:
        raise SystemExit("git %s failed in %s:\n%s" % (" ".join(args), repo, (p.stderr or p.stdout).strip()))
    return p


def main_checkout(path):
    """The main checkout that owns `path` (which may be one of its worktrees)."""
    common = git(path, "rev-parse", "--path-format=absolute", "--git-common-dir").stdout.strip()
    return os.path.normpath(os.path.dirname(common))


def repos():
    forced = os.environ.get("NWN5E_STAGE_REPOS")
    if forced:
        out = {}
        for part in forced.split(";"):
            key, _, path = part.partition("=")
            out[key.strip()] = os.path.normpath(path.strip())
        return out
    ee = main_checkout(HERE)
    tools = os.environ.get("NWN5E_TOOLS") or os.path.join(os.path.dirname(ee), "nwn5e-tools")
    return {"ee": ee, "tools": os.path.normpath(tools)}


def worktree_path(repo, name):
    return os.path.join(repo, ".claude", "worktrees", name)


def branch_exists(repo, name):
    return git(repo, "rev-parse", "--verify", "--quiet", "refs/heads/" + name, check=False).returncode == 0


def ahead_behind(repo, name):
    out = git(repo, "rev-list", "--left-right", "--count", "%s...%s" % (BASE, name)).stdout.split()
    return int(out[1]), int(out[0])  # (ahead of main, behind main)


def dirty(path):
    return [line for line in git(path, "status", "--porcelain").stdout.splitlines() if line.strip()]


def inside_a_worktree():
    cwd = os.path.normcase(os.path.abspath(os.getcwd()))
    return (os.sep + ".claude" + os.sep + "worktrees" + os.sep) in (cwd + os.sep)


def pick(all_repos, only):
    if only is None:
        return all_repos
    if only not in all_repos:
        raise SystemExit("--only takes one of: %s" % ", ".join(all_repos))
    return {only: all_repos[only]}


def cmd_new(rs, name):
    for key, repo in rs.items():
        if not os.path.isdir(repo):
            raise SystemExit("%s: no repo at %s" % (key, repo))
        if branch_exists(repo, name):
            raise SystemExit("%s: branch %s already exists (use another name, or `status %s`)" % (key, name, name))
    for key, repo in rs.items():
        wt = worktree_path(repo, name)
        git(repo, "worktree", "add", wt, "-b", name, BASE)
        print("%-5s %s  (branch %s from local %s at %s)" % (key, wt, name, BASE,
                                                            git(repo, "rev-parse", "--short", BASE).stdout.strip()))
    print("\nNext, one repo at a time:")
    for key, repo in rs.items():
        print("  cd %s  then  EnterWorktree %s  ... all %s changes, commit ...  ExitWorktree keep"
              % (repo, worktree_path(repo, name), key))
    if "ee" in rs and "tools" in rs:
        ee, tools = rs["ee"], rs["tools"]
        print("\nChecks inside the worktrees (their relative defaults point inside .claude):")
        print("  nwn5e-ee test.bat / build.bat:  NWN5E_PRIVATE=%s" % os.path.join(ee, "private"))
        print("  nwn5e-tools bench checks:       --ee %s  NWN5E_BUILD=%s  NWN5E_ANIM_HELPER=%s"
              % (ee, os.path.join(ee, "build"),
                 os.path.join(tools, "anim_helper", "bin", "nwn5e_anim_helper.exe")))
    print("\nWhen the stage is done: ExitWorktree, then  python -I scripts/stage_worktrees.py land %s" % name)


def cmd_status(rs, name):
    for key, repo in rs.items():
        root = os.path.join(repo, ".claude", "worktrees")
        names = [name] if name else (sorted(os.listdir(root)) if os.path.isdir(root) else [])
        leftovers = []
        for n in names:
            wt = worktree_path(repo, n)
            if not branch_exists(repo, n):
                leftovers.append(n)
                continue
            ahead, behind = ahead_behind(repo, n)
            d = len(dirty(wt)) if os.path.isdir(wt) else "no worktree"
            print("%-5s %-24s %d ahead, %d behind %s, uncommitted: %s" % (key, n, ahead, behind, BASE, d))
        if leftovers:
            print("%-5s %d leftover folder(s) with no branch (look, then delete by hand): %s"
                  % (key, len(leftovers), ", ".join(leftovers)))


def cmd_land(rs, name):
    if inside_a_worktree():
        raise SystemExit("Inside a worktree: ExitWorktree first (an isolated session leaves main alone).")
    plan = []
    for key, repo in rs.items():  # check every repo before moving any main
        if not branch_exists(repo, name):
            raise SystemExit("%s: no branch %s" % (key, name))
        wt = worktree_path(repo, name)
        if os.path.isdir(wt) and dirty(wt):
            raise SystemExit("%s: %s has uncommitted changes - commit them (or drop them) first" % (key, wt))
        current = git(repo, "branch", "--show-current").stdout.strip()
        if current != BASE:
            raise SystemExit("%s: the main checkout is on %r, not %s" % (key, current, BASE))
        ahead, behind = ahead_behind(repo, name)
        if behind:
            raise SystemExit("%s: %s moved on (%d commits %s doesn't have) - `git merge %s` in the worktree, re-run"
                             " the checks, then land" % (key, BASE, behind, name, BASE))
        plan.append((key, repo, ahead))
    for key, repo, ahead in plan:
        if ahead == 0:
            print("%-5s nothing to land (%s has no commits beyond %s)" % (key, name, BASE))
            continue
        git(repo, "merge", "--ff-only", "-q", name)
        print("%-5s %s fast-forwarded %d commit(s) to %s" % (key, BASE, ahead,
                                                           git(repo, "log", "--oneline", "-1").stdout.strip()))
    print("\nNothing is pushed (the owner pushes). Clean up later with: drop %s" % name)


def cmd_drop(rs, name):
    if inside_a_worktree():
        raise SystemExit("Inside a worktree: ExitWorktree first.")
    for key, repo in rs.items():
        if branch_exists(repo, name) and ahead_behind(repo, name)[0]:
            raise SystemExit("%s: %s has commits that aren't on %s - land it first (nothing was removed)"
                             % (key, name, BASE))
    for key, repo in rs.items():
        wt = worktree_path(repo, name)
        if os.path.isdir(wt):
            p = git(repo, "worktree", "remove", wt, check=False)
            if p.returncode != 0 and os.path.isdir(wt) and not os.listdir(wt):
                os.rmdir(wt)  # the files went but Windows kept the folder (seen 2026-11-17)
            elif p.returncode != 0:
                raise SystemExit("%s: could not remove %s:\n%s" % (key, wt, (p.stderr or p.stdout).strip()))
        git(repo, "worktree", "prune")
        if branch_exists(repo, name):
            git(repo, "branch", "-d", name)
        print("%-5s %s removed" % (key, name))


def main():
    args = sys.argv[1:]
    only = None
    if "--only" in args:
        i = args.index("--only")
        if i + 1 >= len(args):
            raise SystemExit("--only needs ee or tools")
        only = args[i + 1]
        del args[i:i + 2]
    if not args or args[0] not in ("new", "status", "land", "drop"):
        raise SystemExit(__doc__)
    cmd, rest = args[0], args[1:]
    if cmd != "status" and len(rest) != 1:
        raise SystemExit("%s takes one stage name" % cmd)
    rs = pick(repos(), only)
    name = rest[0] if rest else None
    {"new": cmd_new, "status": cmd_status, "land": cmd_land, "drop": cmd_drop}[cmd](rs, name)


if __name__ == "__main__":
    main()
