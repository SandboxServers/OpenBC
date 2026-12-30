#!/usr/bin/env python3
"""Turns what the original's games wrote about a flight (the stock pilot's logs) into the
events our own server and bots tell, so that one query compares the two. Standard library
only; the run folder is only read.

    python tools/telemetry/stock.py FOLDER... [--out FILE | --config writer.json]

Every line of every log becomes a row: ship.state, ship.systems, shot.launch and
shot.state under our own names, the rest as pilot.<kind> with the line's words. A flight
with a packet log (<name>.packets.trace) also has net.packet.in/out and msg.in/out. `server` says which server
the flight was against, `source` which log saw it (server, alpha, beta, ...). Hull and
shields are in per cent here (hull_pct, shield_pct.*): the original tells no points.

A flight against our server that told no telemetry of its own has the server's side from
its track file (server.tsv) instead, under source "server track": ship.state and
ship.systems in the same shape, and track.spawn, track.hit, track.death, track.gone."""

import argparse
import datetime
import glob
import hashlib
import itertools
import json
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

import mods                                                       # noqa: E402
import store                                                      # noqa: E402
import wire_view                                                  # noqa: E402
from bot_fight import run_name                                    # noqa: E402
from world_check import percent, percents, systems_of             # noqa: E402

QUIET_S = 60
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FACES = ("front", "rear", "top", "bottom", "left", "right")
LOG = re.compile(r"(server|[a-z]+?\d*)\.log$")
TRACE = re.compile(r"(server|[a-z]+?\d*)\.packets\.trace$")
KINDS = {0x00: "Keepalive", 0x01: "ACK", 0x03: "Connect", 0x04: "Boot", 0x05: "ConnectACK",
         0x06: "Disconnect", 0x32: "Reliable"}
PASSWORD_AT = 11        # a request to connect ends with the password, which is never told
CHOSEN = re.compile(r"ship (\d+) chosen")
# Where modded flights are flown, for one whose record does not say.
MODDED = re.compile(r"(?:^|[/\\])OBC-wt-modded(?:[/\\]|$)|[/\\]openbc[/\\]modded[/\\]", re.I)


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


def mod_of(folder):
    """The mod a flight was flown with, "name version" as its record says; "unnamed" for
    one that says nothing but has other game files than stock, or lies with the modded
    flights; "" for the stock game."""
    try:
        with open(os.path.join(folder, "run.json"), encoding="utf-8") as f:
            about = json.load(f)
        said, other = str(about.get("mod") or ""), mods.modded(about)
    except (OSError, ValueError, AttributeError):
        said, other = "", None
    if not said and (other or MODDED.search(os.path.abspath(folder))):
        said = "unnamed"
    return mods.name_of(said)


def unnamed(made, mod):
    """A modded flight's rows with the mod's name and numbers, and none of its texts: only
    our own words are left of the strings."""
    for r in made:
        ours = ("from", "capture") + (("kind", "name") if r["event"].startswith("msg.") else ())
        r["s"] = {k: v for k, v in r["s"].items() if k in ours}
        if r["event"] == "producer.start":
            r["s"]["mod"] = mod
        yield r


def rows(folder, species=None):
    """Every row of one flight, without the mod's texts when it was flown with one."""
    mod = mod_of(folder)
    if not mod:
        species = classes() if species is None else species
        return itertools.chain(log_rows(folder, species), track_rows(folder, species))
    return unnamed(log_rows(folder, {}), mod)      # no stock names for a mod's numbers


def log_rows(folder, species):
    """Every row of one flight, log by log."""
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
        """The species number of the ship of that name first seen then."""
        found = [s for t, player, s in chosen if player == name and t <= when + 1.0]
        return found[-1] if found else None

    run = run_name(folder)      # as our own server and bots call it
    scene, told_of = "", {"from": "pilot log"}
    try:        # the flight's record, as the runner writes it: "scene name revision"
        with open(os.path.join(folder, "run.json"), encoding="utf-8") as f:
            about = json.load(f)
            words = str(about.get("scene") or "").split()
            scene = words[0] if words else ""
            if about.get("capture"):    # its pilots told every step, not every second
                told_of["capture"] = "1"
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

        yield row(float(said[0][1]), "producer.start", {}, told_of)
        for field in said:
            out = event(field, lambda obj: species.get(of.get(obj)), ships, waiting, seen)
            if field[2] == "ship" and len(field) >= 16:
                number = int(field[4]) & 0xFFFFFFFF
                if number not in of:        # a number is a new ship's when first seen
                    of[number] = flown(field[3], float(field[1]))
                if out and of[number] is not None:      # the number stands for a mod's too
                    out[1]["species"] = of[number]
            if out:
                yield row(float(field[1]), *out)
        yield row(float(said[-1][1]), "telemetry.end", {"told": seq + 1, "lost": 0}, {})
    yield from packet_rows(folder, run, scene, server)


