#!/usr/bin/env python3
"""Fly bots against each other, unattended, and check what the damage was.

  staged_fights.py --bin build-win --out fights/          every fight, once
  staged_fights.py --bin build-win --out fights/ --minutes 60
                                                          again and again
  staged_fights.py --bin build-win --out fights/ --host 127.0.0.1:22101
                                       the same against a game that is running,
                                       such as a stock dedicated server
  staged_fights.py --bin build-win --out fights/ --stock LAB [--launcher PLAY]
                                       the same on the original dedicated server,
                                       then the original client on our server and
                                       on its own; LAB: see stock_lab.py

What a hit should do is worked out here from the ship data and the rules of the
original game, not taken from the server's own code, and compared with what the
bots were shown. Fights run at the same time, each on a server of its own; with
--host they run one after another. Writes results.tsv: passed, failed or
unavailable for each check. Exits with 1 if anything failed.
"""

import argparse
import concurrent.futures
import json
import math
import os
import random
import re
import socket
import subprocess
import sys
import time

import compare_tracks
import stock_lab

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(ROOT, "data", "vanilla-1.1")
FIRST_PORT = 23300
EXE = ".exe" if os.name == "nt" else ""
SPAWN_SEC = 6           # to join and appear


# --- Rules of the original game ---

BEAM_RISE = 0.6         # charging and growing, before a beam does damage
BEAM_GROW = 0.25        # of that, time that already uses charge
BEAM_LUMP = 0.5         # it does damage whenever it was on target this long
SHIELD_EFFICIENCY = 0.85
REAR = 1                # among the six facings
PHASER_LEVEL = 0.5      # at the normal power setting
RADIUS_GUESS = 1.4
TUBE_GAP = 0.5          # between two torpedo tubes of a ship


def ship(name):
    folder = os.path.join(DATA, "ships", name)
    with open(os.path.join(folder, "ship.json"), encoding="utf-8") as f:
        s = json.load(f)
    with open(os.path.join(folder, "subsystems.json"), encoding="utf-8") as f:
        s["systems"] = json.load(f)
    if "radius" not in s:       # as the server guesses it
        reach = max(math.hypot(*x["position"]) + x["radius"] for x in s["systems"])
        s["radius"] = reach * RADIUS_GUESS
    # A phaser bank is an arc: it is hit in the middle of it.
    for x in s["systems"]:
        if x["type"] == "phaser":
            x["arc_centre"] = x["position"]
            x["position"] = arc_point(x, sum(x["arc_width"]) / 2)
    return s


def arc_point(bank, angle):
    """Where a beam leaves a bank at a width angle."""
    f, u = bank["forward"], bank["up"]
    right = [f[1] * u[2] - f[2] * u[1], f[2] * u[0] - f[0] * u[2],
             f[0] * u[1] - f[1] * u[0]]
    return [c + a * math.cos(angle) * bank["length"] + b * math.sin(angle) * bank["width"]
            for c, a, b in zip(bank.get("arc_centre", bank["position"]), f, right)]


def collision_damage(force, mass, contacts):
    strength = force / mass / contacts
    return strength * 900 + 500 if strength > 0.01 else strength


def through_shield(level, top, damage):
    """What a hit leaves of a facing, and what it lets through."""
    p = level / top
    if p < 0.1:
        return level, damage
    bleed = (1 - (p - 0.1) * 2) * 0.6 if p < 0.6 else 0.0
    level -= (1 - bleed) * damage
    passed = bleed * damage
    if level < 0:
        passed -= level
        level = 0.0
    return level, passed


def recharge(s):
    return s["shield_recharge"][REAR] * SHIELD_EFFICIENCY


def after(hits, top, recharge, gap):
    """A whole facing and the hull damage after volleys of hits, gap seconds
    apart, while the facing recharges."""
    level, hull = top, 0.0
    for volley in hits:
        level = min(top, level + recharge * gap)
        for damage in volley:
            level, passed = through_shield(level, top, damage)
            hull += passed
    return level, hull


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def bears(bank, target):
    """Is a point in the ship's own frame inside a bank's arc?"""
    f, u = bank["forward"], bank["up"]
    d = [a - b for a, b in zip(target, bank["arc_centre"])]
    right = [f[1] * u[2] - f[2] * u[1], f[2] * u[0] - f[0] * u[2],
             f[0] * u[1] - f[1] * u[0]]
    width = math.atan2(dot(d, right), dot(d, f))
    start = arc_point(bank, width)
    out = [a - b for a, b in zip(start, bank["arc_centre"])]
    d = [a - b for a, b in zip(target, start)]
    height = math.atan2(dot(d, u), dot(d, out) / math.hypot(*out))
    return (min(bank["arc_width"]) <= width < max(bank["arc_width"]) and
            min(bank["arc_height"]) <= height < max(bank["arc_height"]))


