#!/usr/bin/env python3
"""Hours of fighting on our server: eight captains who keep coming and going.

    python tools/long_run.py --bin PROGRAMS --out FOLDER [--hours 1] [--seed 1]
                             [--round 10] [--stay 120 900] [--rate 1] [--port 22608]
                             [--watch LAB [--slots FOLDER]] [--original LAB]
                             [--second LAB] [--torpedo-fix] [--clock-fix] [--maps 1,3,5]

Each seat is a bot of its own that fights by itself (openbc-bot --mind --deck). It
leaves after a while and comes back under the same name; now and then its line is cut
instead. One server runs all along. FOLDER gets the server's log and track, each
bot's output, track and whole traffic (one file a stay), and hours.tsv: a line an hour, with the
time, so that a moment can be found again, and ships.tsv: per ship, flights, deaths,
kills and hull lost. Nothing is deleted. It stops early below 100 GB free, or when
FOLDER/stop exists, and can be read while it runs.

With --watch a client of the original game, drawing nothing, takes one seat and sits
there, and the captains take the other seven. What it saw is in FOLDER/watcher.log.
A watcher whose game hangs can be kept for somebody to look at: a file hold-frozen
beside the labs keeps the next one that stops dead for up to HOLD seconds (the run
waits that long at its end), once; the file becomes hold-frozen.held, which names
the process. No new watcher comes meanwhile, its lab being taken.
A watcher whose game ends is counted, said with the time, and started again
(watcher2.log and so on); the lab's crash reports so far are kept as watcher.rpt,
watcher2.rpt and so on.
Windows only; openbc-play.exe and openbc-clock.dll are taken from PROGRAMS. --slots is
the folder of the PC's fightslots.py, where more than one session flies games.

With --second (and --watch) a second client of the original, from a lab of its own, takes
a seat for a while, quits as a player does, is away and comes back (second.log,
second2.log and so on). It fights: every few seconds it is told whom to go for, with
what and how fast, or to break away, and its own game does the rest. It takes another
ship at every new life. Now and then its game is just ended, as a crash would.

With --original the server is the original game's own, from that lab folder, not ours.
It needs --watch: a dedicated server does not say when its round is over. After a
restart made this way, joins to it failed and in the end it crashed (seen once, at
the third): give --round 0, rounds with no end.
It keeps its account in server.log as a game does, and flights and deaths are counted
from what each captain saw of its own ship; kills, hull and ticks are not known.
"""
import argparse
import collections
import json
import math
import os
import random
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bot_fight                                          # noqa: E402
import stock_lab                                          # noqa: E402
from soak import ROOT, SEATS, memory, players               # noqa: E402
from stock_controls import close_all                        # noqa: E402

ENOUGH = 100e9
HOPELESS = 20   # joins failed one after another before a run is given up
CUT = 0.1       # of stays end with the line cut, with no goodbye
DEAF = 75               # seconds without a message: the server has dropped a game
AGAIN = 50              # seconds before a watcher that found the server full comes again
TRIES = 3               # times it comes again, one refusal after the other
HOLD = 1800             # how long a hung game is kept when hold-frozen asks for one
SILENT = 60     # seconds the server may take to give such a player up

TICKS = re.compile(r"Last minute: \d+ ticks, longest (\d+) us, mean \d+ us, "
                   r"(\d+) over \d+ ms, longest gap (\d+) us")
HOUR = ("hour", "start", "seconds", "memory MB", "handles", "listed", "stays",
        "left", "cut", "join failed", "dropped unasked", "flights", "deaths",
        "rounds", "torpedoes", "bolts", "rammed", "longest tick us", "late ticks",
        "longest gap us", "watcher lost", "second joins", "second lost", "warnings",
        "errors", "kinds")
SECOND = (90, 600)      # seconds the second client stays
AWAY = (5, 60)          # and is away
OVER = "the starbase is gone: the round is over"
DOOM = (300, 600)       # seconds between the times both clients blow themselves up at once,
FIRST_DOOM = (120, 300)     # and until the first: two deaths at the same moment
APART = 10              # seconds between first joins: at once, the original's server can stand still
RETURN = 20             # seconds at least before anybody is back from the same address: within
                        # 16 the original's server fills its list with players who are not there
THINK = (4, 12)         # seconds between its orders
TOW = 8          # orders in a row it wants the tractor beam: about a minute
HURT = 90        # s from the forced double death to the tractor beam
EMPTY = 3000     # a backup battery under this has run out (the smallest holds 40,000)
SOAK = 40        # orders at most it stays cloaked to run a battery empty: about five minutes
SPECIES = 15            # ships an original client can take: not the freighter, the 16th
# What has a power slider; a ship that lacks one says so and nothing happens.
SLIDERS = ("Phasers", "Disruptor_Cannons", "Compressors", "Torpedoes", "Impulse_Engines",
           "Warp_Engines", "Shield_Generator", "Sensor_Array", "Tractors")


