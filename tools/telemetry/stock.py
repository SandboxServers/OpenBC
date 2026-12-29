#!/usr/bin/env python3
"""Turns what the original's games wrote about a flight (the stock pilot's logs) into the
events our own server and bots tell, so that one query compares the two. Standard library
only; the run folder is only read.

    python tools/telemetry/stock.py FOLDER... [--out FILE | --config writer.json]

Every line of every log becomes a row: ship.state, ship.systems, shot.launch and
shot.state under our own names, the rest as pilot.<kind> with the line's words. `server` says which server
the flight was against, `source` which log saw it (server, alpha, beta, ...). Hull and
shields are in per cent here (hull_pct, shield_pct.*): the original tells no points."""

import argparse
import datetime
import glob
import hashlib
import json
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

import store                                                      # noqa: E402
from bot_fight import run_name                                    # noqa: E402
from world_check import percent, percents, systems_of             # noqa: E402

QUIET_S = 60
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FACES = ("front", "rear", "top", "bottom", "left", "right")
LOG = re.compile(r"(server|[a-z]+?\d*)\.log$")
CHOSEN = re.compile(r"ship (\d+) chosen")


def classes():
    """{species: (class, [system names in the order the pilot lists them])}."""
    out = {}
    for path in glob.glob(os.path.join(ROOT, "data", "vanilla-1.1", "ships", "*", "ship.json")):
        with open(path, encoding="utf-8") as f:
            ship = json.load(f)
        with open(os.path.join(os.path.dirname(path), "serialization.json"),
                  encoding="utf-8") as f:
            entries = json.load(f)
        names = []
        for entry in entries:
            names.append(entry["name"])
            names += [child["name"] for child in entry.get("children", [])]
        out[ship["species_id"]] = (ship["name"], names)
    return out


def lines(path):
    """The fields of the pilot's lines; a server's log that is not a pilot's has none."""
    with open(path, encoding="utf-8", errors="replace") as f:     # as the runner writes it
        for line in f:
            if not line.endswith("\n"):
                break
            field = line[:-1].split("\t")
            if len(field) >= 3 and field[0].isdigit():
                try:
                    float(field[1])
                except ValueError:
                    continue
                yield field


def numbers(**given):
    return {k.replace("__", "."): v for k, v in given.items() if v is not None}


def event(field, class_of, ships, waiting, seen):
    """One line as (event, n, s), or None while a list of parts is not whole."""
    kind, rest = field[2], field[3:]
    try:
        if kind == "ship" and len(field) >= 16:
            number = int(field[4]) & 0xFFFFFFFF
            x, y, z, vx, vy, vz = (float(v) for v in field[6:12])
            n = numbers(object=number, player=int(field[5]), x=x, y=y, z=z, vx=vx, vy=vy, vz=vz,
                        speed=(vx * vx + vy * vy + vz * vz) ** 0.5,
                        hull_pct=percent(field[12]), dead=int(field[14] != "0"))
            for face, value in zip(FACES, percents(field[13])):
                n["shield_pct." + face] = value
            if len(field) > 15:
                for key, value in zip(("fx", "fy", "fz"), field[15].split()):
                    n[key] = float(value)
            ships[number] = field[3]
            return "ship.state", n, {"name": field[3]}
        if kind == "parts" and len(field) >= 6:
            number = int(field[3]) & 0xFFFFFFFF
            parts = waiting.setdefault(number, [])
            parts += [p for p in field[5].split("|") if p]
            if field[4] != "1":
                return None
            del waiting[number]
            values = systems_of(parts)
            name, names = class_of(number) or ("", [])
            if len(names) != len(values):
                names = ["system%d" % i for i in range(len(values))]
            n = {"object": number}
            for key, value in zip(names, values):
                n[key if key not in n else "%s 2" % key] = value
            return "ship.systems", n, {"name": ships.get(number, ""), "class": name,
                                       "unit": "per cent"}
        if kind == "shot" and len(field) >= 7:
            n = numbers(game_s=float(field[3]), object=int(field[4]) & 0xFFFFFFFF,
                        damage=float(field[6]))
            if len(field) > 7:
                for key, value in zip(("x", "y", "z"), field[7].split()):     # where it is
                    n[key] = float(value)
            # One line a tick for each shot in flight: the first is its launch.
            name = "shot.state" if n["object"] in seen else "shot.launch"
            seen.add(n["object"])
            return name, n, {"kind": field[5]}
        if kind == "power" and len(field) >= 9:
            n = numbers(game_s=float(field[3]), main=float(field[5]), backup=float(field[6]),
                        output=float(field[7]), dispensed=float(field[8]))
            return "ship.power", n, {"name": field[4]}
    except ValueError:
        pass
    return "pilot." + kind, {}, {"text": "\t".join(rest)}