def volley(s, distance, target):
    """Lumps of damage of the full charges at a ship dead ahead. They are aimed at
    the middle of its hull, which up close is too low for some ships' arcs."""
    hull = next(x["position"] for x in target["systems"]
                if x["type"] == "hull" and x["name"] != "Bridge")
    at = (hull[0], distance + hull[1], hull[2])
    banks = [b for b in s["systems"]
             if b["type"] == "phaser" and bears(b, at)]
    turns = [[b] for b in banks] if s["phasers_single"] else [banks]
    lumps = []
    for turn in turns:
        left = turn[0]["max_charge"] / turn[0]["discharge_rate"] - BEAM_GROW
        while left > 1e-6:
            lump = min(BEAM_LUMP, left)
            lumps.append([b["max_damage"] * PHASER_LEVEL * lump for b in turn])
            left -= lump
    return lumps


CONTACT_RADIUS = 1.5
CONTACT_DEPTH = 180 / 255       # where the bots say they were touched


def collide(s, force, ahead, contacts, moved=0.0):
    """Hull left (percent) and whether the ship is lost, after a collision dead
    ahead or astern. Each contact hurts the hull and every system in its reach;
    the next one does what those had no health left for. An original server works
    it out a frame after the report, when the ship has moved on past the contact."""
    health = {i: x["max_condition"] for i, x in enumerate(s["systems"])}
    hull = next(i for i, x in enumerate(s["systems"])
                if x["type"] == "hull" and x["name"] != "Bridge")
    health[hull] = s["hull_hp"]
    damage = collision_damage(force, s["mass"], contacts)
    for n in range(contacts):
        side = 0 if contacts == 1 else 0.3 if n == 0 else -0.3
        length = math.hypot(side, 1)
        depth = s["radius"] * CONTACT_DEPTH
        at = (side / length * depth, (1 if ahead else -1) / length * depth - moved, 0)
        over = 0.0
        for i, x in enumerate(s["systems"]):
            reached = i == hull or (
                x["is_targetable"] and health[i] > 0 and
                math.dist(at, x["position"]) < x["radius"] + CONTACT_RADIUS)
            if reached:
                over += max(0.0, damage - health[i])
                health[i] = max(0.0, health[i] - damage)
        damage = over
    lost = any(health[i] <= 0 for i, x in enumerate(s["systems"])
               if x["is_critical"] or i == hull)
    return 100 * health[hull] / s["hull_hp"], lost


# --- Running a fight ---

class Unavailable(Exception):
    pass