def run_out(said):
    """The answer to "battery" (main, backup): is the backup used up?  The game drops the
    cloak with a little left, and it then stays there."""
    levels = said.split()
    return len(levels) == 2 and levels[1].isdigit() and int(levels[1]) < EMPTY


def in_game(process, out, seconds=60.0):
    """Whether a bot said it got in, before it ended or the time was up."""
    until = time.time() + seconds
    while True:
        ended = process.poll() is not None      # read after: its last words count
        with open(out, encoding="utf-8", errors="replace") as f:
            if ": in game" in f.read():
                return True
        if ended or time.time() >= until:
            return False
        time.sleep(0.2)


def round_limit(minutes):
    """--round as our server takes it: it wants -1, not 0, for a round with no end."""
    return str(minutes or -1)


def captain_flying(a, i, stay):
    """How captain i fights: by its own mind, or in a siege at the starbase.  Without a mind
    a bot fires no pulses unless told, and some ships have little else."""
    stays_on = ("--finish",) if a.finish else ()    # on its target until that is down
    if a.siege:                                 # nobody defends
        return ("--behavior", "attack", "--target", "Starbase", "--weapons", "full", *stays_on)
    return ("--mind", str(a.seed * 1000 + i * 100 + stay), *stays_on)


def base_seen(log):
    """Where a client's log last had the starbase, or None."""
    at = None
    if os.path.exists(log):
        with open(log, encoding="utf-8", errors="replace") as f:
            for line in f:
                p = line.split("\t")
                if len(p) > 8 and p[2] == "ship" and p[3] == "Starbase":
                    at = tuple(float(x) for x in p[6:9])
    return at


# FedStarbase's hull reaches 242.3 from where it stands (data's hull.json), and it stands
# turned any way; the widest ship's radius is 7.5.  Nearer starts have killed ships.
STATION_CLEAR = 260


def station_start(station, seat, siege, chance):
    """Where a captain appears about a starbase at station: beyond all of its hull
    however it is turned, spread round it so that captains do not meet; it flies in by
    itself."""
    if siege:
        turn = chance.uniform(0, 2 * math.pi)
        out, up = STATION_CLEAR, chance.uniform(-10, 40)
    else:       # a place a seat, the defenders' further out
        turn = 2 * math.pi * seat / 8 + chance.uniform(-0.2, 0.2)
        out = STATION_CLEAR + (40 if seat % 4 == 3 else 0)
        up = chance.uniform(-10, 10)
    return (round(station[0] + out * math.cos(turn)), round(station[1] + out * math.sin(turn)),
            round(station[2] + up))


def end_run(held, until, stop, ends):
    """Wait while a hung watcher is being looked at, then close everything: ends and the
    held one.  Returns what close_all does."""
    try:
        while held and time.time() < until and not os.path.exists(stop):
            time.sleep(5)
    finally:        # Ctrl+C in that wait ends the wait, not the closing
        stopped = close_all(([held.leave] if held else []) + ends, every=True)
    return stopped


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
        self.total = collections.Counter()      # of the rows already summed up
        self.ships = collections.defaultdict(collections.Counter)
        self.flying = {}            # name -> ship class
        self.hull = {}              # ship id -> last hull percentage

    def track(self, line):
        p = line.split("\t")
        if len(p) < 11 or p[1] != "server" or p[4] == "Starbase":    # nobody's flight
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
        wreck = len(p) > 13 and p[13].strip() == "wreck"     # burning is no damage done
        if kind == "ship" and not wreck and hull < self.hull.get(ship, hull):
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
        self.total.update(self.hour)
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


def state(out, flown, total, news, ended=None):
    """FOLDER/state.json: how a run stands, for who watches it from elsewhere."""
    said = {"flown": round(flown), "joins": total["stays"] - total["join failed"], "deaths": total["deaths"],
            "findings": total["watcher lost"] + total["second lost"] +
            total["dropped unasked"] + total["errors"],
            "last": list(news), "ended": ended}
    with open(os.path.join(out, "state.tmp"), "w", encoding="utf-8") as f:
        json.dump(said, f)
    try:
        os.replace(os.path.join(out, "state.tmp"), os.path.join(out, "state.json"))
    except PermissionError:         # it is being read; the next one will do
        pass


def own_life(line, seat, tally):
    """A captain's own track, where nobody else counts: its flights and its end."""
    p = line.split("\t")
    if len(p) > 6 and p[4] == f"Cap{seat}" and p[2] in ("spawn", "death"):
        what = "flights" if p[2] == "spawn" else "deaths"
        tally.hour[what] += 1
        tally.ships[p[5]][what] += 1


