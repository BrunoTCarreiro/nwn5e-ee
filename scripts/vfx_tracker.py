"""The VFX tracker's live file, for sessions (#199). The bench page (nwn5e-tools' vfx_tracker) and this script work on the same
live file, build/vfxtracker/vfx-inventory.json (git-ignored, in the MAIN checkout's build folder, so a worktree session sees
what the page wrote). It is seeded from docs/vfx-inventory.json the first time either one needs it, and given any rows that file
gains later (a merge); a row it has keeps its Status and Notes. Writes take a lock file beside it, shared with the page. `export` writes the live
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
import re
import subprocess
import sys
import time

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


class Lock:
    """A lock file beside the live file (O_EXCL), shared with the bench page's server: retried for 15 s; a lock older than 10 s
    is taken as left behind and broken."""
    def __init__(self, path):
        self.path = str(path) + ".lock"

    def __enter__(self):
        os.makedirs(os.path.dirname(self.path), exist_ok=True)
        end = time.time() + 15
        while True:
            try:
                os.close(os.open(self.path, os.O_CREAT | os.O_EXCL | os.O_WRONLY))
                return self
            except FileExistsError:
                try:
                    if time.time() - os.stat(self.path).st_mtime > 10:
                        os.remove(self.path)
                        continue
                except OSError:
                    continue
                if time.time() > end:
                    raise SystemExit("the live file is locked by another program (" + self.path + "); try again")
                time.sleep(0.05)

    def __exit__(self, *a):
        try:
            os.remove(self.path)
        except OSError:
            pass


def write(path, doc):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(f"{path.name}.{os.getpid()}.tmp")
    tmp.write_bytes(dump(doc).encode("utf-8"))
    for i in range(10):
        try:
            os.replace(tmp, path)
            return
        except PermissionError:
            if i == 9:
                tmp.unlink(missing_ok=True)
                raise SystemExit("could not replace " + str(path) + ": another program has it open; try again")
            time.sleep(0.1)


def merge_docs(doc, docs):
    """Rows the docs file has and the live file lacks (a merge added them) go into the live file, in the docs file's order; a
    row the live file has keeps its Status and Notes. -> True when the live document changed."""
    have = {r["id"] for r in doc["rows"]}
    new = [r for r in docs["rows"] if r["id"] not in have]
    lists = [m for m in docs["lists"] if m["id"] not in {x["id"] for x in doc["lists"]}]
    if not new and not lists:
        return False
    order = {r["id"]: i for i, r in enumerate(docs["rows"])}
    doc["rows"] = sorted(doc["rows"] + new, key=lambda r: order.get(r["id"], len(order)))
    doc["lists"] += lists
    return True


def load(path):
    """The live file as a document (seeded from the docs file when missing, given the docs rows it lacks). Writes only then;
    the caller holds the lock when it will write."""
    doc = json.loads(path.read_text(encoding="utf-8")) if path.exists() else None
    docs = json.loads(DOCS.read_text(encoding="utf-8")) if DOCS.exists() else None
    if doc is None:
        if docs is None:
            raise SystemExit("no live file at " + str(path) + " and no " + str(DOCS) + " to seed it from")
        write(path, docs)
        print("seeded " + str(path), file=sys.stderr)
        return docs
    if docs is not None and merge_docs(doc, docs):
        write(path, doc)
        print("added the docs file's new rows to " + str(path), file=sys.stderr)
    return doc


def clean_note(text):
    return " ".join(text.split())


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
        with Lock(path):
            doc = load(path)
        dest = pathlib.Path(to) if to else DOCS
        if dest.exists():
            missing = {r["id"] for r in json.loads(dest.read_text(encoding="utf-8"))["rows"]} - {r["id"] for r in doc["rows"]}
            if missing:
                raise SystemExit("not exported: " + str(dest) + " has " + str(len(missing)) + " rows the live file lacks (" +
                                 ", ".join(sorted(missing)[:5]) + "); the live file would drop them")
        write(dest, doc)
        print("wrote " + str(dest) + " (" + str(len(doc["rows"])) + " rows) from " + str(path))
        return 0
    if cmd == "list":
        with Lock(path):
            doc = load(path)
        shown = [r for r in doc["rows"] if (not args or r["list"] == args[0]) and (not status or r["Status"] == status) and
                 (not text or text in name_of(doc, r).lower())]
        for r in shown:
            print(r["id"] + "\t" + r["Status"] + "\t" + name_of(doc, r) + (("\t" + r["Notes"]) if r.get("Notes") else ""))
        print(str(len(shown)) + " rows", file=sys.stderr)
        return 0
    if len(args) < 3:
        print(__doc__)
        return 2
    with Lock(path):
        doc = load(path)
        row = find(doc, args[0], args[1])
        if args[2] != "-":
            row["Status"] = status_of(args[2])
        if len(args) > 3:
            row["Notes"] = clean_note(" ".join(args[3:]))
        write(path, doc)
    print(row["id"] + ": " + row["Status"] + (" | " + row["Notes"] if row.get("Notes") else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