def track_rows(folder, species):
    """Our server's side of a flight that told no telemetry, from its track file: it has
    where every ship was and how it stood, five times a second."""
    path, log = os.path.join(folder, "server.tsv"), os.path.join(folder, "server.log")
    if not os.path.isfile(path) or glob.glob(os.path.join(glob.escape(folder),
                                                          "telemetry-server*")):
        return
    if os.path.isfile(log) and next(lines(log), None):
        return          # a pilot wrote it: the original was the server
    try:
        with open(os.path.join(folder, "run.json"), encoding="utf-8") as f:
            about = json.load(f)
        scene = (str(about.get("scene") or "").split() or [""])[0]
        build = str(about.get("openbc_build") or "").rsplit(" ", 1)[0]     # not the mark
    except (OSError, ValueError, AttributeError):
        scene, build = "", ""
    number_of = {cls: number for number, (cls, _) in species.items()}
    names_of = {cls: names for cls, names in species.values()}
    run, stem, seq, base, stood = run_name(folder), "server track", 0, None, {}
    said = {"from": stem}

    def row(wall, name, n, s):
        nonlocal seq
        seq += 1
        when = datetime.datetime.fromtimestamp(wall, datetime.timezone.utc)
        return dict(base, ts=when.strftime("%Y-%m-%d %H:%M:%S.%f"), event=name, seq=seq, n=n, s=s)

    with open(path, encoding="utf-8", errors="replace") as f:
        head = f.readline().rstrip("\n").split("\t")
        wall = 0.0
        for line in f:
            if not line.endswith("\n"):
                break
            field = dict(zip(head, line[:-1].split("\t")))
            try:
                if field["source"] != "server":
                    continue
                wall, number = int(field["wall_ms"]) / 1000, int(field["ship_id"], 0) & 0xFFFFFFFF
                n = numbers(object=number, x=float(field["x"]), y=float(field["y"]),
                            z=float(field["z"]), speed=float(field["speed"]),
                            species=number_of.get(field["class"]))
                if float(field["hull"]) >= 0:       # below: not known
                    n["hull_pct"] = float(field["hull"])
                if field["shields"] != "-":
                    for face, value in zip(FACES, field["shields"].split(",")):
                        n["shield_pct." + face] = float(value)
                parts = [float(v) for v in re.split(r"[|,]", field["subsystems"])] \
                    if field["subsystems"] != "-" else []
            except (KeyError, ValueError):
                continue
            if base is None:
                base = {"proc": int(hashlib.sha256(("%s/%s/%s" % (run, stem, wall)).encode())
                                    .hexdigest()[:13], 16),
                        "server": "ours", "run": run, "source": stem, "machine": "",
                        "scene": scene, "build": build, "slot": -1, "other": -1}
                yield row(wall, "producer.start", {}, said)
            about_ship = {"name": field["name"], "class": field["class"], "from": stem}
            if field["kind"] == "ship":
                n["dead"] = int(field["detail"] == "wreck")
                yield row(wall, "ship.state", n, about_ship)
                if parts and stood.get((number, field["name"])) != parts:        # only when it changes
                    stood[number, field["name"]] = parts
                    names = names_of.get(field["class"], [])
                    if len(names) != len(parts):
                        names = ["system%d" % i for i in range(len(parts))]
                    values = {"object": number}
                    for key, value in zip(names, parts):
                        values[key if key not in values else "%s 2" % key] = value
                    yield row(wall, "ship.systems", values, dict(about_ship, unit="per cent"))
            else:
                if field["detail"] != "-":
                    about_ship["detail"] = field["detail"]
                yield row(wall, "track." + field["kind"], n, about_ship)
    if base is not None:
        yield row(wall, "telemetry.end", {"told": seq + 1, "lost": 0}, {})


def opcode_names():
    """{opcode: name}, from the server's own table, so that both sides say the same."""
    with open(os.path.join(ROOT, "include", "openbc", "opcodes.h"), encoding="utf-8") as f:
        values = dict(re.findall(r"#define\s+(BC_(?:OP|MSG)_\w+)\s+(0x[0-9A-Fa-f]+|\d+)",
                                 f.read()))
    with open(os.path.join(ROOT, "src", "shared", "protocol", "opcodes.c"),
              encoding="utf-8") as f:
        said = re.findall(r'case\s+(BC_(?:OP|MSG)_\w+):\s*return\s+"(\w+)"', f.read())
    return {int(values[k], 0): name for k, name in said if k in values}