class Original:
    """The original game's server, with nobody playing on it."""

    def __init__(self, a, path):
        os.environ["OPENBC_GAME_ADDRESS"] = "127.0.0.1"
        orders = dict(system=1, seats=getattr(a, "seats", SEATS), time=a.round or -1,
                      frags=-1, survey=0)
        orders["mission"] = getattr(a, "mission", "Mission1")
        kept = dict(os.environ)
        if getattr(a, "bare", False):     # wreck_rejoin.py has no such option
            # Drawn, the clocks its own, the pilot only as far as starting the game. The
            # launcher stays: its DLL then only keeps the game's packets on this PC.
            os.environ.pop("OPENBC_NO_DRAW", None)
            os.environ["OPENBC_CLOCK_KEEP_ALL"] = "1"
            orders["bare"] = 1
        launcher = None if getattr(a, "no_launcher", False) \
            else os.path.join(a.bin, "openbc-play.exe")
        self.game = stock_lab.dedi(a.original, path("server.log"), launcher, **orders)
        self.game.together = [self.game]
        try:
            self.game.__enter__()
        finally:
            os.environ.clear()
            os.environ.update(kept)
        self.game.doing("long run", "ORIGINAL")
        if not self.game.state("hosting", 120):
            self.game.__exit__()
            raise RuntimeError("the original server did not start hosting")
        self.pid = self.game.process.pid
        self.returncode = None
        self.over = None            # since when a round has been over
        self.restarts = a.round > 0     # a round with no end is never restarted
        self.watcher = None
        self.rounds = 0

    def poll(self):
        """None while it runs, as of a process; a finished round is followed by a new one."""
        if self.game.process.poll() is not None:
            self.returncode = self.game.process.returncode
            return self.returncode
        if not self.restarts or not self.watcher or self.watcher.dropped() \
                or not self.watcher.game.in_state("round over"):
            self.over = None
        elif self.over is None:
            self.over = time.time()
        elif time.time() - self.over >= 10:
            self.game.act("restart")
            self.over = None
            self.rounds += 1
        return None

    def kill(self):
        self.game.__exit__()

    def wait(self, _seconds):
        return self.game.process.returncode


def note_lost(table, who, player):
    """A game that was lost: the server's last word it got, by its own clock, so that how
    long it lived is not measured to when that was noticed. Returns the word's time."""
    line = player.game.last("message")
    word = line[1] if line else "-"
    with open(table, "a", encoding="utf-8") as f:
        f.write(f"{who}\t{os.path.basename(player.log)}\t{word}\t{time.time():.1f}\n")
    return word


def turned_away(table, watcher, tries, now):
    """A watcher that found the server full: notes it and returns when the next one comes,
    never after TRIES. Not a lost game: it never got in."""
    with open(table, "a", encoding="utf-8") as f:
        f.write(f"watcher\t{os.path.basename(watcher.log)}\t{tries + 1}\t{time.time():.1f}\n")
    return now + AGAIN if tries < TRIES else math.inf


