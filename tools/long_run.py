#!/usr/bin/env python3
"""Hours of fighting on our server: eight captains who keep coming and going.

    python tools/long_run.py --bin PROGRAMS --out FOLDER [--hours 1] [--seed 1]
                             [--round 10] [--stay 120 900] [--rate 1] [--port 22608]
                             [--watch LAB [--slots FOLDER]]

Each seat is a bot of its own that fights by itself (openbc-bot --mind --deck). It
leaves after a while and comes back under the same name; now and then its line is cut
instead. One server runs all along. FOLDER gets the server's log and track, each
bot's output, track and whole traffic (one file a stay), and hours.tsv: a line an hour, with the
time, so that a moment can be found again, and ships.tsv: per ship, flights, deaths,
kills and hull lost. Nothing is deleted. It stops early below 100 GB free, or when
FOLDER/stop exists, and can be read while it runs.

With --watch a client of the original game, drawing nothing, takes one seat and sits
there, and the captains take the other seven. What it saw is in FOLDER/watcher.log.
Windows only; openbc-play.exe and openbc-clock.dll are taken from PROGRAMS. --slots is
the folder of the PC's fightslots.py, where more than one session flies games.
"""
import argparse
import collections
import os
import random
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stock_lab                                          # noqa: E402
from soak import ROOT, SEATS, memory, players               # noqa: E402
from stock_controls import close_all                        # noqa: E402

ENOUGH = 100e9
CUT = 0.1       # of stays end with the line cut, with no goodbye
SILENT = 60     # seconds the server may take to give such a player up

TICKS = re.compile(r"Last minute: \d+ ticks, longest (\d+) us, mean \d+ us, "
                   r"(\d+) over \d+ ms, longest gap (\d+) us")
HOUR = ("hour", "start", "seconds", "memory MB", "handles", "listed", "stays",
        "left", "cut", "join failed", "dropped unasked", "flights", "deaths",
        "rounds", "torpedoes", "bolts", "rammed", "longest tick us", "late ticks",
        "longest gap us", "warnings", "errors", "kinds")


class Tail:
    """The whole lines that a growing file has gained since the last look."""

    def __init__(self, path):
        self.path, self.at = path, 0

    def lines(self):
        try:
            with open(self.path, "rb") as f:
                f.seek(self.at)
                data = f.read()
        except OSError:
            return []
        data = data[:data.rfind(b"\n") + 1]
        self.at += len(data)
        return data.decode("utf-8", errors="replace").splitlines()


class Tally:
    """What the server's log and track say, by the hour and by ship."""

    def __init__(self):
        self.hour = collections.Counter()
        self.kinds = collections.Counter()
        self.ships = collections.defaultdict(collections.Counter)
        self.flying = {}            # name -> ship class
        self.hull = {}              # ship id -> last hull percentage

    def track(self, line):
        p = line.split("\t")
        if len(p) < 11 or p[1] != "server":
            return
        kind, ship, name, cls = p[2], p[3], p[4], p[5]
        if kind == "spawn":
            self.flying[name] = cls
            self.hull[ship] = 100.0
            self.ships[cls]["flights"] += 1
            self.hour["flights"] += 1
        try:
            hull = float(p[10])
        except ValueError:
            return
        if kind == "ship" and hull < self.hull.get(ship, hull):
            self.ships[cls]["hull lost, percent of one"] += self.hull[ship] - hull
        self.hull[ship] = hull

    def log(self, line):
        text = line.split("] ", 3)[-1]
        killed = re.match(r"(.+?) destroyed by (\w+) from (.+)$", text)
        other = re.match(r"(.+?) (destroyed in collision|burned up|self-destructed)$",
                         text)
        if killed or other:
            self.hour["deaths"] += 1
            self.ships[self.flying.get((killed or other)[1], "?")]["deaths"] += 1
        self.hour["rammed"] += bool(other and other[2] == "destroyed in collision")
        ticks = TICKS.search(text)
        if ticks:
            took, late, gap = map(int, ticks.groups())
            self.hour["longest tick us"] = max(self.hour["longest tick us"], took)
            self.hour["late ticks"] += late
            self.hour["longest gap us"] = max(self.hour["longest gap us"], gap)
        if killed:
            self.ships[self.flying.get(killed[3], "?")]["kills"] += 1
        self.hour["rounds"] += "Next round" in text
        self.hour["torpedoes"] += "fired torpedo" in text
        self.hour["bolts"] += "fired pulse" in text
        # Another server on this PC may hold the port the LAN search asks on.
        if ("[WARN " in line or "[ERROR]" in line) and "port 6500" not in line \
                and "LAN query port" not in line:
            self.hour["errors" if "[ERROR]" in line else "warnings"] += 1
            self.kinds[re.sub(r"0x[0-9A-Fa-f]+|\d+", "N", text)] += 1

    def row(self, number, start, seconds, mem, handles, listed):
        values = dict(self.hour)
        values.update({"hour": number, "start": int(start), "seconds": int(seconds),
                       "memory MB": "" if mem is None else round(mem / 1e6, 1),
                       "handles": handles, "listed": listed,
                       "kinds": "; ".join(f"{n} x {k}" for k, n in
                                          self.kinds.most_common(6))})
        self.hour.clear()
        self.kinds.clear()
        return "\t".join(str(values.get(k, 0 if k != "kinds" else "")) for k in HOUR)

    def table(self):
        columns = ("flights", "deaths", "kills", "hull lost, percent of one")
        rows = ["\t".join(("ship",) + columns)]
        for cls, got in sorted(self.ships.items()):
            rows.append("\t".join([cls] + [str(round(got[c])) for c in columns]))
        return "\n".join(rows) + "\n"