def wire(data):
    """(type, flags, number, payload) for each message of a packet, as the server's own
    transport.c reads it."""
    at = 2
    for _ in range(data[1]):
        if at >= len(data):
            return
        kind = data[at]
        if kind == 0x01:                    # an acknowledgement
            size = 5 if data[at + 3] & 1 else 4
            yield kind, data[at + 3], data[at + 1] | data[at + 2] << 8, data[at + 4:at + size]
        elif kind == 0x02:
            size = 1
            yield kind, 0, 0, b""
        elif kind == 0x32:
            word = data[at + 1] | data[at + 2] << 8
            size, flags = word & 0x1FFF, word >> 8
            if size < 3 or (flags & 0x80 and size < 5) or at + size > len(data):
                return
            if flags & 0x80:
                yield kind, flags, data[at + 3] | data[at + 4] << 8, data[at + 5:at + size]
            else:
                yield kind, flags, 0, data[at + 3:at + size]
        else:
            size = data[at + 1]
            if size < 2 or at + size > len(data):
                return
            yield kind, 0, 0, data[at + 2:at + size]
        at += size


def packet_events(line, names):
    """The events of one line of openbc-clock.dll's packet log, with their time: the packet
    and each message of it, repeats and all, as ours are told. None for other lines."""
    field = line.rstrip("\n").split("\t")
    if len(field) != 6 or field[2] not in "<>":
        return None
    wall, data = int(field[0]) / 1e6, bytes.fromhex(field[5])
    if len(data) < 2 or data[0] == 0x5C:        # a question from the server list
        return None
    data = wire_view.decrypt(data)
    way = "out" if field[2] == ">" else "in"
    host = field[3].rsplit(":", 1)[0]
    peer = int(host.rsplit(".", 1)[-1])         # which player in the lab, not an address
    told = [("net.packet." + way,
             {"len": len(data), "msgs": data[1], "direction": data[0], "peer": peer}, {})]
    try:
        for kind, flags, number, payload in wire(data):
            game = kind == 0x32
            fragment = game and bool(flags & 0x20)
            code = payload[0] if game and not fragment and payload else -1
            shown = payload[:PASSWORD_AT] if kind == 0x03 else payload
            told.append(("msg." + way,
                         {"type": kind, "flags": flags, "seq": number, "len": len(payload),
                          "opcode": code, "fragment": int(fragment), "peer": peer,
                          "reliable": 0 if kind == 0x01 else int(bool(flags & 0x80))},
                         {"kind": KINDS.get(kind, "?"), "name": names.get(code, ""),
                          "bytes": shown.hex()}))
    except IndexError:
        pass                                    # a packet cut short: what was read stands
    return wall, told


def packet_rows(folder, run, scene, server):
    """Every row of the flight's packet logs, one producer a log."""
    names = None
    for file in sorted(f for f in os.listdir(folder) if TRACE.match(f)):
        names = names or opcode_names()
        stem, seq, proc, base, wall = TRACE.match(file)[1], 0, None, None, 0.0

        def row(name, n, s):
            nonlocal seq
            seq += 1
            when = datetime.datetime.fromtimestamp(wall, datetime.timezone.utc)
            return dict(base, ts=when.strftime("%Y-%m-%d %H:%M:%S.%f"), event=name, seq=seq,
                        n=n, s=s)

        with open(os.path.join(folder, file), encoding="ascii", errors="replace") as f:
            for line in f:
                if not line.endswith("\n"):
                    break
                try:
                    got = packet_events(line, names)
                except (ValueError, IndexError):
                    continue
                if not got:
                    continue
                wall = got[0]
                if proc is None:
                    proc = int(hashlib.sha256(("%s/%s/packets/%s" % (run, stem, wall))
                                              .encode()).hexdigest()[:13], 16)
                    base = {"proc": proc, "server": server, "run": run, "source": stem,
                            "machine": "", "scene": scene, "build": "original", "slot": -1,
                            "other": -1}
                    yield row("producer.start", {}, {"from": "packet log", "capture": "1"})
                for name, n, s in got[1]:
                    yield row(name, n, s)
        if proc is not None:
            yield row("telemetry.end", {"told": seq + 1, "lost": 0}, {})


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