class Watcher:
    """One stock client in a seat, holding still."""

    siege = False       # it goes for the starbase only
    soak = ()           # what is left of running its battery empty under the cloak

    def __init__(self, a, path, number=1, lab=None, name="Watcher",
                 address="127.0.0.20", at="0 90 0", copy="client"):
        self.slot = None
        self.cut = False                        # the run has cut its line
        self.cloaked = False
        self.towing = 0                         # orders the tractor beam stays wanted
        self.heard, self.since = None, None     # the last message from the server, and when
        if a.slots and name == "Watcher":
            sys.path.insert(0, a.slots)
            import fightslots
            self.slot = (fightslots, fightslots.take(undrawn=True))
        try:
            self._start(a, path, number, lab, name, address, at, copy)
        except BaseException:
            self.give_back()
            raise

    def _start(self, a, path, number, lab, name, address, at, copy):
        os.environ["OPENBC_NO_DRAW"] = "64"
        os.environ["OPENBC_GAME_PORT"] = str(a.port)
        os.environ["OPENBC_GAME_ADDRESS"] = address
        stock_lab.MINIMIZE = True
        log = self.log = path(f"{name.lower()}{number if number > 1 else ''}.log")
        launcher = os.path.join(a.bin, "openbc-play.exe")
        # In a team game whoever comes and goes is on the other side each time it is back.
        team = {}
        if getattr(a, "mission", "Mission1") != "Mission1":
            team["team"] = number % 2 if name == "Second" and not self.siege else 0
        if getattr(a, "torpedo_fix", False) or getattr(a, "clock_fix", False):
            # Takes the server's file, and writes its clock and its count of None.
            team.update(dialog="OK", clock="1", nones="1")
        if getattr(a, "menus", False):
            # From the main menu, as a player: each connect has its own number then, while
            # every -Client start sends the same one.
            os.environ["OPENBC_GAME_SEARCH"] = "127.0.0.1"
            self.game = stock_lab.StockGame(os.path.join(lab or a.watch, copy), ["-Name", name],
                                            log, launcher, join="1", ship=3, at=at, do="hold", **team)
        else:
            self.game = stock_lab.client(lab or a.watch, log, launcher, name=name, copy=copy,
                                         ship=3, at=at, do="hold", **team)
        self.game.together = [self.game]
        self.game.__enter__()
        try:
            self.game.doing("long run: watching", "ORIGINAL" if a.original else "OPENBC")
        except BaseException:
            self.game.__exit__()
            raise

    def dropped(self):
        """Its game runs on, but it is no longer in the server's game."""
        link = self.game.last("network")
        if link and link[3].startswith("status 4"):
            return True
        # The original's server can drop a player whose game never learns of it: it then
        # flies on by itself, and only the messages stop. 28 s is the longest silence seen
        # in a game that went on (544 logs).
        message = self.game.last("message")
        if message and message[1] != self.heard:
            self.heard, self.since = message[1], time.time()
        return self.since is not None and time.time() - self.since > DEAF

    def refused(self):
        """It was told the server is full, as happens while the seat of the one before it
        is still held, and will not try again by itself."""
        told = self.game.last("told")
        return bool(told and "Too many players" in told[3])

    def frozen(self):
        """Its process runs on and has written nothing for a while: it hangs."""
        return self.game.process.poll() is None \
            and time.time() - os.path.getmtime(self.log) > 45

    def stands_still(self):
        """As frozen(), for a game that writes its clock every second: such a one that
        is silent has halted, as at a script error in a window."""
        return bool(self.game.last("clock")) and self.frozen()

    def keep_console(self):
        """A silent game that still runs may stand at a script error: what its console
        window says is kept beside its log before it is ended. Not under wine."""
        if os.name != "nt" or self.game.process.poll() is not None:
            return
        reader = os.path.join(os.path.dirname(os.path.abspath(__file__)), "read_console.ps1")
        try:
            subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass",
                            "-File", reader, "-Launcher", str(self.game.process.pid),
                            "-Out", os.path.splitext(self.log)[0] + ".console"],
                           capture_output=True, check=False, timeout=30,
                           creationflags=subprocess.CREATE_NO_WINDOW)
        except (OSError, subprocess.TimeoutExpired):
            pass                    # the run goes on; the text is a help, no more

    def look(self):
        """Take what it reported; False once it is gone."""
        self.game.poll()
        return self.game.process.poll() is None and not self.dropped()

    def command(self, chance, captains):
        """One new order, as a captain of no great subtlety would give it."""
        how = chance.choices(("attack", "phasers", "torpedoes", "hold"),
                             (55, 15, 10, 20))[0]
        if self.siege:          # at the starbase and nothing else: no cloak, no breaking off
            self.game.acts += 1
            self.game.order(do="attack", target="Starbase", ship=chance.randint(1, SPECIES),
                            act=f"{self.game.acts} fly 100")
            return
        if self.soak and self._soak_on(chance):
            return
        target = chance.choice(captains + ["nearest"])
        if self.towing:             # the beam holds only near and in the arc: stay on them
            how, target = "attack", "nearest"
        # Holding its course at full speed is its way of breaking off.
        speed = 100 if how == "hold" else chance.randrange(30, 101, 10)
        # And one thing done by hand; what was switched on is mostly switched off again.
        what = chance.random()
        if self.towing:             # pressed again each order, then let go
            self.towing -= 1
            deed = "tow 1" if self.towing else "tow 0"
        elif how == "hold":         # one deed an order, and this one's must be the speed
            deed = f"fly {speed}"
        elif self.cloaked and what < 0.4:
            deed, self.cloaked = "cloak 0", False
        elif what < 0.12:
            deed, self.cloaked = "cloak 1", True
        elif what < 0.22:
            deed, self.towing = "tow 1", TOW
        elif what < 0.45:
            deed = f"power {chance.choice(SLIDERS)} {chance.randrange(0, 126, 25)}"
        elif what < 0.50:
            deed = f"phasers {chance.randrange(3)}"
        elif what > 0.985:          # everything up and cloaked until a battery runs out
            self.soak = [f"power {s} 125" for s in SLIDERS] + ["cloak 1"] + ["battery"] * SOAK
            deed = "battery"
        else:
            deed = f"fly {speed}"
        self.game.acts += 1
        self.game.order(do=how, target=target,
                        ship=chance.randint(1, SPECIES),
                        act=f"{self.game.acts} {deed}")

    def _soak_on(self, chance):
        """The next step of running the battery empty; False when that is over."""
        last = self.game.last("act")        # what it answered: words, then the result
        words, said = (last[3], last[4]) if last and len(last) > 4 else ("", "")
        if said in ("no ship", "no cloak") or words == "battery" and run_out(said):
            self.soak = ()
            return False
        deed, self.soak = self.soak[0], self.soak[1:]
        self.cloaked = self.cloaked or deed == "cloak 1"
        self.game.acts += 1
        self.game.order(do="hold", target="nearest", ship=chance.randint(1, SPECIES),
                        act=f"{self.game.acts} {deed}")
        return True

    def act(self, deed):
        """One deed by hand, on top of whatever it was last ordered."""
        self.game.acts += 1
        self.game.order(act=f"{self.game.acts} {deed}")

    def quit(self):
        """Tell it to quit as a player does; look() says when it has."""
        self.game.acts += 1
        self.game.order(act=f"{self.game.acts} quit")

    def leave(self):
        try:
            self.game.__exit__()
        finally:
            try:
                self.keep_report()
            finally:
                self.give_back()

    def keep_report(self):
        """The game's report beside its log, one per session: the next one writes over it."""
        folder = getattr(self.game, "folder", None)
        report = folder and os.path.join(folder, "stbc.RPT")
        if report and os.path.exists(report):
            shutil.copy(report, os.path.splitext(self.log)[0] + ".rpt")

    def give_back(self):
        """The fight slot, if this client holds one."""
        if self.slot:
            self.slot[0].give(self.slot[1])
            self.slot = None