class Fight:
    """One game: its programs, their files, and the checks made of it."""

    def __init__(self, name, args, port, folder, rng):
        self.name, self.args, self.rng = name, args, rng
        self.folder = folder
        self.stock = bool(args.host)        # is the server the original one?
        self.host = args.host or f"127.0.0.1:{port}"
        self.games = []
        self.port = port
        self.procs, self.checks = [], []
        self.bots = 0
        os.makedirs(folder, exist_ok=True)

    def path(self, name):
        return os.path.join(self.folder, name)

    def program(self, name):
        path = os.path.join(self.args.bin, name + EXE)
        if not os.path.exists(path):
            raise Unavailable(f"no {path}")
        return os.path.abspath(path)

    def start(self, name, options, output):
        env = dict(os.environ, __COMPAT_LAYER="RunAsInvoker")
        with open(self.path(output), "w", encoding="utf-8") as out:
            p = subprocess.Popen([self.program(name)] + options, cwd=ROOT, env=env,
                                 stdout=out, stderr=subprocess.STDOUT,
                                 stdin=subprocess.DEVNULL)
        self.procs.append(p)
        return p

    def original(self, game):
        """Start an original game, which stops with the fight."""
        game.__enter__()
        self.games.append(game)
        return game

    def serve(self, *extra, **orders):
        if self.args.stock and self.stock:
            game = self.original(stock_lab.dedi(self.args.stock, self.path("server.log"),
                                                self.args.launcher, often=1, **orders))
            if not game.state("hosting", 40):
                raise Unavailable("the original server did not start")
        if self.stock:
            return
        self.start("openbc-server",
                   ["-p", str(self.port), "--no-master", "--bind", "127.0.0.1", "--max", "8",
                    "--data", DATA, "--log-file", self.path("server.log"),
                    "--track", self.path("server.tsv"), *extra], "server.out")
        time.sleep(1)
        if self.procs[-1].poll() is not None:
            raise Unavailable("the server did not start, see server.out")

    def fly(self, seconds, **options):
        """Start bots that leave after so many seconds."""
        self.bots += 1
        tag = "bots" if self.bots == 1 else f"bots{self.bots}"
        args = ["--join", self.host, "--data", DATA, "--duration", str(seconds),
                "--answers", os.path.join(ROOT, "manifests",
                                          "vanilla-1.1-answers.txt"),
                "--track", self.path(tag + ".tsv"), "-v"]
        if self.stock:      # it takes one player from each address
            args += ["--from", f"127.0.0.{2 + 10 * (self.bots - 1)}"]
        for key, value in options.items():
            args += ["--" + key, str(value)]
        return self.start("openbc-bot", args, tag + ".out")

    def wait(self, proc, seconds):
        end = time.time() + seconds + 15
        while proc.poll() is None:
            if time.time() > end:
                raise TimeoutError(f"the bots were still running after {seconds + 15} s")
            self.watch(0.2)

    def watch(self, seconds):
        """Let time pass, collecting what original games report."""
        end = time.time() + seconds
        while time.time() < end:
            for game in self.games:
                game.poll()
            time.sleep(0.1)

    def stop(self):
        for game in self.games:
            game.__exit__()
        self.games = []
        for p in reversed(self.procs):
            if p.poll() is None:
                p.terminate()
        for p in self.procs:
            try:
                p.wait(5)
            except subprocess.TimeoutExpired:
                p.kill()

    def mode(self):
        """What the server says it is doing, as the server browser asks it."""
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.settimeout(1)
            try:
                s.sendto(b"\\status\\", ("127.0.0.1", self.port))
                answer = s.recv(2048).decode("latin-1").split("\\")
            except OSError:
                return None
        return answer[answer.index("gamemode") + 1] if "gamemode" in answer else None

    # --- What came of it ---

    def text(self, tag="bots"):
        with open(self.path(tag + ".out"), encoding="utf-8", errors="replace") as f:
            return f.read()

    def seen(self, name, tag="bots"):
        """Everything the bots were shown of a player's ship."""
        rows = compare_tracks.load(self.path(tag + ".tsv"))
        return [r for r in rows if r["name"] == name]

    def shown(self, tag):
        """All ships in one of the tracks."""
        return compare_tracks.load(self.path(tag + ".tsv"))

    @staticmethod
    def while_told(ships, server):
        """An original server tells a player little once they have no ship. The
        track is the first bot's, so drop what it still shows once the server has
        taken the wreck away."""
        own = [r for rows in ships.values() for r in rows if r["name"] == "Bot"]
        died = max((r["t"] for r in own if r["kind"] == "death"), default=None)
        if died is None or any(r["t"] > died + 1000 and r["kind"] == "spawn" for r in own):
            return ships
        gone = max((r["t"] for rows in server.values() for r in rows
                    if r["name"] == "Bot"), default=died)
        return {i: kept for i, rows in ships.items()
                if (kept := [r for r in rows if r["t"] <= gone])}

    def check(self, what, ok, detail=""):
        self.checks.append((what, "passed" if ok else "failed", detail))

    def expect(self, what, got, want, slack):
        self.check(what, got is not None and abs(got - want) <= slack,
                   f"got {'nothing' if got is None else format(got, '.1f')}, "
                   f"expected {want:.1f} within {slack:.1f}")

    def standard_checks(self, tags=("bots",)):
        for game in self.games:
            self.check(f"the original {os.path.basename(game.folder)} did not crash",
                       game.crashes() == 0, f"{game.crashes()} crash reports")
        for tag in tags:
            if tag.startswith("bots"):
                bad = re.findall(r"could not decode.*", self.text(tag))
                self.check(f"{tag} understood every message", not bad,
                           bad[0] if bad else "")
            if self.stock and not self.args.stock:
                self.checks.append((f"{tag} and server agree", "unavailable",
                                    "a stock server keeps no track"))
                continue
            wrong, compared = [], 0
            server = compare_tracks.by_ship(
                compare_tracks.load(self.path("server.tsv")))
            shown = compare_tracks.by_ship(
                compare_tracks.load(self.path(tag + ".tsv")))
            stock = self.stock or tag == "client"
            if self.stock and tag == "bots":
                shown = self.while_told(shown, server)
            for ship_id, rows in shown.items():
                if ship_id not in server:
                    wrong.append(f"{ship_id} is not on the server")
                    continue
                place, health = compare_tracks.differences(
                    server[ship_id], rows,
                    compare_tracks.STOCK_SLACK if stock else
                    compare_tracks.POSITION_SLACK)
                compared += len(place)
                for run in compare_tracks.lasting(place) + compare_tracks.lasting(health):
                    wrong.append(f"{rows[0]['name']}: {run[2]}")
            self.check(f"{tag} and server agree", not wrong and compared > 0,
                       "; ".join(wrong[:3]) or f"{compared} moments")


