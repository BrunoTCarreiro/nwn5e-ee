# The test module's build (#156): nwn5e Test Grounds from layout.json - its files, its marks, the dark wing unlit, the
# factions, the same bytes every time, and where it goes by default. The build needs the game: skipped without it.
import os
import sys
import tempfile

here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, here)
sys.path.insert(0, os.path.join(here, "..", "gff"))
import build
import erf
import gamedata
import gffjson
import walkmesh

fails = []


def check(what, ok, detail=""):
    print(("ok   " if ok else "FAIL ") + what + (("  " + str(detail)) if detail != "" else ""))
    if not ok:
        fails.append(what)


check("--out wins, the default is named", build.default_out().replace("/", "\\").lower().endswith(
    "neverwinter nights\\modules\\n5test.mod"), build.default_out())

args = sys.argv[1:]
game_dir = gamedata.find_game(args[args.index("--game") + 1] if "--game" in args else None)
if not game_dir:
    print("skip: no game install found - the build unchecked")
else:
    out = os.path.join(tempfile.mkdtemp(), "n5test.mod")
    data = build.build(game_dir, os.path.join(here, "layout.json"))
    open(out, "wb").write(data)
    entries = {(r, t): b for r, t, b in erf.read_erf(data)}
    import json
    layout = json.load(open(os.path.join(here, "layout.json"), encoding="utf-8"))
    areas = [a["resref"] for a in layout["areas"]]
    needed = [("module", 2014), ("repute", 2038)] + [(a, t) for a in areas for t in (2012, 2023, 2046)]
    check("every file is in it", all(n in entries for n in needed), sorted(n for n in needed if n not in entries))
    ifo = gffjson.read_gff(entries[("module", 2014)])["root"]
    check("the entry is the field", ifo["Mod_Entry_Area"][1] == "n5test_field", ifo["Mod_Entry_Area"][1])
    check("the module lists the layout's areas", [a["Area_Name"][1] for a in ifo["Mod_Area_list"][1]] == areas)
    marks = {a["resref"]: a["waypoints"][0]["tag"] for a in layout["areas"]}
    for area in areas:
        are = gffjson.read_gff(entries[(area, 2012)])["root"]
        w, h = are["Width"][1], are["Height"][1]
        check("%s: one tile a cell (%dx%d)" % (area, w, h), len(are["Tile_List"][1]) == w * h)
        git = gffjson.read_gff(entries[(area, 2023)])["root"]
        tags = [wp["Tag"][1] for wp in git["WaypointList"][1]]
        check("%s: its cast mark" % area, marks[area] in tags, tags)
        gic = gffjson.read_gff(entries[(area, 2046)])["root"]
        check("%s: a comment for each placeable" % area, len(gic["Placeable List"][1]) == len(git["Placeable List"][1]))
        check("%s: a comment for each door" % area, len(gic["Door List"][1]) == len(git["Door List"][1]))
    dark = gffjson.read_gff(entries[("n5test_dark", 2012)])["root"]
    lights = [t[k][1] for t in dark["Tile_List"][1] for k in ("Tile_MainLight1", "Tile_MainLight2", "Tile_SrcLight1", "Tile_SrcLight2")]
    check("the dark wing: every tile light off", set(lights) == {0}, sorted(set(lights)))
    check("the dark wing: no ambient, no diffuse", all(dark[k][1] == 0 for k in ("SunAmbientColor", "SunDiffuseColor",
                                                                                "MoonAmbientColor", "MoonDiffuseColor")))
    hall = gffjson.read_gff(entries[("n5test_hall", 2023)])["root"]
    templates = sorted({p["TemplateResRef"][1] for p in hall["Placeable List"][1]})
    check("the hall: pillars, crates and braziers", {"plc_brazier", "plc_pillar1", "x2_plc_bcrate1"} <= set(templates),
          templates)
    # #166's cover zone (the research step; owner, 2026-11-23: "fix the hall map to have more obstacles that will allow
    # the testing of the cones with different covers"): each cover mark faces its obstacle 2-2.5 m ahead; !spawn nw_orcb
    # stands a guard 5 m ahead, beyond it, facing the mark. Lit (a brazier within 4 m of the mark) but the dim one (4-9
    # m); no other mark in a guard's 90-degree cone within 20 m; its name fits !go (20 characters).
    obstacles = [(p["TemplateResRef"][1], p["X"][1], p["Y"][1]) for p in hall["Placeable List"][1]
                 if p["TemplateResRef"][1] not in ("plc_brazier",)]
    obstacles += [(d["TemplateResRef"][1], d["X"][1], d["Y"][1]) for d in hall["Door List"][1]]
    braziers = [(p["X"][1], p["Y"][1]) for p in hall["Placeable List"][1] if p["TemplateResRef"][1] == "plc_brazier"]
    cover = [w for w in hall["WaypointList"][1] if w["Tag"][1].startswith("n5test_cast_cover_")
             and not w["Tag"][1].startswith("n5test_cast_cover_tile")]  # the tile stations: below
    # (#184: the 13th, "breakable" - a bookcase that isn't plot, among the lower hall's pillars, to break under a spell.)
    check("the hall: 13 cover marks", len(cover) == 13, [w["Tag"][1] for w in cover])
    import math
    for w in cover:
        tag, x, y = w["Tag"][1], w["XPosition"][1], w["YPosition"][1]
        fx, fy = w["XOrientation"][1], w["YOrientation"][1]
        ahead = [o for o in obstacles if 2.0 <= (o[1] - x) * fx + (o[2] - y) * fy <= 2.5
                 and abs(-(o[1] - x) * fy + (o[2] - y) * fx) <= 0.3]
        check("%s: its obstacle 2-2.5 m ahead" % tag, len(ahead) == 1, ahead)
        near = min(math.hypot(bx - x, by - y) for bx, by in braziers)
        dim = tag.endswith("_dim")
        check("%s: %s (the nearest brazier %.1f m)" % (tag, "dim" if dim else "bright", near),
              (4.0 < near <= 9.0) if dim else near <= 4.0)
        gx, gy = x + 5 * fx, y + 5 * fy  # its guard, facing the mark
        seen = [o["Tag"][1] for o in cover if o is not w and math.hypot(o["XPosition"][1] - gx, o["YPosition"][1] - gy) <= 20
                and ((o["XPosition"][1] - gx) * -fx + (o["YPosition"][1] - gy) * -fy) >=
                math.cos(math.radians(45)) * math.hypot(o["XPosition"][1] - gx, o["YPosition"][1] - gy)]
        check("%s: its guard's cone holds no other mark" % tag, not seen, seen)
        check("%s: a name !go takes" % tag, len(tag) - len("n5test_cast_") <= 20)

    # #166 tile blockers, step 1 (owner, 2026-11-23: "plan the tile blockers" - "do steps 1 and 2"): the tile
    # stations (n5test_cast_cover_tile*, and the Field's n5test_cast_cover_tree: the fit fix, 2026-11-24) - an obstacle
    # in a tile's own walkmesh, tall (walkmesh.features: the Cells' feature tiles, each at its spot as laid out) or flat
    # (walkmesh.footprints: the hall's wall columns, the Field's tree tile's trunks); each mark
    # facing one's centre 2-2.5 m ahead, the mark and its guard's spot (5 m ahead) on walkable floor, the obstacle
    # between them (seen from above, the guard's line crosses it), a brazier within 4 m, a name !go takes.
    game = gamedata.Game(game_dir)
    materials = walkmesh.surfacemat(game.resource("surfacemat", 2017).decode("latin1"))
    def tile_station(tag):
        return tag.startswith("n5test_cast_cover_tile") or tag == "n5test_cast_cover_tree"

    tile_areas = [a for a in layout["areas"] if a.get("features") or any(tile_station(w["tag"]) for w in a["waypoints"])]
    for area in tile_areas:
        tileset = gamedata.read_set(game.resource(area["tileset"], gamedata.SET).decode("latin1"))
        are = gffjson.read_gff(entries[(area["resref"], 2012)])["root"]
        width = are["Width"][1]
        blocking, walkable, centres, obstacles = [], [], [], []
        for i, t in enumerate(are["Tile_List"][1]):
            tx, ty, k = i % width, i // width, t["Tile_Orientation"][1]
            model = tileset["tiles"][t["Tile_ID"][1]]["model"]
            wanted = [f for f in area.get("features", []) if f["tile"] == [tx, ty]]
            if wanted:
                check("%s: %s at %d,%d" % (area["resref"], wanted[0]["model"], tx, ty),
                      model.lower() == wanted[0]["model"].lower() and k == wanted[0].get("orientation", 0), (model, k))
            raw = game.resource(model, walkmesh.WOK)
            faces = walkmesh.parse_wok(raw.decode("latin1")) if raw else []
            for m, tri in faces:
                at = tuple(walkmesh.placed(p, tx, ty, k) for p in tri)
                if materials.get(m, (1, 1)) == (1, 0):
                    blocking.append(at)
                elif materials.get(m, (1, 1))[1] == 1:
                    walkable.append(at)
            found = walkmesh.features(faces, materials)
            flat = walkmesh.footprints(faces, materials)
            if wanted:
                check("%s: %s has an obstacle in its walkmesh (a feature or a flat footprint)" % (area["resref"], model),
                      len(found) + len(flat) >= 1, (len(found), len(flat)))
            for f in found + flat:
                b = f["box"]
                centres.append(walkmesh.placed(((b[0] + b[1]) / 2, (b[2] + b[3]) / 2, 0.0), tx, ty, k))
                obstacles.append([walkmesh.placed(p, tx, ty, k) for tri in f["faces"] for p in tri])

        def on_floor(px, py):
            for (x0, y0, _), (x1, y1, _), (x2, y2, _) in walkable:
                d = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
                if abs(d) < 1e-9:
                    continue
                a = ((y1 - y2) * (px - x2) + (x2 - x1) * (py - y2)) / d
                b = ((y2 - y0) * (px - x2) + (x0 - x2) * (py - y2)) / d
                if a >= -1e-6 and b >= -1e-6 and a + b <= 1 + 1e-6:
                    return True
            return False

        git = gffjson.read_gff(entries[(area["resref"], 2023)])["root"]
        lights = [(p["X"][1], p["Y"][1]) for p in git["Placeable List"][1] if p["TemplateResRef"][1] == "plc_brazier"]
        stations = [w for w in git["WaypointList"][1] if tile_station(w["Tag"][1])]
        if area.get("features"):
            check("%s: a cover mark for each feature tile" % area["resref"], len(stations) >= len(area["features"]),
                  [w["Tag"][1] for w in stations])
        for w in stations:
            tag, x, y = w["Tag"][1], w["XPosition"][1], w["YPosition"][1]
            fx, fy = w["XOrientation"][1], w["YOrientation"][1]
            gx, gy = x + 5 * fx, y + 5 * fy
            first = None
            for s in range(101):  # where its line to the guard first passes over an obstacle
                px, py = x + (gx - x) * s / 100, y + (gy - y) * s / 100
                if any(walkmesh.crosses_2d((px, py, 0.0), (px, py, 0.0), [tuple(o[i:i + 3]) for i in range(0, len(o), 3)],
                                           samples=1) for o in obstacles):
                    first = 5.0 * s / 100
                    break
            check("%s: an obstacle 0.5-3 m ahead, on its line to the guard" % tag,
                  first is not None and 0.5 <= first <= 3.0, first)
            check("%s: the mark and its guard's spot on walkable floor" % tag, on_floor(x, y) and on_floor(gx, gy))
            check("%s: the obstacle between the guard and the mark" % tag,
                  any(walkmesh.crosses_2d((gx, gy, 0.0), (x, y, 0.0),
                                          [tuple(o[i:i + 3]) for i in range(0, len(o), 3)]) for o in obstacles))
            check("%s: bright (a brazier within 4 m)" % tag, min(math.hypot(bx - x, by - y) for bx, by in lights) <= 4.0)
            check("%s: a name !go takes" % tag, len(tag) - len("n5test_cast_") <= 20)
    doors = [(d["TemplateResRef"][1], d["AnimationState"][1]) for d in hall["Door List"][1]]
    check("the hall: a wooden door shut, one open, a portcullis shut",
          sorted(doors) == [("nw_door_grate", 0), ("nw_door_normal", 0), ("nw_door_normal", 1)], doors)
    fac = gffjson.read_gff(entries[("repute", 2038)])["root"]
    names = [f["FactionName"][1] for f in fac["FactionList"][1]]
    check("repute.fac has PC, Hostile, Commoner, Merchant, Defender", names == ["PC", "Hostile", "Commoner", "Merchant", "Defender"], names)
    check("the same build, the same bytes", build.build(game_dir, os.path.join(here, "layout.json")) == data)

    # The final review's finds (2026-11-10). A mark needs room: the bench's formations go round it ("around": 9 m at the
    # default distance) and up to 30 m ahead - at least 10 m of floor behind and to each side, 30 m ahead.
    for area in [a for a in layout["areas"] if a.get("bench_mark", True)]:
        w, h = len(area["corners"][0]) - 1, len(area["corners"]) - 1
        walled = len({c for row in area["corners"] for c in row}) > 1  # a room: its border tiles are half wall
        x0, y0, x1, y1 = (5, 5, 10 * w - 5, 10 * h - 5) if walled else (0, 0, 10 * w, 10 * h)
        m = area["waypoints"][0]
        room = {0: (x1 - m["x"], m["x"] - x0, min(y1 - m["y"], m["y"] - y0)),  # facing: (ahead, behind, either side)
                90: (y1 - m["y"], m["y"] - y0, min(x1 - m["x"], m["x"] - x0))}[m["facing"]]
        check("%s: its mark has room (%g m ahead, %g behind, %g to the sides)" % (area["resref"], *room),
              room[0] >= 30 and room[1] >= 10 and room[2] >= 10)
    # The hall is lit white (lightcolor.2da: R, G and B alike and bright), its scheme an ordinary interior one.
    game = gamedata.Game(game_dir)
    def table(name):
        lines = [l.split() for l in game.resource(name, 2017).decode("latin1").splitlines() if l.strip()]
        return {int(r[0]): r for r in lines[2:]}
    colours, schemes = table("lightcolor"), table("environment")
    hall_are = gffjson.read_gff(entries[("n5test_hall", 2012)])["root"]
    mains = {t[k][1] for t in hall_are["Tile_List"][1] for k in ("Tile_MainLight1", "Tile_MainLight2")}
    white = all(abs(float(colours[i][1]) - float(colours[i][3])) < 0.1 and float(colours[i][1]) >= 1.0 for i in mains)
    check("the hall: its tile lights white and bright", white, [colours[i][4] for i in sorted(mains)])
    scheme = schemes[hall_are["LightingScheme"][1]][1]
    check("the hall: an ordinary interior's lighting", scheme in ("InteriorNormal", "InteriorBright"), scheme)
    # The hall's crates are cover: they don't break (an area spell would leave the next test without them).
    crates = [p for p in hall["Placeable List"][1] if p["TemplateResRef"][1] == "x2_plc_bcrate1"]
    check("the hall: its crates are plot (they don't break)", crates and all(p["Plot"][1] == 1 for p in crates))

    # The owner's softlock (2026-11-10): with the dying / death / respawn events empty, a PC who goes down with no
    # henchman standing stays down for good. The module runs the game's standard scripts - the base game's own, so
    # nothing is copied in - and each one must exist in the install.
    events = {"Mod_OnPlrDying": "nw_o0_dying", "Mod_OnPlrDeath": "nw_o0_death", "Mod_OnSpawnBtnDn": "nw_o0_respawn"}
    for field, script in events.items():
        check("the module: %s runs %s" % (field, script), ifo[field][1] == script, ifo[field][1])
        check("the game has %s.ncs" % script, game.resource(script, 2010) is not None)

print(f"FAILED: {len(fails)}" if fails else "all build checks pass")
sys.exit(1 if fails else 0)