class Watcher:
    """One stock client in a seat, holding still."""

    def __init__(self, a, path):
        self.slot = None
        if a.slots:
            sys.path.insert(0, a.slots)
            import fightslots
            self.slot = (fightslots, fightslots.take(undrawn=True))
        os.environ["OPENBC_NO_DRAW"] = "64"
        os.environ["OPENBC_GAME_PORT"] = str(a.port)
        os.environ["OPENBC_GAME_ADDRESS"] = "127.0.0.20"
        stock_lab.MINIMIZE = True
        self.game = stock_lab.client(
            a.watch, path("watcher.log"), os.path.join(a.bin, "openbc-play.exe"),
            name="Watcher", ship=3, at="0 90 0", do="hold")
        self.game.together = [self.game]
        self.game.__enter__()
        self.game.doing("long run: watching", "OPENBC")

    def look(self):
        """Take what it reported; False once it is gone."""
        self.game.poll()
        return self.game.process.poll() is None

    def leave(self):
        try:
            self.game.__exit__()
        finally:
            if self.slot:
                self.slot[0].give(self.slot[1])


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--bin", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--hours", type=float, default=1.0)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--round", type=int, default=10, metavar="MINUTES")
    ap.add_argument("--stay", type=int, nargs=2, default=(120, 900),
                    metavar=("LEAST", "MOST"), help="seconds, before leaving")
    ap.add_argument("--rate", type=float, default=1.0)
    ap.add_argument("--port", type=int, default=22608)
    ap.add_argument("--watch", metavar="LAB")
    ap.add_argument("--slots", metavar="FOLDER")
    a = ap.parse_args()
    a.out = os.path.abspath(a.out)
    os.makedirs(a.out)
    path = lambda name: os.path.join(a.out, name)
    exe = lambda name: os.path.abspath(os.path.join(
        a.bin, name + (".exe" if os.name == "nt" else "")))
    # Programs that bring data and manifests of their own are run from their folder, so a
    # server can be kept off a slow disk altogether.
    root = os.path.abspath(a.bin)
    if not os.path.isdir(os.path.join(root, "manifests")):
        root = ROOT
    data = os.path.join(root, "data", "vanilla-1.1")
    chance = random.Random(a.seed)

    def program(name, out, *options):
        with open(path(out), "w", encoding="utf-8") as f:
            return subprocess.Popen([exe(name), *options], cwd=root, stdout=f,
                                    stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)

    server = program("openbc-server", "server.out", "-p", str(a.port), "--no-master",
                     "--bind", "127.0.0.1", "--max", str(SEATS + 1), "--data", data,
                     "--manifest", os.path.join(root, "manifests", "vanilla-1.1.json"),
                     "--time-limit", str(a.round), "--restart-after", "10", "--tick-report",
                     "--log-file", path("server.log"), "--track", path("server.tsv"))
    captains = SEATS - 1 if a.watch else SEATS
    seats = [None] * captains       # (process, output, when its line is cut, stay)
    due = [time.time() + 1 + 2 * i for i in range(captains)]
    stays = [0] * captains
    watcher = None
    tally, log, track = Tally(), Tail(path("server.log")), Tail(path("server.tsv"))
    start = hour_start = time.time()
    number = 0
    with open(path("hours.tsv"), "w", encoding="utf-8") as f:
        f.write("\t".join(HOUR) + "\n")

    def finished(i, cut):
        """Count how the stay in seat i went."""
        with open(seats[i][1], encoding="utf-8", errors="replace") as f:
            said = f.read()
        if ": in game" not in said:
            tally.hour["join failed"] += 1
        elif ": closed: " in said and ": closed: left the game" not in said and not cut:
            tally.hour["dropped unasked"] += 1

    def sum_up(now):
        for line in track.lines():
            tally.track(line)
        for line in log.lines():
            tally.log(line)
        row = tally.row(number, hour_start, now - hour_start, *memory(server.pid),
                        players(a.port))
        with open(path("hours.tsv"), "a", encoding="utf-8") as f:
            f.write(row + "\n")
        with open(path("ships.tsv"), "w", encoding="utf-8") as f:
            f.write(tally.table())
        print(row, flush=True)

    why = "the hours are up"
    try:
        if a.watch:
            watcher = Watcher(a, path)
            start = hour_start = time.time()
            due = [start + 30 + 2 * i for i in range(captains)]
        while time.time() - start < a.hours * 3600:
            now = time.time()
            if server.poll() is not None:
                why = f"the server ended with {server.returncode}"
                break
            if os.path.exists(path("stop")):
                why = "stop is there"
                break
            if shutil.disk_usage(a.out).free < ENOUGH:
                why = "less than 100 GB free"
                break
            for i in range(captains):
                if seats[i]:
                    proc, _, cut_at, _ = seats[i]
                    if proc.poll() is None and cut_at and now >= cut_at:
                        proc.kill()
                        proc.wait()
                        finished(i, True)
                        tally.hour["cut"] += 1
                        seats[i], due[i] = None, now + SILENT
                    elif proc.poll() is not None:
                        finished(i, False)
                        tally.hour["left"] += 1
                        seats[i], due[i] = None, now + chance.uniform(2, 20)
                elif now >= due[i]:
                    stays[i] += 1
                    stay = chance.randint(*a.stay)
                    cut = chance.random() < CUT
                    tag = f"seat{i + 1}-{stays[i]:04d}"
                    proc = program(
                        "openbc-bot", tag + ".out", "--join", f"127.0.0.1:{a.port}",
                        "--data", data, "--answers",
                        os.path.join(root, "manifests", "vanilla-1.1-answers.txt"),
                        "--name", f"Cap{i + 1}", "--from", f"127.0.0.{i + 2}",
                        "--mind", str(a.seed * 1000 + i * 100 + stays[i]),
                        "--rate", str(a.rate), "--deck", "--respawn", "5",
                        "--pos", f"{chance.randint(-35, 35)},{chance.randint(-35, 35)},"
                                 f"{chance.randint(-10, 10)}",
                        "--track", path(tag + ".tsv"), "--capture", path(tag + ".cap"),
                        "--duration", str(stay + 600 if cut else stay))
                    seats[i] = (proc, path(tag + ".out"),
                                now + stay if cut else None, stay)
                    tally.hour["stays"] += 1
            for line in track.lines():
                tally.track(line)
            for line in log.lines():
                tally.log(line)
            if now - hour_start >= 3600:
                sum_up(now)
                number += 1
                hour_start = now
            for _ in range(5):          # the watcher's report holds only its last lines
                if watcher and not watcher.look():
                    why = "the watcher's game ended"
                time.sleep(0.2)
            if why != "the hours are up":
                break
        sum_up(time.time())
    finally:
        procs = [s[0] for s in seats if s] + [server]
        stopped = close_all(([watcher.leave] if watcher else []) + [p.kill for p in procs] +
                            [lambda p=p: p.wait(30) for p in procs], every=True)
        if stopped:
            raise stopped
    print("stopped:", why)
    return 0 if why in ("the hours are up", "stop is there") else 1


if __name__ == "__main__":
    sys.exit(main())