def facing(rows, index):
    """The lowest a shield facing was shown at, percent."""
    levels = [r["shields"][index] for r in rows if r["shields"]]
    return min(levels) if levels else None


def lowest_hull(rows):
    levels = [r["hull"] for r in rows if r["hull"] is not None]
    return min(levels) if levels else None



def ram(f, contacts=1):
    """One ship runs into another at rest; both are hurt by the force reported."""
    a = f.rng.choice(["galaxy", "nebula", "akira", "sovereign"])
    b = f.rng.choice(["galaxy", "nebula", "akira", "sovereign"])
    gap = f.rng.randint(35, 50)
    f.serve()
    seconds = 30
    f.wait(f.fly(seconds, count=2, ship=f"{a},{b}", behavior="ram,idle",
                 target="Bot2,", pos=f"0,0,0/0,{gap},0", respawn=60,
                 contacts=contacts), seconds)
    log = f.text()
    for name, kind in (("Bot", a), ("Bot2", b)):
        s = ship(kind)
        forces = re.findall(rf"{name}: hit by \w+, force ([\d.]+)", log)
        f.check(f"{name} reported being hit", bool(forces), f"{len(forces)} times")
        if not forces:
            continue
        # At rest against full speed is as hard as it gets.
        f.check(f"{name}'s first hit has a possible force",
                0 < float(forces[0]) <= 2 * s["mass"] * 8, forces[0])
        moves = [0.02 * i for i in range(31)] if f.stock else [0.0]
        ends = [collide(s, float(forces[0]), name == "Bot", contacts, m) for m in moves]
        lost = all(end[1] for end in ends)
        levels = [r["hull"] for r in f.seen(name) if r["hull"] is not None]
        below = next((v for v in levels if v < 99.5), None)
        if lost:
            f.check(f"{name} is destroyed", f"{name}: destroyed" in log)
        # A lost ship burns: its hull goes on falling, 5% at a time.
        f.check(f"hull of {name} after the first hit, %",
                below is not None and
                any(left - (12 if gone else 1) <= below <= left + 1
                    for left, gone in ends),
                f"got {below}, expected " + " or ".join(sorted(
                    {f"{left:.1f}" + (" or up to 12 less" if gone else "")
                     for left, gone in ends})))
        # Hits go past the shields, which fall only with their generator.
        shields = [facing(f.seen(name), i) for i in range(6)]
        f.check(f"shields of {name} play no part",
                all(v is None or v > 99 or v == 0 for v in shields), str(shields))


def ram_two_contacts(f):
    """A hull that touches in two places shares the force between them."""
    ram(f, contacts=2)


def banks_fired(path, s):
    """Lumps of damage of what the banks of a ship on an original server spent. It
    sometimes drops a beam when it corrects the heading of another player's ship,
    and a bank that has stopped needs most of its charge to start again."""
    banks = [b for b in s["systems"] if b["type"] == "phaser"]
    spent, last = [], None
    with open(path, encoding="utf-8", errors="replace") as log:
        for line in log:
            cells = line.rstrip("\n").split("\t")
            if len(cells) < 7 or cells[2:4] != ["banks", "Bot"]:
                continue
            now = [(float(c), lit == "1") for c, _, lit in
                   (x.split("/") for x in cells[6].split())]
            for i, (charge, lit) in enumerate(now):
                if last and lit and not last[i][1]:
                    spent.append([i, 0.0])
                if last and charge < last[i][0]:
                    turn = next((t for t in reversed(spent) if t[0] == i), None)
                    if turn:
                        turn[1] += last[i][0] - charge
            last = now
    lumps = []
    for i, charge in spent:
        left = charge / banks[i]["discharge_rate"] - BEAM_GROW
        while left > 1e-6:
            lump = min(BEAM_LUMP, left)
            lumps.append([banks[i]["max_damage"] * PHASER_LEVEL * lump])
            left -= lump
    return lumps