def rows(folder, species=None):
    """Every row of one flight, log by log."""
    species = species or classes()
    logs = sorted(f for f in os.listdir(folder) if LOG.match(f) and f not in ("sent.log",))
    read = {f[:-4]: list(lines(os.path.join(folder, f))) for f in logs}
    # Whose pilot wrote the host's log tells which server this was.
    server = "stock" if read.get("server") else "ours"
    # Which ship a name flies, and from when: each game says what it chose.
    chosen = []
    for stem, said in read.items():
        for field in said:
            match = field[2] == "state" and len(field) > 3 and CHOSEN.match(field[3])
            if match and stem != "server":
                player = re.sub(r"\d+$", "", stem).capitalize()
                chosen.append((float(field[1]), player, int(match[1])))
    chosen.sort()

    def flown(name, when):
        """The species of the ship of that name first seen then."""
        found = [s for t, player, s in chosen if player == name and t <= when + 1.0]
        return species.get(found[-1]) if found else None

    run = run_name(folder)      # as our own server and bots call it
    scene = ""
    try:        # the flight's record, as the runner writes it: "scene name revision"
        with open(os.path.join(folder, "run.json"), encoding="utf-8") as f:
            words = str(json.load(f).get("scene") or "").split()
            scene = words[0] if words else ""
    except (OSError, ValueError, AttributeError):
        pass
    for stem, said in read.items():
        if not said:
            continue
        proc = int(hashlib.sha256(("%s/%s/%s" % (run, stem, said[0][1])).encode())
                   .hexdigest()[:13], 16)
        base = {"proc": proc, "server": server, "run": run, "source": stem, "machine": "",
                "scene": scene, "build": "original", "slot": -1, "other": -1}
        ships, waiting, seq, of, seen = {}, {}, 0, {}, set()

        def row(wall, name, n, s):
            nonlocal seq
            seq += 1
            when = datetime.datetime.fromtimestamp(wall, datetime.timezone.utc)
            return dict(base, ts=when.strftime("%Y-%m-%d %H:%M:%S.%f"), event=name, seq=seq,
                        n=n, s=s)

        yield row(float(said[0][1]), "producer.start", {}, {"from": "pilot log"})
        for field in said:
            out = event(field, of.get, ships, waiting, seen)
            if field[2] == "ship" and len(field) >= 16:
                number = int(field[4]) & 0xFFFFFFFF
                if number not in of:        # a number is a new ship's when first seen
                    of[number] = flown(field[3], float(field[1]))
            if out:
                yield row(float(field[1]), *out)
        yield row(float(said[-1][1]), "telemetry.end", {"told": seq + 1, "lost": 0}, {})


def missing(target, made):
    """The rows the store has not got, so that a load broken off is finished by the next
    one and nothing is there twice. A row is its producer's and its number."""
    if not made:
        return made
    procs = ",".join(map(str, sorted({r["proc"] for r in made})))
    run = made[0]["run"].replace("\\", "\\\\").replace("'", "\\'")
    had = store.post(target, "SELECT proc, seq FROM openbc.events WHERE run = '%s' AND proc IN (%s)"
                     % (run, procs))
    had = {tuple(map(int, line.split())) for line in had.splitlines() if line.strip()}
    return [r for r in made if (r["proc"], r["seq"]) not in had]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folders", nargs="+")
    parser.add_argument("--out", help="write the rows to this file instead of the store")
    parser.add_argument("--config")
    args = parser.parse_args(argv)
    species = classes()
    target = None if args.out else store.config(args.config)
    out = open(args.out, "w", encoding="utf-8", newline="\n") if args.out else None
    for folder in args.folders:
        # A flight still being flown would be loaded in half, and then count as loaded.
        newest = max((e.stat().st_mtime for e in os.scandir(folder) if e.is_file()), default=0)
        if time.time() - newest < QUIET_S:
            print("%s: still being written, left alone" % folder)
            continue
        made = list(rows(folder, species))
        if out:
            out.writelines(json.dumps(r) + "\n" for r in made)
            print("%s: %d rows" % (folder, len(made)))
            continue
        made = missing(target, made)
        if not made:
            print("%s: in the store already" % folder)
            continue
        for start in range(0, len(made), 20000):
            body = "\n".join(map(json.dumps, made[start:start + 20000])).encode()
            store.post(target, "INSERT INTO openbc.events FORMAT JSONEachRow", body,
                       input_format_skip_unknown_fields=1)
        print("%s: %d rows" % (folder, len(made)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