def parser():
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
    ap.add_argument("--original", metavar="LAB")
    ap.add_argument("--second", metavar="LAB")
    ap.add_argument("--mission", default="Mission1", choices=("Mission1", "Mission2", "Mission3", "Mission5"),
                    help="all but Mission1 are team games: sides by seat")
    ap.add_argument("--bare", action="store_true",
                    help="the original's server with as little of ours in it as it needs")
    ap.add_argument("--siege", action="store_true",
                    help="Mission5, every attacker on the starbase: so that a round ends by it")
    ap.add_argument("--finish", action="store_true",
                    help="the captains stay on a target until it is down (openbc-bot --finish)")
    ap.add_argument("--quiet", action="store_true",
                    help="one captain fewer, and first a captain with its weapons off")
    ap.add_argument("--server-captains", type=int, default=0, metavar="N",
                    help="of our server only: N captains fewer of ours, and N of the "
                         "server's own")
    ap.add_argument("--torpedo-fix", action="store_true",
                    help="our server offers the players' file; the watching games take it")
    ap.add_argument("--clock-fix", action="store_true",
                    help="with its part against the round clock running ever faster")
    ap.add_argument("--maps", metavar="LIST",
                    help="our server changes the map each round, as its --maps does")
    ap.add_argument("--named-shots-after", type=int, metavar="N",
                    help="of our server only: its option of this name")
    ap.add_argument("--apart", type=float, default=APART,
                    help="seconds between the captains' first joins; 0: all at once, not on "
                         "the original")
    ap.add_argument("--quick-returns", action="store_true",
                    help="players are back within seconds; not on the original")
    ap.add_argument("--floor", type=float, default=ENOUGH / 1e9, metavar="GB",
                    help="of free disk, below which the run stops")
    return ap


def main():
    ap = parser()
    a = ap.parse_args()
    if a.siege and a.mission != "Mission5":
        ap.error("--siege is for --mission Mission5")
    Watcher.siege = a.siege
    if a.original and not a.watch:
        ap.error("--original needs --watch")
    if a.second and not a.watch:
        ap.error("--second needs --watch")
    why = run(a)
    print("stopped:", why)
    return 0 if why in ("the hours are up", "stop is there") else 1