def phaser_volley(f):
    """A full charge of phasers from dead astern, on whole shields. The target is
    an Akira because the middle of its hull, which is aimed at, is level with its
    centre. A Galaxy's is lower, on the edge of some ships' arcs, where rounding
    decides which banks fire."""
    a = f.rng.choice(["galaxy", "nebula", "akira", "sovereign"])
    b = "akira"
    f.serve(banks=1)
    seconds = SPAWN_SEC + 26
    f.wait(f.fly(seconds, count=2, ship=f"{a},{b}", behavior="attack,idle",
                 weapons="phasers,none", capture=f.path("messages.txt"), pos="0,0,0/0,28,0"), seconds)
    s, t = ship(a), ship(b)
    top = t["shield_hp"][REAR]
    hits = volley(s, 28, t)
    if f.stock:
        fired = banks_fired(f.path("server.log"), s)
        f.check("most of the charge was fired", len(fired) > len(hits) / 2,
                f"{len(fired)} of {len(hits)} hits")
        hits = fired
    level, hull = after(hits, top, recharge(t), BEAM_LUMP)
    rows = f.seen("Bot2")
    f.check("phasers were fired", "phasers on Bot2" in f.text())
    f.expect("rear shield left, %", facing(rows, REAR), 100 * level / top,
             2.5 if f.stock else 1.5)
    f.expect("hull left, %", lowest_hull(rows), 100 - 100 * hull / t["hull_hp"], 1.0)
    f.check("other shields untouched",
            all((facing(rows, i) or 100) > 99 for i in range(6) if i != REAR))


def torpedo_salvo(f):
    """The forward tubes, one after another, on whole shields."""
    a = f.rng.choice(["galaxy", "nebula", "akira", "sovereign", "birdofprey", "vorcha",
                      "keldon"])
    b = "galaxy"
    f.serve()
    seconds = SPAWN_SEC + 14
    f.wait(f.fly(seconds, count=2, ship=f"{a},{b}", behavior="attack,idle",
                 weapons="torpedoes,none", pos="0,0,0/0,28,0"), seconds)
    s, t = ship(a), ship(b)
    tubes = [x for x in s["systems"] if x["type"] == "torpedo_tube" and
             x["direction"][1] > 0.9]
    kind = next(p for p in PROJECTILES if p["net_type_id"] == s["torpedo_types"][0])
    top = t["shield_hp"][REAR]
    level, hull = after([[kind["damage"]]] * len(tubes), top,
                        recharge(t), TUBE_GAP)
    rows = f.seen("Bot2")
    fired = len(re.findall(r"Bot: torpedo \d+", f.text()))
    f.check("one torpedo from each forward tube", fired == len(tubes),
            f"{fired} of {len(tubes)}")
    f.expect("rear shield left, %", facing(rows, REAR), 100 * level / top, 1.5)
    f.expect("hull left, %", lowest_hull(rows), 100 - 100 * hull / t["hull_hp"], 1.0)


def power_sliders(f):
    """Shields come back faster or slower as the owner sets their power."""
    f.serve()
    seconds = SPAWN_SEC + 22      # before the second torpedo
    settings = {"Bot3": 125, "Bot4": 50}
    f.wait(f.fly(seconds, count=4, ship="keldon,keldon,shuttle,shuttle",
                 behavior="attack,attack,idle,idle", target="Bot3,Bot4,Bot,Bot2",
                 weapons="torpedoes,torpedoes,none,none", power="100,100,125,50",
                 pos="0,0,0/80,0,0/0,20,0/80,20,0"), seconds)
    t = ship("shuttle")
    for name, percent in settings.items():
        rows = [r for r in f.seen(name) if r["shields"]]
        low = min(rows, key=lambda r: r["shields"][REAR], default=None)
        rate = None
        if low and low["shields"][REAR] < 60:
            later = [r for r in rows if low["t"] + 14000 <= r["t"] <= low["t"] + 16000]
            if later:
                rate = ((later[0]["shields"][REAR] - low["shields"][REAR]) * 1000 /
                        (later[0]["t"] - low["t"]))
        want = 100 * recharge(t) / t["shield_hp"][REAR] * percent / 100
        f.expect(f"rear shield regained at {percent}% power, % a second", rate, want, 0.2)


