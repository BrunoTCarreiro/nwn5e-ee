"""The VFX tracker's live file, for sessions (#199). The bench page (nwn5e-tools' vfx_tracker) and this script work on the same
live file, build/vfxtracker/vfx-inventory.json (git-ignored, in the MAIN checkout's build folder, so a worktree session sees
what the page wrote). It is seeded from docs/vfx-inventory.json the first time either one needs it. `export` writes the live
file back to docs/vfx-inventory.json, to be committed from a worktree.

    python -I scripts/vfx_tracker.py list [<list>] [--status <status>] [--find <text>]
    python -I scripts/vfx_tracker.py set <list> <name or id> <status> [note]     (status "-" keeps it; a note replaces Notes)
    python -I scripts/vfx_tracker.py export [--to <file>]

Lists: spells, conditions, areas, features, effects. Statuses: To do, Stand-in, Done, NWN's own is fine (todo, standin, done
and own are accepted). The build folder: --build <folder>, else NWN5E_BUILD, else the main checkout's build.
"""
import json
import os
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
DOCS = ROOT / "docs" / "vfx-inventory.json"
STATUSES = ["To do", "Stand-in", "Done", "NWN's own is fine"]
ALIASES = {"todo": "To do", "to do": "To do", "standin": "Stand-in", "stand-in": "Stand-in", "stand in": "Stand-in",
           "done": "Done", "own": "NWN's own is fine", "fine": "NWN's own is fine", "nwn's own": "NWN's own is fine",
           "nwn's own is fine": "NWN's own is fine"}


def main_checkout():
    """The checkout that owns the git-ignored build folder: a worktree's common git dir sits in the main one."""
    try:
        common = subprocess.run(["git", "rev-parse", "--path-format=absolute", "--git-common-dir"], cwd=ROOT, capture_output=True,
                                text=True, timeout=15).stdout.strip()
        if common:
            return pathlib.Path(common).parent
    except (OSError, subprocess.SubprocessError):
        pass
    return ROOT


def live_path(build=None):
    build = build or os.environ.get("NWN5E_BUILD")
    return (pathlib.Path(build) if build else main_checkout() / "build") / "vfxtracker" / "vfx-inventory.json"


def dump(doc):
    """The file's one format (the page's server writes the same bytes): a row to a line, so a diff shows the rows changed."""
    j = lambda v: json.dumps(v, ensure_ascii=False)
    return ('{\n"format": ' + j(doc["format"]) + ',\n"compiled": ' + j(doc["compiled"]) + ',\n"statuses": ' + j(doc["statuses"]) +
            ',\n"lists": [\n' + ",\n".join(j(m) for m in doc["lists"]) + '\n],\n"rows": [\n' + ",\n".join(j(r) for r in doc["rows"]) + "\n]\n}\n")


def write(path, doc):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + ".tmp")
    tmp.write_bytes(dump(doc).encode("utf-8"))
    os.replace(tmp, path)


def load(path):
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(DOCS, path)
        print("seeded " + str(path), file=sys.stderr)
    return json.loads(path.read_text(encoding="utf-8"))


def status_of(text):
    s = ALIASES.get(text.strip().lower())
    if not s and text.strip() in STATUSES:
        s = text.strip()
    if not s:
        raise SystemExit("status must be one of: " + ", ".join(STATUSES))
    return s


def name_of(doc, row):
    return row[next(m["name"] for m in doc["lists"] if m["id"] == row["list"])]


def find(doc, lid, who):
    rows = [r for r in doc["rows"] if r["list"] == lid]
    if not rows:
        raise SystemExit("no such list: " + lid + " (" + ", ".join(m["id"] for m in doc["lists"]) + ")")
    exact = [r for r in rows if r["id"] == who or name_of(doc, r).lower() == who.lower()]
    hits = exact or [r for r in rows if who.lower() in name_of(doc, r).lower()]
    if len(hits) != 1:
        raise SystemExit(("no row in " + lid + " matches '" + who + "'") if not hits else
                         "'" + who + "' matches " + str(len(hits)) + " rows, say which (or use its id): " +
                         "; ".join(r["id"] + " = " + name_of(doc, r) for r in hits[:12]))
    return hits[0]


def main(argv):
    build, to, status, text, rest = None, None, None, None, []
    it = iter(argv)
    for a in it:
        if a == "--build":
            build = next(it, None)
        elif a == "--to":
            to = next(it, None)
        elif a == "--status":
            status = status_of(next(it, ""))
        elif a == "--find":
            text = (next(it, "") or "").lower()
        else:
            rest.append(a)
    if not rest or rest[0] not in ("list", "set", "export"):
        print(__doc__)
        return 2
    cmd, args = rest[0], rest[1:]
    path = live_path(build)
    if cmd == "export":
        doc = load(path)
        dest = pathlib.Path(to) if to else DOCS
        write(dest, doc)
        print("wrote " + str(dest) + " (" + str(len(doc["rows"])) + " rows) from " + str(path))
        return 0
    doc = load(path)
    if cmd == "list":
        shown = [r for r in doc["rows"] if (not args or r["list"] == args[0]) and (not status or r["Status"] == status) and
                 (not text or text in name_of(doc, r).lower())]
        for r in shown:
            print(r["id"] + "\t" + r["Status"] + "\t" + name_of(doc, r) + (("\t" + r["Notes"]) if r.get("Notes") else ""))
        print(str(len(shown)) + " rows", file=sys.stderr)
        return 0
    if len(args) < 3:
        print(__doc__)
        return 2
    row = find(doc, args[0], args[1])
    if args[2] != "-":
        row["Status"] = status_of(args[2])
    if len(args) > 3:
        row["Notes"] = " ".join(args[3:])
    write(path, doc)
    print(row["id"] + ": " + row["Status"] + (" | " + row["Notes"] if row.get("Notes") else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