def run(a):
    """Fly it; returns why it ended."""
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
        # data/telemetry.on among the programs: see bot_fight.telemetry_sink
        sink, secret = bot_fight.telemetry_sink(
            a.bin, path(f"telemetry-{os.path.splitext(out)[0]}.jsonl.zst"))
        if sink:
            options = (*options, *sink, "--telemetry-run", bot_fight.run_name(a.out),
                       "--telemetry-scene", "campaign", "--telemetry-build",
                       os.path.basename(os.path.normpath(a.bin)), "--telemetry-personal")
        with open(path(out), "w", encoding="utf-8") as f:
            # A server with captains writes their log where it was started.
            return subprocess.Popen([exe(name), *options], stdout=f,
                                    cwd=a.out if "--captains" in options else root,
                                    env=dict(os.environ, **secret),
                                    stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)

    if a.original:
        os.environ["OPENBC_GAME_PORT"] = str(a.port)
        os.environ["OPENBC_NO_DRAW"] = "64"
        stock_lab.MINIMIZE = True
        server = Original(a, path)
    else:
        server = program("openbc-server", "server.out", "-p", str(a.port), "--no-master",
                     "--bind", "127.0.0.1", "--max", str(SEATS + 1), "--data", data,
                     "--manifest", os.path.join(root, "manifests", "vanilla-1.1.json"),
                     "--time-limit", round_limit(a.round), "--restart-after", "10", "--tick-report",
                     "-m", f"Multiplayer.Episode.{a.mission}.{a.mission}",
                     "--log-file", path("server.log"), "--track", path("server.tsv"),
                     *(["--torpedo-fix"] if a.torpedo_fix else []),
                     *(["--clock-fix"] if a.clock_fix else []),
                     *(["--maps", a.maps] if a.maps else []),
                     *(["--captains", str(a.server_captains)] if a.server_captains else []),
                     *([] if a.named_shots_after is None else
                       ["--named-shots-after", str(a.named_shots_after)]))
    captains = SEATS - bool(a.watch) - bool(a.second) - a.quiet - a.server_captains
    seats = [None] * captains       # (process, output, when its line is cut, stay)
    due = [time.time() + 1 + a.apart * i for i in range(captains)]
    stays = [0] * captains
    lives = {}                      # seat -> the tracks of its stays, on the original
    watcher, watchers = None, 1
    held, held_until = None, 0.0        # a hung watcher kept to be looked at
    watcher_due = quiet_due = 0.0       # when a lost one comes back
    refusals = 0                        # of watchers, since the last one that got in
    soon = 0 if a.quick_returns else RETURN
    second, seconds = None, 0
    second_at = 0.0         # when it is to quit, or to come back
    think_at = 0.0          # and when it gets its next order
    # A siege is to keep every ship it has on the starbase.
    doom_at = math.inf if a.siege else time.time() + chance.uniform(*FIRST_DOOM)
    tow_at = math.inf
    tally, log, track = Tally(), Tail(path("server.log")), Tail(path("server.tsv"))
    start = hour_start = time.time()
    number = 0
    with open(path("hours.tsv"), "w", encoding="utf-8") as f:
        f.write("\t".join(HOUR) + "\n")

    failed, said = 0, 0.0
    news = collections.deque(maxlen=5)          # "when ship what"

    def tell(ship, what):
        news.append(f"{time.time() - start:.0f}s {ship} {what}")

    def ended(who, session, how):
        """FOLDER/cuts.tsv: the run's own hand in a game's end, so that a game that fell
        silent without one is told apart."""
        with open(path("cuts.tsv"), "a", encoding="utf-8") as f:
            f.write(f"{time.time():.3f}\t{who}\t{session}\t{how}\n")

    def finished(i, cut):
        """Count how the stay in seat i went."""
        nonlocal failed
        with open(seats[i][1], encoding="utf-8", errors="replace") as f:
            said = f.read()
        failed = 0 if ": in game" in said else failed + 1
        if ": in game" not in said:
            tally.hour["join failed"] += 1
            tell(f"Cap{i + 1}", "could not join")
        elif ": closed: " in said and ": closed: left the game" not in said and not cut:
            tally.hour["dropped unasked"] += 1
            tell(f"Cap{i + 1}", "was dropped")

    def take_lives():
        for i, tails in lives.items():
            for tail in tails:
                for line in tail.lines():
                    own_life(line, i + 1, tally)

    def sum_up(now):
        take_lives()
        if a.original:
            tally.hour["rounds"] += server.rounds
            server.rounds = 0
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
    quiet, quiet_stays = None, 0

    def side(seat):
        """Which side a captain's seat is on, in a team game."""
        if a.mission == "Mission5":          # few defend, so that the starbase can fall
            return ("--team", str(int(seat % 4 == 3 and not a.siege)))
        return () if a.mission == "Mission1" else ("--team", str(seat % 2))

    base = None                 # where the starbase last was, as a client said

    def start_at(seat):
        """Where a captain appears.  In Mission5 about the starbase, which is far from
        everybody: from elsewhere there is always somebody nearer to fight."""
        nonlocal base
        if a.mission == "Mission5":     # it stands elsewhere after a restart
            base = base_seen(watcher.log if watcher else path("watcher.log")) or base
        if base:
            x, y, z = station_start(base, seat, a.siege, chance)
        else:       # the middle: no starbase stands within 381 of it
            x, y = chance.randint(-35, 35), chance.randint(-35, 35)
            z = chance.randint(-10, 10)
        return f"{x},{y},{z}"

    def seat_quiet():
        """A captain with its weapons off, seated before anybody: the original's server
        numbers its torpedoes from the first seat's numbers, and has crashed on a torpedo
        from that seat. It flies as the others do, is shot at, dies and comes back."""
        nonlocal quiet, quiet_stays
        quiet_stays += 1
        tag = f"seat{SEATS}-{quiet_stays:04d}"
        proc = program(
            "openbc-bot", tag + ".out", "--join", f"127.0.0.1:{a.port}", "--data", data,
            "--answers", os.path.join(root, "manifests", "vanilla-1.1-answers.txt"),
            "--name", f"Cap{SEATS}", "--from", f"127.0.0.{SEATS + 1}",
            "--mind", str(a.seed * 1000 + 900 + quiet_stays), "--rate", str(a.rate),
            "--deck", "--weapons", "none", "--respawn", "5", "--pos", "0,0,20", *side(SEATS - 1),
            "--track", path(tag + ".tsv"), "--capture", path(tag + ".cap"),
            "--duration", str(int(a.hours * 3600) + 900))
        quiet = (proc, path(tag + ".out"))
        tally.hour["stays"] += 1
        if a.original:
            lives.setdefault(SEATS - 1, []).append(Tail(path(tag + ".tsv")))

    try:
        if a.quiet:
            seat_quiet()
            if not in_game(*quiet):     # the seat order is the point: no run without it
                raise RuntimeError("the quiet seat did not get in")
            due = [time.time() + 1 + a.apart * i for i in range(captains)]
        if a.watch:
            watcher = Watcher(a, path)
            if a.original:
                server.watcher = watcher
            start = hour_start = time.time()
            due = [start + 30 + a.apart * i for i in range(captains)]
            second_at = start + 15
        while time.time() - start < a.hours * 3600:
            now = time.time()
            if server.poll() is not None:
                why = f"the server ended with {server.returncode}"
                break
            if a.mission == "Mission5" and a.original and watcher \
                    and watcher.game.in_state("round over"):
                why = OVER              # the original takes nobody new after a restart
                break
            if os.path.exists(path("stop")):
                why = "stop is there"
                break
            if shutil.disk_usage(a.out).free < a.floor * 1e9:
                why = f"less than {a.floor:g} GB free"
                break
            if second is None and a.second and now >= second_at:
                seconds += 1
                second = Watcher(a, path, seconds, a.second, "Second", "127.0.0.21",
                                 "20 90 0")
                second_at = math.inf if a.siege else now + chance.uniform(*SECOND)
                second.quitting = None
                tally.hour["second joins"] += 1
            elif second and (second.game.process.poll() is not None or second.dropped()
                             or (second.quitting is None and second.stands_still())):
                if second.quitting is None:         # nobody asked it to
                    word = "stands still" if second.game.process.poll() is None \
                        and second.stands_still() else "its game ended"
                    tally.hour["second lost"] += 1
                    note_lost(path("lost.tsv"), "second", second)
                    second.keep_console()
                    tell("Second", word)
                    ended("Second", seconds, "lost: " + word)
                    report = os.path.join(a.second, "client", "stbc.RPT")
                    if os.path.exists(report):
                        shutil.copy(report, path(f"second{seconds}.rpt"))
                second.leave()
                second, second_at = None, now + max(soon, chance.uniform(*AWAY))
            elif second and second.quitting is None and now >= second_at:
                if chance.random() < CUT:
                    ended("Second", seconds, "cut")
                    second.cut = True
                    second.quitting = now - 60
                else:
                    ended("Second", seconds, "told to quit")
                    second.quit()
                    second.quitting = now
            elif second and second.quitting is not None and now - second.quitting >= 30:
                if not second.cut:
                    ended("Second", seconds, "would not quit: ended")
                second.leave()                      # cut, or it would not quit
                second, second_at = None, now + max(soon, chance.uniform(*AWAY))
            if now >= doom_at and watcher and second and second.quitting is None:
                for client in (watcher, second):
                    client.act("selfdestruct")
                # Then the tractor beam, once the new ships have had time to be hurt:
                # every session is to have it while something is under repair.
                second.soak, tow_at = (), now + HURT
                doom_at, think_at = now + chance.uniform(*DOOM), now + THINK[1]
            if second and second.quitting is None and now >= tow_at:
                second.towing, tow_at = TOW, math.inf
            if second and second.quitting is None and now >= think_at:
                second.command(chance, [f"Cap{i + 1}" for i in range(captains) if seats[i]]
                               + ([f"Cap{SEATS}"] if quiet else []))
                if a.siege and watcher:
                    watcher.command(chance, [])
                think_at = now + chance.uniform(*THINK)
            if failed >= HOPELESS:
                why = f"{failed} joins failed one after another"
                break
            for i in range(captains):
                if seats[i]:
                    proc, _, cut_at, _ = seats[i]
                    if proc.poll() is None and cut_at and now >= cut_at:
                        ended(f"Cap{i + 1}", stays[i], "cut")
                        proc.kill()
                        proc.wait()
                        finished(i, True)
                        tally.hour["cut"] += 1
                        seats[i], due[i] = None, now + SILENT
                    elif proc.poll() is not None:
                        finished(i, False)
                        tally.hour["left"] += 1
                        seats[i], due[i] = None, now + soon + chance.uniform(2, 20)
                elif now >= due[i]:
                    stays[i] += 1
                    stay = chance.randint(*a.stay)
                    cut = chance.random() < CUT
                    if a.siege:             # there to the end
                        stay, cut = int(a.hours * 3600) + 900, False
                    tag = f"seat{i + 1}-{stays[i]:04d}"
                    proc = program(
                        "openbc-bot", tag + ".out", "--join", f"127.0.0.1:{a.port}",
                        "--data", data, "--answers",
                        os.path.join(root, "manifests", "vanilla-1.1-answers.txt"),
                        "--name", f"Cap{i + 1}", "--from", f"127.0.0.{i + 2}",
                        *captain_flying(a, i, stays[i]),
                        "--rate", str(a.rate), "--deck", "--respawn", "5", *side(i),
                        "--pos", start_at(i),
                        "--track", path(tag + ".tsv"), "--capture", path(tag + ".cap"),
                        "--duration", str(stay + 600 if cut else stay))
                    seats[i] = (proc, path(tag + ".out"),
                                now + stay if cut else None, stay)
                    tally.hour["stays"] += 1
                    if a.original:
                        lives.setdefault(i, []).append(Tail(path(tag + ".tsv")))
            if quiet and quiet[0].poll() is not None:
                tell(f"Cap{SEATS}", "its program ended")
                tally.hour["left"] += 1
                quiet, quiet_due = None, now + soon
            elif a.quiet and not quiet and now >= quiet_due:
                seat_quiet()
            for line in track.lines():
                tally.track(line)
            for line in log.lines():
                tally.log(line)
            take_lives()
            if now - said >= 30:
                state(a.out, now - start, tally.total + tally.hour, news)
                said = now
            if now - hour_start >= 3600:
                sum_up(now)
                number += 1
                hour_start = now
            for _ in range(5):          # a game's report holds only its last lines
                if a.original:
                    server.game.poll()
                if second:
                    second.game.poll()
                if watcher:
                    watcher.game.poll()     # so that both checks read the same lines
                if watcher and watcher.game.last("message"):
                    refusals = 0
                if watcher and watcher.refused():
                    watcher_due = turned_away(path("refused.tsv"), watcher, refusals, now)
                    refusals += 1
                    watchers += 1
                    tell("Watcher", "found the server full")
                    watcher.leave()
                    watcher = None
                    if a.original:
                        server.watcher = None
                if watcher and not watcher.look():
                    word = note_lost(path("lost.tsv"), "watcher", watcher)
                    watcher.keep_console()
                    report = os.path.join(a.watch, "client", "stbc.RPT")
                    if os.path.exists(report):
                        shutil.copy(report, path(f"watcher{watchers}.rpt"))
                    ask = a.watch and os.path.join(os.path.dirname(a.watch), "hold-frozen")
                    if not held and os.path.exists(ask) and watcher.frozen():
                        held, held_until = watcher, time.time() + HOLD
                        os.replace(ask, ask + ".held")
                        with open(ask + ".held", "w", encoding="utf-8") as f:
                            f.write(f"launcher pid {held.game.process.pid} (the game is its child) until {held_until:.0f} "
                                    f"log {held.log}\n")
                        print(f"frozen watcher held: launcher pid {held.game.process.pid}", flush=True)
                    else:
                        watcher.leave()
                    watcher, watcher_due = None, max(now + soon, held_until)
                    if a.original:
                        server.watcher = None
                    watchers += 1
                    tally.hour["watcher lost"] += 1
                    tell("Watcher", "was lost: its game ended, or it was dropped")
                    print(f"watcher lost at {time.time():.0f}, after "
                          f"{time.time() - start:.0f} s, last word at {word}", flush=True)
                if held and time.time() >= held_until:
                    held.leave()
                    held = None
                if a.watch and not watcher and time.time() >= watcher_due:
                    watcher = Watcher(a, path, watchers)
                    if a.original:
                        server.watcher = watcher
                time.sleep(0.2)
        sum_up(time.time())
    finally:
        procs = [s[0] for s in seats if s] + ([quiet[0]] if quiet else []) + [server]
        stopped = end_run(held, held_until, path("stop"),
                          ([second.leave] if second else []) +
                          ([watcher.leave] if watcher else []) + [p.kill for p in procs] +
                          [lambda p=p: p.wait(30) for p in procs])
        if stopped:
            raise stopped
    return why


if __name__ == "__main__":
    sys.exit(main())