def kill_and_return(f):
    """A ship is shot to pieces, the right player gets it, and it comes back.
    A limit of 1 is ten thousand points, not one kill: the fight goes on."""
    f.serve("--frag-limit", "1")
    seconds = 60
    f.wait(f.fly(seconds, count=2, ship="sovereign,shuttle", behavior="attack,idle",
                 pos="0,0,0/0,26,0", respawn=5), seconds)
    log = f.text()
    kills = re.findall(r"Bot2: destroyed by player (-?\d+)", log)
    f.check("the target was destroyed", bool(kills), f"{len(kills)} times")
    if f.stock:
        f.checks.append(("the kill goes to the right player", "unavailable",
                         "player numbers depend on who else is there"))
    else:
        f.check("the kill goes to the right player",
                bool(kills) and set(kills) == {"2"}, " ".join(kills))
    ids = {r["ship_id"] for r in f.seen("Bot2")}
    f.check("it came back as a new ship", len(ids) >= 2, " ".join(sorted(ids)))


def melee(f, count=6, seconds=75):
    """Everyone against everyone, with what each is shown compared."""
    kinds = [f.rng.choice(["galaxy", "nebula", "akira", "sovereign"])
             for _ in range(count)]
    places = "/".join(f"{f.rng.randint(-60, 60)},{f.rng.randint(-60, 60)},"
                      f"{f.rng.randint(-20, 20)}" for _ in kinds)
    f.serve("--frag-limit", "50")
    f.wait(f.fly(seconds, count=count, ship=",".join(kinds), behavior="attack",
                 pos=places, respawn=8), seconds)
    log = f.text()
    f.check("everybody got a ship",
            len(set(re.findall(r"(\w+): \w+ 0x\w+ at \(", log))) == count)
    f.check("shots were fired", "phasers on" in log and "torpedo 1" in log)
    kills = re.findall(r"destroyed by player (-?\d+)", log)
    if kills:
        f.check("no death without a cause", all(k != "-1" for k in kills),
                f"{len(kills)} deaths, by {' '.join(kills)}")
    else:
        f.checks.append(("no death without a cause", "unavailable", "nobody died"))


def late_joiner(f):
    """Somebody joins a fight that is under way and is shown the same as others."""
    f.serve("--frag-limit", "50")
    first = f.fly(50, count=3, ship="galaxy,nebula,sovereign", behavior="attack",
                  pos="0,0,0/0,30,0/30,10,0", respawn=8)
    f.watch(20)
    second = f.fly(24, count=1, name="Late", ship="akira", behavior="circle",
                   pos="120,120,0")
    f.wait(second, 24)
    f.wait(first, 50)
    names = {r["name"] for r in compare_tracks.load(f.path("bots2.tsv"))}
    f.check("the late one sees everybody", {"Bot", "Bot2", "Bot3"} <= names,
            " ".join(sorted(names)))
    f.standard_checks(("bots2",))


def empty_then_full(f):
    """The time of an empty server does not run out, and it takes as many as it says."""
    if f.stock:
        raise Unavailable("the original stays shut once its time is up")
    f.serve("--time-limit", "1", "--max", "3")
    f.watch(66)
    f.wait(f.fly(8, count=4, ship="shuttle", behavior="idle",
                 pos="0,0,0/40,0,0/80,0,0/120,0,0"), 8)
    f.watch(1)
    log = open(f.path("server.log"), encoding="utf-8", errors="replace").read()
    f.check("open after its time has passed", "spawned object" in log)
    f.check("two seats, two players", log.count("spawned object") == 2,
            f"{log.count('spawned object')} got a ship")


def next_round(f):
    """A round runs out of time, and the next one starts with the same players."""
    if f.stock:
        raise Unavailable("on the original only a host who plays can start a round")
    f.serve("--time-limit", "1", "--restart-after", "3")
    bots = f.fly(78, count=2, ship="galaxy", behavior="idle", pos="0,0,0/40,0,0")
    modes = []
    while bots.poll() is None and len(modes) < 300:
        modes.append(f.mode())
        f.watch(0.3)
    f.wait(bots, 78)
    modes = [m for m in modes if m]
    changes = [m for i, m in enumerate(modes) if i == 0 or m != modes[i - 1]]
    f.check("says when it is between rounds",
            changes == ["openplaying", "debriefing", "openplaying"], str(changes))
    log = open(f.path("server.log"), encoding="utf-8", errors="replace").read()
    before, _, after = log.partition("Next round")
    f.check("the round ended", "Time limit reached" in before)
    f.check("both came back in the next", after.count("spawned object") == 2,
            f"{after.count('spawned object')} did")


def captured_stock_hits(f):
    """The three collisions captured from a stock server, hit for hit."""
    out = f.path("captured.out")
    with open(out, "w", encoding="utf-8") as log:
        code = subprocess.run([f.program("tests/test_collision_damage")], cwd=ROOT,
                              stdout=log, stderr=subprocess.STDOUT, timeout=60,
                              env=dict(os.environ, __COMPAT_LAYER="RunAsInvoker")
                              ).returncode
    f.check("same systems lost as on the stock server", code == 0, f"exit {code}")


# --- With the original client ---

def client_fight(f, ship, bot, gap, orders, behavior="idle", weapons="all"):
    """An original client in one ship meets a bot in another, dead ahead."""
    f.serve()
    seconds = 55
    bots = f.fly(seconds, count=1, ship=bot, behavior=behavior, weapons=weapons,
                 pos=f"0,{gap},0", respawn=60)
    f.watch(4)
    client = f.original(stock_lab.client(
        f.args.stock, f.path("client.log"), f.args.launcher, name="Stock", ship=ship,
        at="0 0 0", target="Bot", often=1, do="hold"))
    flying = client.state("flying", 30)
    f.check("the original client joined and got a ship", bool(flying))
    if flying:
        f.watch(3)          # everybody sees everybody whole first
        client.order(do=orders)
    f.wait(bots, seconds)
    errors = [x for x in client.lines if x[2] == "error"]
    f.check("the pilot had no trouble", not errors, "\t".join(errors[0]) if errors else "")
    f.standard_checks(("client",))
    names = {r["name"] for r in f.shown("client")}
    f.check("the client sees both ships", {"Bot", "Stock"} <= names, " ".join(names))


def client_rams_bot(f):
    """The original client flies into a bot, and both sides report it."""
    client_fight(f, 1, "galaxy", 45, "ram")
    f.check("the bot reported being hit", "Bot: hit by Stock" in f.text())
    if not f.stock:
        with open(f.path("server.log"), encoding="utf-8", errors="replace") as log:
            hits = re.findall(r"Collision: (\w+) took ([\d.]+) damage", log.read())
        f.check("the client's own report hurt its ship",
                any(n == "Stock" and float(d) > 500 for n, d in hits), str(hits[:4]))
    for name in ("Stock", "Bot"):
        low = lowest_hull([r for r in f.shown("client") if r["name"] == name])
        f.check(f"{name} is hurt on the client's screen", low is not None and low < 97,
                f"{low}%")


def client_fires_phasers(f):
    """Phasers of the original client on a bot's whole rear shield."""
    client_fight(f, 5, "galaxy", 28, "phasers")
    s, t = ship("sovereign"), ship("galaxy")
    level, _ = after(volley(s, 28, t)[:10], t["shield_hp"][REAR], recharge(t), BEAM_LUMP)
    rows = [r for r in f.shown("server") if r["name"] == "Bot"]
    got = facing(rows, REAR)
    # The other banks follow, and the first again: at least one full charge.
    f.check("rear shield lost at least one bank's charge", got is not None and
            got <= 100 * level / t["shield_hp"][REAR] + 1.5, f"{got}%")


def client_fires_torpedoes(f):
    """Torpedoes of the original client on a bot's whole rear shield."""
    client_fight(f, 3, "galaxy", 28, "torpedoes")
    rows = [r for r in f.shown("server") if r["name"] == "Bot"]
    got = facing(rows, REAR)
    f.check("rear shield was hit", got is not None and got < 95, f"{got}%")


def bot_attacks_client(f):
    """A bot shoots at the original client with everything."""
    client_fight(f, 3, "sovereign", 40, "hold", behavior="attack")
    rows = [r for r in f.shown("client") if r["name"] == "Stock"]
    low = min((min(r["shields"]) for r in rows if r["shields"]), default=None)
    f.check("the client's shields fall on its own screen", low is not None and low < 95,
            f"{low}%")


WITH_CLIENT = [client_rams_bot, client_fires_phasers, client_fires_torpedoes,
               bot_attacks_client]
FIGHTS = [ram, ram_two_contacts, phaser_volley, torpedo_salvo, power_sliders,
          kill_and_return, melee, late_joiner, empty_then_full, next_round,
          captured_stock_hits]
NO_GAME = {captured_stock_hits}
PROJECTILES = []


def run(fight, args, port, folder, seed, ours=False):
    f = Fight(fight.__name__, args, port, folder, random.Random(seed))
    if ours:                # the original client only joins this port
        f.name += "_ours"
        f.stock, f.port, f.host = False, 22101, "127.0.0.1:22101"
    try:
        fight(f)
        if fight not in NO_GAME:
            f.standard_checks()
    except Unavailable as e:
        f.checks.append(("ran", "unavailable", str(e)))
    except (Exception, SystemExit) as e:            # the others go on
        f.checks.append(("ran", "failed", f"{type(e).__name__}: {e}"))
    finally:
        f.stop()
    return f


def main():
    global DATA
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--bin", default=os.path.join(ROOT, "build"),
                    help="folder with openbc-server and openbc-bot")
    ap.add_argument("--data", default=DATA, help="ship data to use")
    ap.add_argument("--out", required=True, help="new folder for the results")
    ap.add_argument("--only", help="names of fights, separated by commas")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--minutes", type=float, default=0,
                    help="start another round until this much time has passed")
    ap.add_argument("--port", type=int, default=FIRST_PORT,
                    help="first port to use; two runs at once need their own")
    ap.add_argument("--host", help="a game that is already running")
    ap.add_argument("--stock", metavar="LAB", help="folder with the original games")
    ap.add_argument("--launcher", help="openbc-play, to start those with")
    args = ap.parse_args()
    DATA = os.path.abspath(args.data)
    if args.stock:
        args.host = "127.0.0.1:22101"

    # What to fly, and whether on our server when there is an original one too
    fights = [(x, False) for x in FIGHTS]
    if args.stock:
        fights = [(x, ours) for x in WITH_CLIENT for ours in (True, False)] + fights
    names = [x.__name__ + ("_ours" if ours else "") for x, ours in fights]
    if args.only:
        wanted = args.only.split(",")
        if not set(wanted) <= set(names):
            ap.error("fights: " + ", ".join(names))
        fights = [x for x, name in zip(fights, names) if name in wanted]
    folder = os.path.join(DATA, "projectiles")
    for name in os.listdir(folder):
        with open(os.path.join(folder, name), encoding="utf-8") as p:
            PROJECTILES.append(json.load(p))
    os.makedirs(args.out, exist_ok=True)
    results = os.path.join(args.out, "results.tsv")
    if os.path.exists(results):
        ap.error(f"{results} is already there")

    counts = {"passed": 0, "failed": 0, "unavailable": 0}
    started, number = time.time(), 0
    with open(results, "w", encoding="utf-8") as out:
        out.write("round\tseed\tfight\tcheck\tresult\tdetail\n")
        while True:
            seed = args.seed + number
            number += 1
            with concurrent.futures.ThreadPoolExecutor(
                    1 if args.host else len(fights)) as pool:
                jobs = [pool.submit(run, x, args, args.port + i,
                                    os.path.join(args.out, f"{number:03}-{x.__name__}"
                                                 + ("_ours" if ours else "")),
                                    f"{seed}-{x.__name__}", ours)
                        for i, (x, ours) in enumerate(fights)]
                for job in jobs:
                    f = job.result()
                    for what, result, detail in f.checks:
                        counts[result] += 1
                        out.write(f"{number}\t{seed}\t{f.name}\t{what}\t{result}\t"
                                  f"{detail}\n")
                        if result != "passed":
                            print(f"round {number} {f.name}: {what}: {result} "
                                  f"({detail})", flush=True)
            out.flush()
            if time.time() - started >= args.minutes * 60:
                break
    print(f"{number} round(s): " + ", ".join(f"{n} {k}" for k, n in counts.items()))
    return 1 if counts["failed"] else 0


if __name__ == "__main__":
    sys.exit(main())
