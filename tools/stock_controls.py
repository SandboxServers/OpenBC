#!/usr/bin/env python3
"""Try everything a player can do in a game, with original clients, and compare.

    python tools/stock_controls.py LAB --launcher openbc-play.exe --bin build-win \\
        --server ours --out ours/
    python tools/stock_controls.py LAB --launcher openbc-play.exe --bin build-win \\
        --server stock --out stock/
    python tools/stock_controls.py --compare stock/ ours/ --scatter stock2/ stock3/

An original client, Alpha, does one thing after another. The other player, Beta, is
a second original client (--other client) or an OpenBC bot (--other bot). After each
step it is written down what both see of both ships. Run on the original server and
on ours, the two results should be the same. What is done and what has to come of it is
in docs/validation/scenes.json, see scenes.py. LAB is described in stock_lab.py; the
second client is a third copy of the game in it, client2.
"""

import atexit
import argparse
import contextlib
import glob
import hashlib
import io
import collections
import json
import locale
import math
import os
import shutil
import signal
import random
import re
import shutil
import socket
import subprocess
import threading
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bot_fight                                                  # noqa: E402
import game_clock                                           # noqa: E402
import native_server                                        # noqa: E402
from mods import STOCK_MARKS, known, modded                  # noqa: E402,F401
import scenes                                               # noqa: E402
import slow_link                                            # noqa: E402
import stock_crash
import stock_hang
import stock_lab                                            # noqa: E402
import world_check                                            # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PORT = 22101          # the original's own; the launcher can give it another
BOT_SHIPS = {3: "galaxy", 5: "sovereign", 7: "vorcha", 8: "warbird", 12: "cardhybrid",
             13: "kessokheavy"}

# The game never sets whether a system tells the others that it goes on or off, except
# for the phasers (docs/validation/original-defects.md), so for all others that is by
# chance. Where the phasers are in the power list of the ships of the scenes:
ANNOUNCED = {"Alpha": 3, "Beta": 7}

# A scene in which that decides what happens: the step, who looks at whom, the place of
# the system in the power list, and what has to happen when it was kept back. A run is
# held only against runs of the original in which the same was announced.
SHIELDS_OFF = {"do": "beta alert 0", "screen": "alpha", "of": "Beta", "power": 1}
KINDS = {"shields": dict(SHIELDS_OFF, **{
    "kept back": {"fire primary 1": ["Beta shield 1 falls", "Beta hull holds"]}}),
    # The same announcement, but no step of these names what has to happen.
    "lowphasers": dict(SHIELDS_OFF, **{"kept back": {}}),
    "blindbeam": dict(SHIELDS_OFF, **{"kept back": {}})}
# The same chance the other way round: Beta looks at Alpha, which is then shot at. Kept
# back, the hits go to the hull on both servers, else the rear shield drains.
KINDS["repairs"] = KINDS["repairqueue"] = {"do": "alert 0", "screen": "beta", "of": "Alpha",
                                           "power": 1, "kept back": {}}
# Fired on with its shields still down, so the same chance decides where the hits go.
KINDS["holes"] = dict(KINDS["repairs"])
KINDS["killtorpedo"] = KINDS["killphaser"] = dict(SHIELDS_OFF, **{"kept back": {}})


class BotSeat:
    """openbc-bot in a captain's seat, told what the scene tells that seat. It reads the
    orders file as the pilot reads orders.cfg, and answers each on its output:
    "order N done" or "order N failed"."""

    def __init__(self, process, orders, output):
        self.process, self.orders, self.output = process, orders, output
        self.lines = []

    def act(self, what, seconds=8):
        """"done", "failed" or "no answer"."""
        self.lines.append(f"{len(self.lines) + 1} {what}")
        with open(self.orders + ".new", "w", encoding="utf-8", newline="\n") as f:
            f.write("".join(line + "\n" for line in self.lines))
        for _ in range(50):
            try:
                os.replace(self.orders + ".new", self.orders)
                break
            except PermissionError:     # the bot is reading it
                time.sleep(0.02)
        else:
            raise RuntimeError(f"cannot write {self.orders}")
        answer = f"order {len(self.lines)} "
        until = game_clock.now() + seconds
        while True:
            with open(self.output, encoding="utf-8", errors="replace") as f:
                for line in f:
                    if line.startswith(answer) and line.endswith("\n"):
                        return line[len(answer):].strip()
            if game_clock.now() >= until or self.process.poll() is not None:
                return "no answer"
            game_clock.sleep(0.1)

    def quit(self):
        """Leave as a player does; False if it did not go by itself."""
        self.act("quit", 3)
        try:
            self.process.wait(20)
            return True
        except subprocess.TimeoutExpired:
            self.drop()
            return False

    def drop(self):
        """Gone without a word, as on a dead line."""
        self.process.kill()
        self.process.wait(20)


def heard(game):
    """Whether the game still takes an order: its pilot logs the orders when they
    change. "rays" is read by the survey of shapes alone, so it changes nothing."""
    seen = len(game.lines)
    game.order(rays=str(100 + seen))
    return game.wait(lambda f: f[2] == "orders" and f in game.lines[seen:], SILENCE) is not None


def fight(alpha, ended, until):
    """Kill Beta again and again. Between kills Alpha starts afresh as well, or it would
    end up close by with its torpedoes spent, and take minutes to a kill."""
    while game_clock.now() < until:
        after = game_clock.now()
        alpha.order(do="attack", target="Beta")
        event = alpha.wait(lambda f: ended(f) or
                           f[2] == "ship" and f[3] == "Beta" and f[14] == "1" and
                           float(f[1]) > after, until - after)
        if event is None or event[2] == "state":
            return event
        alpha.order(do="hold", target="Beta")
        over = alpha.wait(ended, 3)
        if over:
            return over
        alpha.act("selfdestruct")
        over = alpha.wait(ended, 22)    # the count, the explosion and the next ship
        if over:
            return over
    return None


def query(port):
    """What the game's list of servers is told about the server on this port."""
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.settimeout(3)
    try:
        s.sendto(b"\\status\\", ("127.0.0.1", port))
        return s.recv(4096).decode("latin-1")
    except OSError:
        return None
    finally:
        s.close()


def digest(*paths):
    """A short mark for the contents of files and folders, None if one is not there."""
    mark = hashlib.sha256()
    for path in paths:
        if not os.path.exists(path):
            return None
        files = [path] if os.path.isfile(path) else sorted(
            os.path.join(folder, name) for folder, _, names in os.walk(path)
            for name in names)
        for file in files:
            with open(file, "rb") as f:     # the same with either kind of line end
                mark.update(f.read().replace(b"\r\n", b"\n") + b"\0")
    return mark.hexdigest()[:12]


def scripts_digest(folder):
    """A mark for the game's own scripts: the compiled ones that have no source beside
    them. The others are the lab's, and what the game makes of them changes by itself."""
    found = sorted(os.path.join(path, name) for path, _, names in os.walk(folder)
                   for name in names
                   if name.lower().endswith(".pyc") and name[:-1] not in names)
    mark = hashlib.sha256()
    for file in found:
        with open(file, "rb") as f:
            mark.update(os.path.relpath(file, folder).lower().replace("\\", "/").encode()
                        + b"\0" + f.read() + b"\0")
    return mark.hexdigest()[:12] if found else None


# What a person is asked to do for each step, when one plays in the pilot's place
ASK = {"target Beta": "make Beta your target",
       "fire primary 1": "start your phasers and keep firing",
       "fire primary 0": "stop your phasers",
       "fire secondary 1": "start your torpedoes and keep firing",
       "fire secondary 0": "stop your torpedoes",
       "fly 50": "set your impulse to half",
       "fly 0": "set your impulse to zero"}


READY = 5       # seconds of notice a person gets


def count_down(what, ready, pause):
    """Tell the person at Alpha's window what comes next, and count to it."""
    print(f"\nNEXT: {ASK[what]}", end="", flush=True)
    for left in range(ready, 0, -1):
        print(f" {left}", end="", flush=True)
        pause(1)


def link_faults(a):
    """What --dup, --burst and --cut ask of the link, as slow_link.Link takes it."""
    faults = {}
    if getattr(a, "dup", 0.0):
        faults["dup"] = a.dup / 100
    if getattr(a, "burst", 1.0) > 1:
        faults["burst"] = a.burst
    if getattr(a, "cut", None):
        faults["cut"] = a.cut
    return faults


def mod_scripts(a):
    """In a mod's flight: the game folder whose weapon scripts our server runs, checked as
    for any owner. None for a build from before it could, which has no list of them."""
    known = os.path.join(a.bin, "manifests", "known-scripts.txt")
    return os.path.join(a.lab, "client2") if os.environ.get("OPENBC_MOD") and \
        os.path.isfile(known) else None


def facts(a, data):
    """What a line in runs.csv needs to know about a run."""
    helper = "none"
    if a.launcher:
        helper = str(digest(a.launcher, os.path.join(os.path.dirname(a.launcher),
                                                     "openbc-clock.dll")))
        helper += ", own clock" if a.own_clock else ""
    ours = a.server == "ours"
    games = [(a.lab, x) for x in {a.copy, *(["client2"] if a.other == "client" else [])}]
    if getattr(a, "third", None):               # Gamma's, from another lab
        games.append((a.third, "client"))
    native = native_server.wanted(a.bin, under_wine()) if ours else None
    build = digest(native or os.path.join(a.bin, "openbc-server.exe")) if ours else None
    return {**({"capture": True} if stock_lab.capturing(a.launcher) else {}),
            **({"server system": "linux"} if native else {}),
            **({"mod": os.environ["OPENBC_MOD"]} if os.environ.get("OPENBC_MOD") else {}),
            **({"scripts": bool(mod_scripts(a))} if ours and os.environ.get("OPENBC_MOD") else {}),
            "scene": scenes.name_of(a.scene, scenes.SCENES[a.scene][-1]),
            "server": a.server, "other": a.other, "records": RECORDS,
            **({"mend_first_switch": True}
               if ours and scenes.SCENES[a.scene][-1]["setup"].get("mend_first_switch") else {}),
            "link": [*(a.link or (0, 0)), getattr(a, "lose", 0.0),
                     *([link_faults(a)] if link_faults(a) else [])]
            if getattr(a, "lose", 0.0) or link_faults(a) else a.link,
            "link seed": slow_link.SEEDS[getattr(a, "link_seed", 0)]
            if a.link or getattr(a, "lose", 0.0) or link_faults(a) else None, "tap": a.tap, "minimized": a.minimize, "manual": a.manual,
            "client_scripts": " ".join(sorted(
                {str(scripts_digest(os.path.join(lab, x, "scripts"))) for lab, x in games})),
            "locale": " ".join(str(x) for x in (*locale.getlocale(),
                                                locale.getpreferredencoding(False))),
            # The original draws its own, and the lab neither sets nor reads it.
            "seed": "unknown",
            "client_build": " ".join(sorted({str(digest(os.path.join(lab, x, "stbc.exe")))
                                             for lab, x in games})),
            "openbc_build": f"{a.build} {build}".strip() if ours else None,
            "reference_build": digest(os.path.join(a.lab, "dedi", "stbc.exe")),
            "data": digest(data) if ours else None,
            "pilot": digest(stock_lab.PILOT), "helper": helper,
            # pictures a second the games "drew" into nothing, see steady_clock/no_draw.c
            "no_draw": os.environ.get("OPENBC_NO_DRAW") if a.launcher else None,
            # pictures a second the original's server was held to; what it did is in
            # "pictures" under "server"
            "host pictures asked": os.environ.get("OPENBC_HOST_PICTURES")
                                   if a.launcher and not ours else None,
            # game seconds to a real one, see tools/game_clock.py
            "speed": game_clock.SPEED if game_clock.SPEED != 1 else None}


LOADING = 2     # the first lines of a .frames file, a real second each
STOOD = 3.0     # real seconds a game may run past its last line: one starting and one unwritten


def rates(folder):
    """What the .frames file of each game of a run says: from after its loading, the
    pictures a second of game time in the middle one of its seconds and in the slowest,
    and the longest it took for a picture, in game milliseconds; None if there is no more
    than the loading. "covered" is the game seconds all its lines cover, "still" the game
    milliseconds of the lines at its end that have no picture."""
    found = {}
    for name in sorted(os.listdir(folder)):
        if name.endswith(".frames"):
            with open(os.path.join(folder, name), encoding="ascii") as f:
                lines = [[int(n) for n in x.split("\t")] for x in f.read().split("\n")[:-1]]
            if not lines:
                continue
            later = [x for x in lines[LOADING:] if x[0] > 0]
            each = sorted(1000 * x[1] / x[0] for x in later)
            halts = [x[6] for x in later if len(x) > 6]
            still = 0
            for x in reversed(lines[LOADING:]):
                if x[1]:
                    break
                still += x[0]
            found[name[:-len(".frames")]] = {
                "middle": round(each[len(each) // 2], 1) if each else None,
                "slowest": round(each[0], 1) if each else None,
                "halt": max(halts) if halts else None,
                "covered": sum(x[0] for x in lines) / 1000, "still": still}
    return found


def pace(ran, found, asked, speed):
    """Which games did not hand over pictures enough, which were too short a time in the
    run to say, and the longest halt of each. ran: the real seconds each game was in it.
    A line is only written when the game turns, so one that stands still to the end shows
    by the time its lines do not cover."""
    slow, unjudged, halts = {}, [], {}
    for name, seconds in sorted(ran.items()):
        r = found.get(name)
        stood = seconds - (r["covered"] / speed if r else 0)
        halt = [r["halt"], r["still"]] if r else []
        if stood > STOOD:
            halt.append((r["still"] if r else 0) + round(1000 * speed * stood))
        halts[name] = max((h for h in halt if h is not None), default=None)
        if stood > STOOD:
            slow[name] = f"{stood:.0f} s after its last line"
        elif r and r["still"] > 1000 * speed * STOOD:
            slow[name] = f"no picture in its last {r['still'] / 1000:.0f} game seconds"
        elif not r or r["middle"] is None:
            unjudged.append(name)
        elif r["middle"] < 0.95 * asked:
            slow[name] = r["middle"]
    return slow, unjudged, halts


# How long our server is given to go when asked, before it is killed. It tells its players
# and writes out what it holds, its telemetry with the rest.
ASK_WAIT = 8
# Then it is asked a second time, which leaves its players untold: by now their games are
# closed and answer no goodbye, for which it would wait 15 s.
ASK_AGAIN = 1.5
# Where the Ctrl+Break does not reach it (under_wine), it is told on its console instead,
# which can be said only once: long enough for the whole of the 15 s goodbye.
CONSOLE_WAIT = 20


def under_wine():
    """There the Ctrl+Break does not reach the server: seen on a farm machine."""
    if os.name != "nt":
        return False
    import ctypes
    return hasattr(ctypes.WinDLL("ntdll"), "wine_get_version")


def behind_launcher(launcher):
    """(gone(seconds), kill()) for the server a launcher started, held before anything is
    asked of either: the launcher goes at once on the same signal. None if not found."""
    rows, kernel = processes()
    for pid, parent, exe in rows:
        if parent == launcher and exe == b"openbc-server.exe":
            handle = kernel.OpenProcess(0x00100001, False, pid)     # wait for it, end it
            if handle:
                return (lambda seconds: kernel.WaitForSingleObject(
                            handle, int(seconds * 1000)) == 0,
                        lambda: kernel.TerminateProcess(handle, 1))
    return None


def ask(program, seconds, behind=None):
    """Ask our server to stop, as Ctrl+Break on its console does, or SIGTERM: "asked" if
    it went, "killed" if it has to be, or had to be here, behind the launcher."""
    def gone(wait):
        try:
            program.wait(wait)
        except subprocess.TimeoutExpired:
            return False
        return True

    server, kill = behind or (gone, None)   # without behind, end() kills what stays
    def signalled():
        # Only ever to a group of its own, see start_program(), and only while the server
        # in it lives. By its number: the launcher that began the group may be gone.
        try:
            os.kill(program.pid, signal.CTRL_BREAK_EVENT if os.name == "nt" else signal.SIGTERM)
        except OSError:     # no console to send it through
            return False
        return True

    first = min(ASK_AGAIN, seconds)
    if signalled() and (server(first) or signalled() and server(seconds - first)):
        return "asked"
    if kill:
        kill()
    return "killed"


def console_reaches(exe):
    """Whether this server is to be told to stop on its console: where no Ctrl+Break
    reaches it, and only one that has --console, which it would else refuse."""
    if not under_wine() or game_clock.SPEED != 1:   # behind the launcher the pipe is its
        return False
    with open(exe, "rb") as f:
        return b"--console" in f.read()


def tell_console(program, seconds=CONSOLE_WAIT):
    """Our server's own "shutdown", as its owner would type it: "asked" if it went."""
    try:
        program.stdin.write(b"shutdown 0\n")
        program.stdin.close()
        program.wait(seconds)
    except (OSError, ValueError, subprocess.TimeoutExpired):
        return "killed"
    return "asked"


def start_program(command, name, **how):
    """Start one of our programs. Our server is asked to stop at the end, which takes a
    group of its own."""
    ours = name == "openbc-server.exe"
    program = subprocess.Popen(command, **how, creationflags=subprocess.CREATE_NEW_PROCESS_GROUP
                               if ours and os.name == "nt" else 0)
    program.asked_to_stop = ours
    return program


def end(program, seconds=ASK_WAIT):
    if getattr(program, "native", False):   # the Linux server beside games under Wine
        program.how = program.stop(seconds)
        return
    launched = game_clock.SPEED != 1 and os.name == "nt"   # behind the launcher
    if getattr(program, "console", False) and program.poll() is None:
        program.how = tell_console(program)
    elif getattr(program, "asked_to_stop", False) and program.poll() is None:
        behind = behind_launcher(program.pid) if launched else None
        if (behind or not launched) and not under_wine():
            program.how = ask(program, seconds, behind)
        else:
            program.how = "killed"
    if launched:    # end what it started too
        subprocess.run(["taskkill", "/T", "/F", "/PID", str(program.pid)],
                       capture_output=True, check=False)
    program.terminate()
    try:
        program.wait(20)
    except subprocess.TimeoutExpired:
        program.kill()
        program.wait()


def close_all(closers, every=False):
    """Run each of these, whatever the others do: a game or a server left behind holds
    its port. Gives back an interrupt that came meanwhile, for the caller to raise; with
    `every`, also the first failure of another kind. A fight's logs are whole by then, so
    it is not lost to one."""
    stopped = failed = None
    for close in closers:
        try:
            close()
        except BaseException as error:
            print(f"closing failed: {error!r}")
            if not isinstance(error, Exception):
                stopped = stopped or error
            failed = failed or error
    return stopped or (failed if every else None)


def tear_down(pending, games, programs, links):
    """The end of a scene, however it ends: first the orders still to come are settled, so
    that none reaches a game that is closing, then everything is closed, whatever fails.
    Gives back an interrupt that came meanwhile, see close_all()."""
    return close_all([lambda: settle_later(pending)]
                     + [g.__exit__ for g in reversed(games)]
                     + [lambda p=p: end(p) for p in programs]
                     + [link.__exit__ for link in links])


def telemetry_options(a, name, before):
    """(options, environment) that make our server or a bot tell telemetry: asked for by a
    file data/telemetry.on among the programs (bot_fight.telemetry_sink), which are the
    same either way. before: how many of this run's programs tell already."""
    if name not in ("openbc-server.exe", "openbc-bot.exe"):
        return [], {}
    out = os.path.abspath(a.out)
    sink, secret = bot_fight.telemetry_sink(
        a.bin, os.path.join(out, f"telemetry-{name[7:-4]}-{before}.jsonl.zst"))
    if not sink:
        return [], {}
    return [*sink, "--telemetry-run", bot_fight.run_name(out),
            "--telemetry-scene", scenes.name_of(a.scene, scenes.SCENES[a.scene][-1]),
            "--telemetry-build", a.build or "unnamed", "--telemetry-personal",
            # which text of the scenes this was flown by
            "--telemetry-tag", "scene_revision=%s" % str(digest(scenes.__file__))[:16],
            "--telemetry-tag", "records=%s" % RECORDS], secret


@contextlib.contextmanager
def switching(game, what, every, first):
    """Orders game what on and off by turns until the block ends, on if first is 1.
    Gives the times. An order that could not be given ends the run: half the switching
    is no evidence."""
    stop, times, wrong = threading.Event(), [], []

    def go():
        on = first
        try:
            while not stop.is_set():
                game.give(f"{what} {on}")
                times.append((game_clock.now(), on))
                on = 1 - on
                stop.wait(every)
        except BaseException as e:      # pylint: disable=broad-except
            wrong.append(e)             # a thread's own end would go unseen

    thread = threading.Thread(target=go, daemon=True)
    thread.start()
    try:
        yield times
    finally:
        stop.set()
        thread.join()
    if wrong:
        raise SystemExit(f"{what} was not switched all the while: "
                         f"{type(wrong[0]).__name__} {wrong[0]}") from wrong[0]


def ship_names(numbers, data):
    """What the ship data in this folder calls the ships of these numbers."""
    names = {}
    for file in glob.glob(os.path.join(data, "ships", "*", "ship.json")):
        with open(file, encoding="utf-8") as f:
            ship = json.load(f)
        names[ship["species_id"]] = ship["name"]
    return [names[n] for n in numbers]


def own_settings(setup, data):
    """What our server's owner would write in server.toml for this scene, or ""."""
    said = ""
    if "captain_ships" in setup:
        said += f"[server]\ncaptain_ships = {json.dumps(setup['captain_ships'])}\n"
    game = ""
    if "computer_ships" in setup:       # the numbers of the ships nobody flies, by side
        game += "".join(
            f"team{side}_ships = {json.dumps(ship_names(numbers, data))}\n"
            for side, numbers in enumerate(setup["computer_ships"], 1))
    if not setup.get("collisions", True):
        game += "collision_damage = false\n"
    return said + (f"[game]\n{game}" if game else "")


def inside(folder, name):
    """The path of what a scene names, which may not lead out of that folder."""
    base = os.path.abspath(folder)
    full = os.path.abspath(os.path.join(base, name))
    if not full.startswith(base + os.sep):
        raise ValueError(f"a scene names a path outside its game: {name}")
    return full


def empty_folders(setup, lab):
    """Folders a mod's archive has with nothing in them, which no copy of its files brings."""
    for folder in setup.get("folders", []):
        for copy in ("client", "client2", "dedi"):
            os.makedirs(inside(os.path.join(lab, copy), folder), exist_ok=True)


def bring_kept(setup, lab, out):
    """Files the original writes as it runs, put beside the flight's own."""
    for name in setup.get("keep", []):
        full = inside(os.path.join(lab, "dedi"), name)
        if os.path.isfile(full):
            shutil.copy2(full, out)


def computer_ships(setup):
    """The same for an original server: the pilot's orders."""
    return {f"team{side}ships": ",".join(map(str, numbers))
            for side, numbers in enumerate(setup.get("computer_ships", []), 1)}


def where_it_stands(game, folder):
    """Writes down where a stopped game is. That it can't is no part of the flight."""
    try:
        stock_hang.report(game.exe, folder, game.process.pid)
    except Exception as error:
        print(f"where it stands is not known: {error!r}")


STANDS_STILL = 8.0      # seconds without a word from a game that reports every second
HUNG = 15.0             # a game silent this long when the scene ends has hung
LOOKS = 2               # so often one game is looked into: a look takes half a minute
one_look = threading.Lock()


def silent(games, over=HUNG):
    """The players' games still running that have said nothing for that long: hung."""
    found = []
    for g in games:
        try:
            still = time.time() - os.path.getmtime(os.path.join(g.folder, "pilot.cfg"))
        except OSError:
            continue
        if g.role != "dedi" and g.process and g.process.poll() is None and still > over:
            found.append(g.role)
    return found


def look_at_silent(games, hung, folder):
    """Each game that has hung is looked into while it still runs, not only the first
    player's: the one that stopped is often another."""
    for g in games:
        if g.role in hung and g.process and g.process.poll() is None:
            with one_look:      # a look begun while the scene ran is finished first
                try:
                    with open(os.path.join(folder, "hang.txt"), "a", encoding="utf-8") as out:
                        out.write(f"{g.role} was silent at the end\n")
                except OSError as error:    # the games still have to be closed
                    print(f"hang.txt cannot be written: {error!r}")
                where_it_stands(g, folder)


def look_when_still(name, game, folder, over, nap=1.0):
    """Looks into a game whenever it has reported nothing for a while, until `over` is set."""
    looks = 0
    while looks < LOOKS and not over.wait(nap):
        try:
            still = time.time() - os.path.getmtime(os.path.join(game.folder, "pilot.cfg"))
        except OSError:
            continue
        if still < STANDS_STILL:
            continue
        looks += 1
        with one_look:
            with open(os.path.join(folder, "hang.txt"), "a", encoding="utf-8") as out:
                out.write(f"{name} has said nothing for {still:.0f} s\n")
            where_it_stands(game, folder)


def memory_of(sides, folder):
    """What each player's game takes now. Put into memory.tsv at once: steps.json comes at
    the end, and a long flight somebody stops never gets there."""
    taken = {n: stock_lab.job_memory(g.let_go.job) if getattr(g, "let_go", None)
             else f"no job: {type(g).__name__}" for n, g in sides.items()}
    try:
        with open(os.path.join(folder, "memory.tsv"), "a", encoding="utf-8") as out:
            for n, m in taken.items():
                row = [m["commit"], m["working"]] if isinstance(m, dict) else [m]
                out.write("\t".join(map(str, [f"{time.time():.1f}", n, *row])) + "\n")
    except OSError as error:        # the scene goes on
        print(f"memory.tsv cannot be written: {error!r}")
    return taken


def games_crashed(left, games, sides=(), fell=None):
    """Crash reports of a run: of the games gone before it ended (left) and of those
    still there, and one for each watched game (sides, asked of fell by name) that fell
    without writing one. None if a report cannot be read: run()'s finally calls this
    before it closes the games, and must get there."""
    try:
        unwritten = sum(1 for name, g in dict(sides).items()
                        if fell and not g.crashes() and fell(name))
        return sum(left) + sum(g.crashes() for g in games) + unwritten
    except OSError as error:
        print(f"the crash reports cannot be read: {error!r}")
        return None


def run(a):
    a.out = os.path.abspath(a.out)      # the launcher starts a program in its own folder
    os.makedirs(a.out)
    path = lambda name: os.path.join(a.out, name)
    env = dict(os.environ, __COMPAT_LAYER="RunAsInvoker")
    os.environ.pop("OPENBC_GAME_PORT", None)
    if a.port != PORT:
        os.environ["OPENBC_GAME_PORT"] = str(a.port)
    stock_lab.FIRST_WINDOW = 2 * a.lane
    stock_lab.MINIMIZE = a.minimize
    os.environ.pop("OPENBC_CLOCK_KEEP_ALL", None)
    if a.own_clock:
        os.environ["OPENBC_CLOCK_KEEP_ALL"] = "1"
    games, programs, links, left = [], [], [], []   # left: crashes of games gone
    flown = {}          # every game that ran, gone or not, by the name of its log
    timed = {}          # the games that count their pictures, by the name of their log

    def start(game, own="127.0.0.1"):
        # Inside this PC only, or Windows asks about every new copy. An original
        # server takes one player from each address.
        os.environ["OPENBC_GAME_ADDRESS"] = own
        # A scene can name the games that are to believe they are on a modem.
        log = os.path.splitext(os.path.basename(game.frames))[0]
        who = log.rstrip("0123456789")
        if who.lower() in (x.lower() for x in setup.get("modem", ())):
            os.environ["OPENBC_GAME_MODEM"] = "1"
        else:
            os.environ.pop("OPENBC_GAME_MODEM", None)
        game.doing(f"{a.scene}: starting", server)
        game.together = games
        game.__enter__()
        games.append(game)
        flown[log] = game
        if game_clock.SPEED != 1 or os.environ.get("OPENBC_NO_DRAW"):
            timed[log] = game
        return game

    telling = []        # the programs started with telemetry, for their files' names

    def program(name, *options, output=None):
        exe = os.path.abspath(os.path.join(a.bin, name))
        native = (native_server.wanted(a.bin, under_wine())
                  if name == "openbc-server.exe" else None)
        extra, secret = telemetry_options(a, name, len(telling))
        if native and secret:       # no password goes to it: its rows go to a file
            extra = ["--telemetry", "file:" + os.path.join(
                os.path.abspath(a.out), "telemetry-server-0.jsonl.zst"), *extra[4:]]
            secret = {}
        if extra:
            telling.append(name)
            options = (*options, *extra)
        if native:
            if game_clock.SPEED != 1:
                raise SystemExit("the Linux server runs at the games' own speed only")
            programs.append(native_server.Server(
                native, list(options), path(output or name + ".out"), a.out, ROOT))
            return programs[-1]
        out = open(path(output or name + ".out"), "w", encoding="utf-8")
        start, own = [], env
        if game_clock.SPEED != 1:   # the launcher gives it the games' clock, no more
            start = [os.path.abspath(a.launcher)]
            own = {k: v for k, v in os.environ.items() if k not in
                   ("OPENBC_GAME_PORT", "OPENBC_GAME_ADDRESS", "OPENBC_NO_DRAW",
                    "OPENBC_FRAME_LOG", "OPENBC_GAME_MODEM")}
        if secret:
            own = dict(os.environ if own is None else own, **secret)
        # A scene that stops the server types "shutdown" to it: a drawn machine has no
        # console to send Ctrl+Break through.
        console = name == "openbc-server.exe" and (console_reaches(exe) or stops_server)
        if console:
            options = [*options, "--console"]
        programs.append(start_program(start + [exe, *options], name, cwd=ROOT, env=own,
                                      stdout=out, stderr=subprocess.STDOUT,
                                      stdin=subprocess.PIPE if console else subprocess.DEVNULL))
        programs[-1].console = console
        return programs[-1]

    def watch(seconds):
        end = game_clock.now() + seconds
        while game_clock.now() < end:
            for game in games:
                game.poll()
            game_clock.sleep(0.1)

    data = os.path.join(a.bin, "data", "vanilla-1.1")       # a build kept with its data
    if not os.path.isdir(data):
        data = os.path.join(ROOT, "data", "vanilla-1.1")
    data = os.path.abspath(data)
    scene_over = threading.Event()
    done, pending = [], []      # pending: the orders of "later" steps, see order_later
    server = "ORIGINAL" if a.server == "stock" else "OPENBC"
    about = facts(a, data)
    if scenes.SCENES[a.scene][-1].get("menus"):
        about["menus"] = True
        if not os.environ.get("OPENBC_NO_DRAW"):     # see stock_lab.SHOWN
            about["minimized"] = False
    scene = scenes.SCENES[a.scene][-1]
    stops_server = any(r["do"] == "server stop" for r in scene["steps"])
    setup = scene["setup"]
    system, mission, limits = setup["map"], setup["mission"], setup["limits"]
    empty_folders(setup, a.lab)
    atexit.register(bring_kept, setup, a.lab, a.out)

    def pilot(name):
        orders = dict(name=name, do="hold", **setup[name])
        if "settings" in orders:            # lines of that game's options.cfg
            orders["settings"] = {start.encode(): value.encode()
                                  for start, value in orders["settings"].items()}
        return orders

    joins = {"Alpha": 0, "Beta": 0, "Gamma": 0}

    def log_of(name):
        """A log of its own for every time somebody joins."""
        joins[name] += 1
        return path(name.lower() + (str(joins[name]) if joins[name] > 1 else "") + ".log")

    # A scene in which somebody comes back joins through the menus: a game started with
    # -Client sends the same connect key every time, a player a new one.
    menus = bool(scene.get("menus"))
    os.environ.pop("OPENBC_GAME_SEARCH", None)
    if menus:
        os.environ["OPENBC_GAME_SEARCH"] = "127.0.0.1"
    # The way through the menus takes longer, and so does a wait for the next round, and a
    # large mod that reads all its scripts again after a file was sent (20 s, Orion Delta).
    patience = setup.get("patience", 90 if menus or setup.get("torpedo_fix") else 40)
    stock_lab.SHOWN = menus and not os.environ.get("OPENBC_NO_DRAW")

    def client(lab, log, copy="client", **orders):
        if not menus:
            return stock_lab.client(lab, log, a.launcher, copy=copy, **orders)
        name = orders.pop("name")
        join = orders.pop("join", "1")
        if stock_lab.SHOWN:                 # the host has to be up to be found
            for game in games:
                if game.role == "dedi":
                    game.window.bring_up()
        return stock_lab.StockGame(os.path.join(lab, copy), ["-Name", name], log,
                                   a.launcher, join=join, **orders)

    def in_now(game):
        """A menu join is through: the windows go away again, as in any other run."""
        if stock_lab.SHOWN:
            for each in [game, *(x for x in games if x.role == "dedi")]:
                each.window.put_away()

    def refuse_first(name, begin):
        """A game that is offered the server's file, says Cancel and leaves; the one
        that comes after it is not offered it again."""
        orders = pilot(name)
        orders.pop("dialog", None)
        game = begin(orders)
        if not game.wait(lambda f: f[2] == "dialog" and f[3] == "shown", patience):
            raise SystemExit(f"{name} was not offered the file")
        game_clock.sleep(3)
        game.window.update()
        photograph(name.lower(), game, "box")
        game.order(dialog="Cancel")
        if not game.wait(lambda f: f[2] == "dialog" and f[3] == "pressed", patience):
            raise SystemExit(f"{name} did not press Cancel")
        game_clock.sleep(5)
        game.window.update()
        photograph(name.lower(), game, "refused")      # what the player is left with
        game.act("quit", 3)
        try:
            game.process.wait(20)
        except subprocess.TimeoutExpired:
            print(f"{name} did not quit by itself")
        game.__exit__()
        left.append(game.crashes())
        games.remove(game)
        game_clock.sleep(10)

    def ignore_first(name, begin):
        """A game that is offered the server's file and answers neither way; the server
        takes the seat back, and the one that comes after it is not offered it again."""
        orders = pilot(name)
        orders.pop("dialog", None)
        game = begin(orders)
        if not game.wait(lambda f: f[2] == "dialog" and f[3] == "shown", patience):
            raise SystemExit(f"{name} was not offered the file")
        game.window.update()
        photograph(name.lower(), game, "box")
        for _ in range(60):
            game_clock.sleep(5)
            with open(path("server.log"), encoding="utf-8", errors="replace") as log:
                if "did not answer the file box" in log.read():
                    break
        else:
            raise SystemExit(f"{name} kept its seat at the box")
        game_clock.sleep(5)
        game.window.update()
        photograph(name.lower(), game, "boxafter")
        game.act("quit", 3)
        try:
            game.process.wait(20)
        except subprocess.TimeoutExpired:
            print(f"{name} did not quit by itself")
        game.__exit__()
        left.append(game.crashes())
        games.remove(game)
        game_clock.sleep(10)

    def photograph(who, game, name):
        if game.window.photograph(path(f"{name}-{who}.png")):
            print(f"picture {name}-{who}.png")
        else:
            print(f"no picture {name}-{who}")

    def leave_old_copy(copy, kind):
        """What a game's folder has before it joins, as setup "old_copy" says: "old", a
        file of the server's name with other words; "cannot", a folder the game may
        make no file in; any other text, that as the file, as kept from another server."""
        folder = os.path.join(a.lab, copy, "scripts", "Multiplayer")
        where = os.path.join(folder, "OpenBCTorpedoFix.py")
        everyone = "*S-1-1-0"
        if kind == "cannot":
            atexit.register(subprocess.run, ["icacls", folder, "/remove:d", everyone],
                            capture_output=True)
            subprocess.run(["icacls", folder, "/deny", f"{everyone}:(WD)"],
                           check=True, capture_output=True)
            return
        with open(where, "w", encoding="ascii", newline="\n") as out:
            out.write(kind if "\n" in kind else "# an older copy\n")

        def take_away():
            for name in (where, where + "c"):
                if os.path.exists(name):
                    os.remove(name)
        atexit.register(take_away)

    for who, kind in setup.get("old_copy", {}).items():
        leave_old_copy(a.copy if who == "Alpha" else "client2", kind)

    def join_alpha():
        if setup.get("solo"):       # a game that joins nobody and stays at its menu
            alpha = start(client(a.lab, log_of("Alpha"), copy=a.copy, join="0",
                                 **pilot("Alpha")))
            if not alpha.state("no game", patience):
                raise SystemExit("Alpha did not come up")
            watch(15)
            return alpha
        if setup.get("refuses") == "Alpha":
            refuse_first("Alpha", lambda orders: start(
                client(a.lab, log_of("Alpha"), copy=a.copy, **orders)))
        if setup.get("ignores") == "Alpha":
            ignore_first("Alpha", lambda orders: start(
                client(a.lab, log_of("Alpha"), copy=a.copy, **orders)))
        alpha = start(client(a.lab, log_of("Alpha"), copy=a.copy, **pilot("Alpha")))
        if not alpha.state("flying", patience):
            where_it_stands(alpha, a.out)
            raise SystemExit("Alpha got no ship")
        in_now(alpha)
        return alpha

    def join_beta(choosing=False, pictured=False):
        if a.other == "client":
            orders = pilot("Beta")
            if choosing:
                orders["ship"] = 0
            beta = start(client(a.lab, log_of("Beta"), copy="client2", **orders),
                         "127.0.0.2")
            got = watch_join(beta, a.out, "joining", patience) if pictured \
                else beta.state("choosing" if choosing else "flying", patience)
            if not got:
                where_it_stands(beta, a.out)
                raise SystemExit("Beta got no " + ("menu" if choosing else "ship"))
            in_now(beta)
            return beta
        bots.append(None)
        # What a bot that comes again writes does not go over what it wrote before.
        again = "" if len(bots) == 1 else str(len(bots))
        orders, output = path(f"beta{again}.orders"), f"openbc-bot{again}.out"
        with open(orders, "w", encoding="utf-8"):
            pass
        process = program("openbc-bot.exe", "--join", f"127.0.0.1:{int(os.environ.get('OPENBC_GAME_PORT') or a.port)}",
                "--data", data,
                "--answers", os.path.join(ROOT, "manifests", "vanilla-1.1-answers.txt"),
                "--from", "127.0.0.2", "--name", "Beta",
                "--ship", BOT_SHIPS[setup["Beta"]["ship"]],
                "--pos", setup["Beta"]["at"].replace(" ", ","), "--orders", orders,
                "--track", path(f"beta{again}.tsv"),
                "--capture", path(f"messages{again}.txt"), "-v",
                *(["--no-acks-after", str(setup["Beta"]["no_acks"])]
                  if "no_acks" in setup["Beta"] else []),
                *(["--team", str(setup["Beta"]["team"])] if mission != "Mission1" else []),
                output=output)
        bots[-1] = BotSeat(process, orders, path(output))
        return bots[-1]

    def crowd(count, seconds, ship, at, team=None, name="Gamma", address="127.0.0.3"):
        """Bots, the name and on, that leave by themselves. A team of "-" is none."""
        crowds.append(None)
        program("openbc-bot.exe", "--join", f"127.0.0.1:{int(os.environ.get('OPENBC_GAME_PORT') or PORT)}",
                "--data", data,
                "--answers", os.path.join(ROOT, "manifests", "vanilla-1.1-answers.txt"),
                "--from", address, "--name", name, "--count", str(count),
                *(["--team", str(team)] if team not in (None, "-") else []),
                "--ship", ship, "--pos", at, "--spacing", "20", "--behavior", "idle",
                "--weapons", "none", "--duration", str(seconds))

    def captains(count, seconds):
        """Captains in one program, as on a public game: they fight by themselves, and
        write down what each was sent and where it saw every ship."""
        crowds.append(None)
        program("openbc-bot.exe", "--join", f"127.0.0.1:{int(os.environ.get('OPENBC_GAME_PORT') or a.port)}",
                "--data", data,
                "--answers", os.path.join(ROOT, "manifests", "vanilla-1.1-answers.txt"),
                "--from", "127.0.0.3", "--count", str(count), "--mind", str(random.randrange(1, 1000)),
                "--finish", "--deck", "--duration", str(seconds),
                "--capture", path("captains.txt"), "--track", path("captains.tsv"),
                output="openbc-bot-captains.out")

    def join_gamma():
        """Somebody new, in the second copy after Beta has left it, from an address of
        their own: whoever comes now gets the seat that is free."""
        # with --third, another lab's copy, so that Beta can stay
        third = getattr(a, "third", None)
        lab, copy = (third, "client") if third else (a.lab, "client2")
        # "gamma_from": from another's address while they play, and may not be let in
        gamma = start(client(lab, log_of("Gamma"), copy=copy, **pilot("Gamma")),
                      setup.get("gamma_from", "127.0.0.3"))
        if gamma.state("flying", patience):
            in_now(gamma)
            return gamma
        if "gamma_from" not in setup:
            where_it_stands(gamma, a.out)
            raise SystemExit("Gamma got no ship")
        gamma.__exit__()
        left.append(gamma.crashes())
        games.remove(gamma)
        return None

    crowds, bots = [], []   # bots: who sat in Beta's seat, the last one now
    sides = {}              # the games being watched, by name
    fell = None             # for a scene that watches for a crash: did that game fall?
    if setup.get("crash_stack"):
        fell = lambda name: stock_crash.fell(a.out, name)
    stopped_on_purpose = False
    try:
        if a.server == "ours":
            # The scene's "host" steps: ours reads them from a file, as a bot seat does.
            host_orders = any(rule["do"].startswith("host ") for rule in scene["steps"])
            if host_orders:
                with open(path("host.orders"), "w", encoding="utf-8"):
                    pass
            def record_folder():            # one for every server of this run
                os.makedirs(path("record"), exist_ok=True)
                return path("record")

            told = own_settings(setup, data)
            if told:
                with open(path("own.toml"), "w", encoding="utf-8") as f:
                    f.write(told)

            def start_server(again=""):
                return program("openbc-server.exe", "-p", str(a.port), "--no-master",
                        "--bind", "127.0.0.1", "--data", data,
                        # a mod's data brings the list of its files (tools/mod_data.py)
                        *(["--manifest", os.path.join(data, "hashes.json")]
                          if os.path.isfile(os.path.join(data, "hashes.json")) else []),
                        *(["--scripts", mod_scripts(a)] if mod_scripts(a) else []),
                        "--tick-report", "--log-file", path(f"server{again}.log"), "--track", path(f"server{again}.tsv"), "-v",
                        "--record", path(f"sent{again}.tsv"), "--system", str(system),
                        *(["--lab-orders", path("host.orders")] if host_orders else []),
                        "-m", f"Multiplayer.Episode.{mission}.{mission}",
                        # player seats; --max counts the server's own too
                        *(["--max", str(setup["seats"] + 1)] if "seats" in setup else []),
                        # the server's own, as its owner would run them
                        *(["--captains", str(setup["captains"])] if "captains" in setup else []),
                        *(["--config", path("own.toml")] if told else []),
                        *server_rounds(scene),
                        *(["--maps", setup["maps"]] if "maps" in setup else []),
                        *(["--all-maps"] if setup.get("all_maps") else []),
                        *(["--all-systems"] if setup.get("all_systems") else []),
                        # "stations_again": the server started again has them, the first not
                        *(["--stations"] if setup.get("stations")
                          or (again and setup.get("stations_again")) else []),
                        *(setup.get("again_with", []) if again else []),   # the second's own
                        *(["--torpedo-fix"] if setup.get("torpedo_fix") else []),
                        *(["--clock-fix"] if setup.get("clock_fix") else []),
                        *(["--mend-first-switch"] if setup.get("mend_first_switch") else []),
                        *(["--named-shots-after", str(setup["named_after"])]
                          if "named_after" in setup else []),
                        *(["--shot-record", record_folder()]
                          if setup.get("shot_record") else []),
                        # for flights with and without the early removal of wrecks
                        *(["--keep-wrecks"] if os.environ.get("OPENBC_KEEP_WRECKS")
                      or setup.get("keep wrecks") else []),
                        *(["--time-limit", str(limits["time"])] if "time" in limits else []),
                        *(["--frag-limit", str(limits["frags"])] if "frags" in limits
                          else []),
                        *(["--kill-limit"] if limits.get("points") == 0 else []),
                    output=f"openbc-server{again}.exe.out")

            if "warn_at" in setup:          # the warnings early, for pictures
                env["OPENBC_LAB_WARN_AT"] = setup["warn_at"]
            process = start_server()
            host = BotSeat(process, path("host.orders"), path("openbc-server.exe.out"))
            time.sleep(1)
        else:
            dedi = start(stock_lab.dedi(a.lab, path("server.log"), a.launcher, system,
                                        mission=mission, **limits, **computer_ships(setup),
                                        **({"seats": setup["seats"]} if "seats" in setup else {}),
                                        # the host's own switch, as on its options screen
                                        **({} if setup.get("collisions", True)
                                           else {"settings": {b"Collisions|": b"0"}})))
            if not dedi.state("hosting", 75):
                where_it_stands(dedi, a.out)
                raise SystemExit("the original server did not start")
        lose = getattr(a, "lose", 0.0)
        faults = link_faults(a)
        if "other_version" in setup:    # the games at that address claim another version
            faults["version"] = setup["other_version"]
        if "cut_one" in setup:          # [address, from, seconds]: nothing of theirs arrives
            address, begins, seconds = setup["cut_one"]
            faults["cut"] = (begins, seconds, address)
        if "rebind" in setup:           # that address's port as the server sees it, changed once
            faults["rebind"] = tuple(setup["rebind"])
        if a.link or a.tap or lose or faults or "record" in setup:   # through it go the players only
            link = a.port + 500
            links.append(slow_link.Link(
                link, a.port, *(a.link or (0, 0)), lose=lose / 100,
                seed=slow_link.SEEDS[getattr(a, "link_seed", 0)], **faults,
                record=path("wire.tsv") if a.tap or {"record", "rebind", "cut_one"} & setup.keys() else None).__enter__())
            os.environ["OPENBC_GAME_PORT"] = str(link)
        if "enter" in setup and a.server == "ours":
            # Nobody comes until so many whole rounds are over, then so long after.
            rounds, after = setup["enter"]
            until = time.time() + 900
            while open(path("server.log"), errors="replace").read() \
                    .count("Next round, ") < rounds:
                if time.time() > until:
                    raise SystemExit("the server's rounds did not go on")
                watch(0.2)
            watch(after)
        # "beta_first": the two come in the other order, and the first is then Beta.
        if setup.get("beta_first"):
            beta = join_beta()
            alpha = join_alpha()
        else:
            alpha = join_alpha()
            beta = join_beta() if "Beta" in scene["players"] else None
        watch(5)
        # A bot has no game to look into: it is no side.
        sides = {"alpha": alpha, **({"beta": beta} if beta and a.other == "client" else {})}
        if setup.get("crash_stack"):     # a fault's stack, which the game's report lacks
            for name, game in sides.items():
                if game.role != "dedi" and getattr(game, "process", None):
                    stock_crash.watch(game.process.pid, "stbc.exe", a.out, name)
        for name, game in sides.items() if setup.get("still") or setup.get("memory") else ():
            threading.Thread(target=look_when_still, args=(name, game, a.out, scene_over),
                             daemon=True).start()

        counted = False
        for at, rule in enumerate(scene["steps"]):
            what, seconds = rule["do"], rule["watch"]
            marks = {n: len(g.lines) for n, g in sides.items()}
            for g in games:
                g.doing(f"{a.scene}: {what}", server)
                g.window.update()
            words = what.split()
            step = {"what": what, "began": game_clock.now()}
            if words[0] == "restart":
                # Only the host has a button for it; to ours the first player is that.
                first = beta if setup.get("beta_first") else alpha
                answer = (first if a.server == "ours" else dedi).act("restart")
            elif "until the round is over" in what:
                began = game_clock.now()
                ended = lambda f, after=began: (f[2] == "state" and
                                                f[3] == "round over" and
                                                float(f[1]) > after)
                if words[0] == "fight":
                    over = fight(alpha, ended, began + 1200)
                else:
                    over = alpha.wait(ended, 90)
                print(f"after {game_clock.now() - began:.1f} s")
                answer = "over" if over else "never over"
            elif what == "until the round is on":   # the server starts it by itself
                began = game_clock.now()
                on = alpha.wait(lambda f, after=began: round_is_on(f, after), 120)
                print(f"after {game_clock.now() - began:.1f} s")
                answer = "on" if on else "never on"
            elif words[0] == "host" and words[1] == "boot":     # host boot NAME
                since = game_clock.now()
                asked = (host if a.server == "ours" else dedi).act(" ".join(words[1:]))
                booted = sides.pop(words[2].lower())
                out = alpha.wait(lambda f: f[2] == "players" and float(f[1]) > since and
                                 words[2] not in f[3], 60)
                watch(5)            # what the booted game says of it
                said = [" ".join(f[2:]) for f in list(booted.lines)
                        if f[2] in ("network", "told", "state") and float(f[1]) > since]
                step["gone after"] = round(float(out[1]) - since, 1) if out else None
                step["told"] = said
                print(f"{words[2]} out of the list after {step['gone after']} s, "
                      f"its game said {said}")
                booted.__exit__()
                left.append(booted.crashes())
                games.remove(booted)
                step["list after"] = out[3] if out else None
                answer = booted_answer(asked, step["list after"], said)
            elif words[0] == "host":        # for the host's pilot, or ours' lab orders
                if a.server != "ours":
                    answer = dedi.act(" ".join(words[1:]))
                else:
                    answer = host.act(" ".join(words[1:]))
                    if answer == "done":    # the pilot's word for it
                        answer = rule.get("answer", "done")
            elif words[0] == "join":
                name = words[1].lower()
                answer = "joined"
                if name == "gamma":
                    gamma = join_gamma()
                    if gamma:
                        sides["gamma"] = gamma
                    else:
                        answer = "not let in"
                        if rule.get("ours says") and a.server == "ours":
                            watch(1)        # for the server to have written it
                            with open(path("server.log"), encoding="utf-8",
                                      errors="replace") as f:
                                answer = refused_as(rule, answer, f.read(), a.server)
                elif name == "alpha":
                    alpha = sides["alpha"] = join_alpha()
                else:
                    # "cloaking" or "appearing": Alpha switches its cloak all the while
                    # the other joins, so that it comes during a fade, first on or first
                    # off, and is left as that word says.
                    fade = {"cloaking": 1, "appearing": 0}.get(words[-1])
                    with switching(alpha, "cloak", 6.0, fade) if fade is not None else \
                            contextlib.nullcontext([]) as switched:
                        beta = join_beta("choosing" in words, "pictured" in words)
                    if fade is not None:
                        step["switched"] = switched
                        if alpha.act(f"cloak {fade}") != "done":
                            answer = "not left so"
                    if a.other == "client":
                        sides["beta"] = beta
                marks[name] = 0
            elif words[0] == "snap":        # snap TAG COUNT SECONDS: every game's window,
                for game in sides.values():     # that many times, so far apart
                    game.window.bring_up()
                    game.window.minimize = False
                for n in range(int(words[2])):
                    for who, game in sides.items():
                        photograph(who, game, f"{words[1]}{n:02d}")
                    watch(float(words[3]))
                answer = "taken"
            elif words[0] == "picture":     # picture NAME MARK: of the warning's MARK
                # picture quiet SLOT: of the line about distant shots, which stands only
                # 5 seconds, so the windows come up before it is waited for
                quiet = words[1] == "quiet"
                said = (f"slot={words[2]} told: distant shots" if quiet
                        else f"warned ({words[2]})")
                if quiet:
                    for game in sides.values():
                        game.window.bring_up()
                        game.window.minimize = False
                until = game_clock.now() + 300
                while said not in open(path("server.log"), errors="replace").read() and \
                        game_clock.now() < until:
                    game_clock.sleep(0.5)
                if words[1] == "kill":      # a kill's line beside it
                    game_clock.sleep(1)
                    sides["beta"].act("selfdestruct", 3)
                for game in sides.values():     # a minimized window has no picture
                    game.window.bring_up()
                    game.window.minimize = False
                game_clock.sleep(0.3 if quiet else 3)
                for n in range(6 if quiet else 8):
                    game_clock.sleep(0.7 if quiet else 1.5)
                    for who, game in sides.items():
                        photograph(who, game, f"{words[1]}{n}")
                answer = "taken"
            elif words == ["server", "stop"]:    # it is told to quit, players and all
                if a.server == "ours":
                    end(programs[0])          # its owner's shutdown command
                else:
                    dedi.act("quit", 2)
                stopped_on_purpose = True
                answer = "stopping"
            elif words == ["server", "again"] and a.server == "ours":
                programs[0].kill()          # what it knew of the players goes with it
                programs[0].wait(20)
                start_server("2")
                programs[0] = programs.pop()
                game_clock.sleep(3)
                answer = "restarted"
            elif words[0] == "leave" and words[1] == "Beta" and a.other == "bot":
                answer = "left" if beta.quit() else "did not leave"
            elif words[0] == "drop" and words[1] == "Beta" and a.other == "bot":
                since = game_clock.now()
                beta.drop()
                out = alpha.wait(lambda f: f[2] == "players" and float(f[1]) > since and
                                 "Beta" not in f[3], 120)
                step["gone after"] = round(float(out[1]) - since, 1) if out else None
                print(f"Beta was out of the list after {step['gone after']} s")
                answer = "gone" if out else "never gone"
            elif words[0] == "leave":
                gone = sides.pop(words[1].lower())
                gone.act("quit", 3)         # killed, it would stay in the game a while
                try:
                    gone.process.wait(20)
                except subprocess.TimeoutExpired:
                    print(f"{words[1]} did not quit by itself")
                gone.__exit__()
                left.append(gone.crashes())
                games.remove(gone)
                answer = "left"
            elif words[0] == "stall":       # stall NAME SECONDS: its game stands still
                import stock_door           # it imports what imports us
                sides[words[1].lower()].order(ping=1)
                watch(3)
                stock_door.freeze(sides[words[1].lower()], float(words[2]), watch)
                step["woke"] = game_clock.now()     # the watch is after it
                answer = "stalled"
            elif words[0] == "kill":        # kill NAME: its game ends without a word
                gone = sides.pop(words[1].lower())
                gone.__exit__()
                left.append(gone.crashes())
                games.remove(gone)
                answer = "killed"
            elif words[0] == "return":      # return Beta [with Gamma] [choosing]: in again
                # choosing: they stay at the ship menu until "ship NAME N", so that two
                # whose games load at different speeds can take their ships together
                choosing = words[-1] == "choosing"
                state = "choosing" if choosing else "flying"
                menu = {"ship": 0} if choosing else {}
                again = start(client(a.lab, log_of("Beta"), copy="client2",
                                     **{**pilot("Beta"), **menu}), "127.0.0.2")
                since = game_clock.now()
                other = None
                if words[2:4] == ["with", "Gamma"]:     # both at once: needs --third
                    other = start(client(a.third, log_of("Gamma"), copy="client",
                                         **{**pilot("Gamma"), **menu}), "127.0.0.3")
                got = bool(again.state(state, patience))
                if got:
                    step["in after"] = round(game_clock.now() - since, 1)
                    in_now(again)
                    beta = sides["beta"] = again
                    marks["beta"] = 0
                step["heard"] = [f[2:4] for f in again.lines
                                 if f[2] in ("told", "network", "state")]
                print(f"Beta {'got in' if got else 'was not let in'}: {step['heard'][-4:]}")
                if not got:
                    again.__exit__()
                    left.append(again.crashes())
                    games.remove(again)
                answer = "got in" if got else "not let in"
                if other:
                    step["Gamma got in"] = bool(other.state(state, patience))
                    step["Gamma heard"] = [f[2:4] for f in other.lines
                                           if f[2] in ("told", "network", "state")]
                    print(f"Gamma {'got in' if step['Gamma got in'] else 'was not let in'}")
                    if step["Gamma got in"]:
                        in_now(other)
                        sides["gamma"] = other
                        marks["gamma"] = 0
                    else:
                        other.__exit__()
                        left.append(other.crashes())
                        games.remove(other)
            elif words[0] in ("drop", "close"):
                # drop: gone without a word, as on a dead line. close: its window is closed.
                gone = sides.pop(words[1].lower())
                since = game_clock.now()
                if words[0] == "close":
                    gone.window.close()
                    try:
                        gone.process.wait(20)
                    except subprocess.TimeoutExpired:
                        print(f"{words[1]} did not close")
                gone.__exit__()
                left.append(gone.crashes())
                games.remove(gone)
                out = alpha.wait(lambda f: f[2] == "players" and float(f[1]) > since and
                                 words[1] not in f[3], 120)
                step["gone after"] = round(float(out[1]) - since, 1) if out else None
                print(f"{words[1]} was out of the list after {step['gone after']} s")
                answer = "gone" if out else "never gone"
            elif words[0] == "crowd":       # crowd COUNT SECONDS [SHIP X,Y,Z [TEAM NAME FROM]]
                crowd(int(words[1]), int(words[2]), *(words[3:] or ["galaxy", "300,0,0"]))
                answer = "started"
            elif words == ["end", "captains"]:    # the server's own, from outside
                answer = end_captains(host.process.pid) if a.server == "ours" else "not ours"
            elif words[0] == "captains":    # captains COUNT SECONDS
                captains(int(words[1]), int(words[2]))
                answer = "started"
            elif words[0] == "query":
                step["reply"] = query(a.port)
                answer = "answered" if step["reply"] else "silent"
            elif words[0] == "order" and words[1] == "Beta" and a.other == "bot":
                done_ = beta.act(f"do {words[2]} {words[3] if words[3:] else 'nearest'}")
                answer = "ordered" if done_ == "done" else done_
            elif words[0] == "order":       # order NAME WHAT [TARGET]: as "do", for either
                sides[words[1].lower()].order(do=words[2], target=words[3].replace("_", " ")
                                              if words[3:] else "nearest")
                answer = "ordered"
            elif words[0] in ("ship", "team") and words[1] == "Beta" and a.other == "bot":
                answer = "not for a bot"   # it has no menu; the run is not valid
            elif words[0] == "ship":        # ship NAME N: what to take at the next menu
                sides[words[1].lower()].order(ship=int(words[2]))
                answer = "ordered"
            elif words[0] == "team":        # team NAME N: whose side at the next menu
                sides[words[1].lower()].order(team=int(words[2]))
                answer = "ordered"
            elif words[0] == "knock":       # knock NAME: try to come in, and go again
                name = words[1]
                game = start(client(a.lab, log_of(name), copy="client2", **pilot(name)),
                             "127.0.0.2")
                since = game_clock.now()
                step["got in"] = bool(game.state("flying", 30))
                step["heard"] = [f[2:4] for f in game.lines
                                 if f[2] in ("told", "network", "state")]
                game.act("quit", 3)
                try:
                    game.process.wait(20)
                except subprocess.TimeoutExpired:
                    pass
                game.__exit__()
                left.append(game.crashes())
                games.remove(game)
                print(f"{name} {'got in' if step['got in'] else 'was not let in'}")
                answer = "knocked"
            elif words[0] == "wait":
                answer = "waited"
            elif words[0] == "do":
                alpha.order(do=words[1], target=words[2].replace("_", " ")
                            if len(words) == 3 else "Beta")
                answer = "ordered"
                if len(words) > 3:
                    lost = lambda f, n=words[3], after=game_clock.now(): (
                        f[2] == "ship" and f[3] == n and f[14] == "1" and
                        float(f[1]) > after)
                    answer = "lost" if alpha.wait(lost, 150) else "never lost"
                    alpha.order(do="hold", target="Beta")   # the next ship is left alone
            elif words[0] == "later" and words[2] == "crowd":   # later SECONDS crowd ...
                pending.append((step, join_later(
                    float(words[1]) / game_clock.SPEED,
                    lambda w=words[3:]: crowd(int(w[0]), int(w[1]),
                                              *(w[2:] or ["galaxy", "300,0,0"])))))
                answer = "scheduled"
            elif words[0] == "later":       # later SECONDS [beta] WHAT: during a later step
                his = words[2] == "beta"
                pending.append((step, order_later(beta if his else alpha,
                    float(words[1]) / game_clock.SPEED, " ".join(words[3 if his else 2:]))))
                answer = "scheduled"
            elif words[0] == "when":    # when NAME listed [beta] WHAT: during a later step
                his = words[3] == "beta"
                pending.append((step, order_when(
                    beta if his else alpha, path("alpha.log"), words[1],
                    " ".join(words[4 if his else 3:]))))
                answer = "scheduled"
            elif words[0] == "gamma":
                answer = sides["gamma"].act(" ".join(words[1:]))
            elif words[0] == "beta":
                answer = beta.act(" ".join(words[1:]))
                if a.other == "bot" and answer == "done":   # the pilot's word for it
                    answer = rule.get("answer", "done")
            elif a.manual:
                if not counted:
                    count_down(what, READY, watch)
                print(f"  NOW\a  ({seconds} s)", flush=True)
                answer = "done"
            else:
                answer = alpha.act(what)
            if answer in ("no answer", "never over") and not os.path.exists(path("hang.txt")):
                where_it_stands(dedi if words[0] == "host" and a.server != "ours" else alpha, a.out)
            step["watched"] = game_clock.now()
            # The count to the next action is part of this one's time, so that each
            # action lasts as long as it does when nobody has to be asked.
            later = scene["steps"][at + 1]["do"] if at + 1 < len(scene["steps"]) else None
            counted = bool(a.manual) and later in ASK
            if counted:
                ready = int(min(READY, seconds))
                watch(seconds - ready)
                count_down(later, ready, watch)
            else:
                watch(seconds)
            step["answer"], step["ended"] = answer, game_clock.now()
            for n, g in sides.items():
                new = g.lines[marks[n]:]
                ships = {}
                for name in ("Alpha", "Beta"):
                    gear, ship = g.last("gear", name), g.last("ship", name)
                    if ship and len(ship) < SHIP_ROW:
                        ship = None         # cut off: none of it can be trusted
                    # A row stays the last one when no more come: how old it is, and
                    # whose ship it was, tell whether it says anything about now.
                    ships[name] = {"gear": gear[4] if gear else None,
                                   "hull": ship[12] if ship else None,
                                   "shields": ship[13] if ship else None,
                                   "at": stock_lab.numbers(ship[6:9]) if ship else None,
                                   "id": ship[4] if ship else None,
                                   "player": ship[5] if ship else None,
                                   "age": game_clock.now() - float(ship[1]) if ship else None,
                                   "dead": ship[14] if ship else None}
                scores, place = g.last("scores"), g.last("map")
                state, players = g.last("state"), g.last("players")
                step[n] = {"silent": game_clock.now() - float(g.lines[-1][1]) if g.lines else None,
                           "ships": ships, "scores": scores[3] if scores else None,
                           "state": state[3] if state else None,
                           "map": place[3] if place else None,
                           "players": players[3] if players else None,
                           "messages": [f[3:] for f in new if f[2] == "message"],
                           "errors": [f[3] for f in new if f[2] == "error"]}
                if step[n]["state"] == "round over" and (step[n]["silent"] or 0.0) > SILENCE:
                    step[n]["heard"] = heard(g)
            if setup.get("memory") and os.name == "nt":
                step["memory"] = memory_of(sides, a.out)
            done.append(step)
            print(f"{what}: {answer}")
        # a watched game that fell wrote no report: the debugger had the fault first
        crashes = games_crashed(left, games, sides, fell)
        print(f"{crashes} crash reports")
        # A report names where the game fell: kept with the run, the folder is used again.
        for n, g in enumerate(games):
            report = os.path.join(getattr(g, "folder", ""), "stbc.RPT")
            if g.crashes() and os.path.exists(report):
                shutil.copyfile(report, os.path.join(a.out, f"crash{n}.RPT"))
    finally:
        scene_over.set()
        # Before anything is closed: what stopped by itself. A run in which no game ever
        # reached the server says nothing about it.
        if any(g.last("network") for g in games if g.role != "dedi"):
            about["server stopped"] = not stopped_on_purpose and bool(
                programs and a.server == "ours" and programs[0].poll() is not None
                or any(g.role == "dedi" and g.process.poll() is not None for g in games))
            about["games crashed"] = games_crashed(left, games, sides, fell)
            about["games hung"] = silent(games)
            halted = stopped_games(about, a.out)
            if halted:      # said beside the crash count, which does not hold it
                print(f"STOPPED GAMES: {', '.join(halted)} (hang.txt): this run is not clean")
            look_at_silent(games, about["games hung"], a.out)
        # First the orders still to come: none may reach a game that is closing.
        stopped = tear_down(pending, games, programs, links)
        how = [p.how for p in programs if getattr(p, "how", None)]
        if how:             # its telemetry is whole only if it was "asked"
            about["server ended"] = how[0]
        with open(path("steps.json"), "w", encoding="utf-8") as f:
            json.dump(done, f, indent=1)
        for log, g in flown.items():        # what a game that closed wrote of it
            g.keep_reports(path(log + ".rpt"))
        gaps = {log: g.dropped for log, g in flown.items() if getattr(g, "dropped", 0)}
        if gaps:                    # by log: lines the pilot wrote and nobody read
            about["log lines lost"] = gaps
        failed = {log: g.reader_failed for log, g in flown.items()
                  if getattr(g, "reader_failed", None)}
        if failed:
            about["log reader failed"] = failed
        lost = {log: g.lost for log, g in flown.items() if g.lost}
        if lost:                    # by log: whose ship was at no place, and from when
            about["no number"] = lost
        # The pilot makes the original's host step over errors of its scripts.
        about["host_errors"] = [f[3] for g in games if g.role == "dedi"
                                for f in g.lines if f[2] == "error"]
        found = rates(a.out)        # a drawn run at speed 1 has its pace told too
        if about["no_draw"] or about["speed"] or found:
            ran = {n: g.ended - g.began for n, g in timed.items()}
            slow, unjudged, halts = pace(ran, found, float(about["no_draw"] or 64),
                                         game_clock.SPEED)
            for key, what in (("pictures", "middle"), ("slowest", "slowest")):
                about[key] = {n: r[what] for n, r in found.items()}
            about["halt ms"] = halts or {n: r["halt"] for n, r in found.items()}
        if about["speed"]:
            about["not judged"] = unjudged
            about["kept up"] = not slow and len(timed) > len(unjudged)
            why = outside_limit(about)
            about["within limit"] = why is None
            if why:
                print(f"OUTSIDE ITS LIMIT: {why}")
            if not about["kept up"]:
                print(f"TOO SLOW for speed {about['speed']}: {slow or 'no game could be judged'}")
        if stock_lab.STARTS:    # what repeats the run, see stock_lab.clock_start
            about["game start ms"] = stock_lab.STARTS
        with open(path("run.json"), "w", encoding="utf-8") as f:
            json.dump(about, f, indent=1)
        if stopped:
            raise stopped
    return about


# Grading. Three things have to be right, and each is judged by itself: the run is valid,
# what the scene is about happened, and the numbers are the original's.
MATCHED, DIFFERENT = "MATCHED", "DIFFERENT"
INCONCLUSIVE, NO_COMPARISON = "INCONCLUSIVE", "NO COMPARISON"
TO_CONFIRM = "TO BE CONFIRMED"
# Not settled, and no pass: a difference counts only against originals flown on the same
# machine, since the original itself comes out otherwise on some (a shield refill of 82 on
# one, 70 on others, 29 Dec).
ELSEWHERE = "NEEDS AN ORIGINAL FROM THE SAME MACHINE"


def flown_on(about):
    """The machine a run was flown on. Runs from before the farm name none: they were
    flown on this PC."""
    return about.get("machine") or "this-pc"


def on_same_machine(pool, judged, again, used=None):
    """What all the judges do with a difference: each machine's runs against its own
    originals. Sets that only name the same machines are not enough, as their mix alone
    then reads as a difference. pool: [(original, its run.json)] of every original there
    is; used: those of them the difference was found against, all of pool if not said;
    judged: [(run, its run.json)] of the runs that differed. again(originals, runs) judges
    one machine's and returns its result, None where they are too few to say. Returns None
    if the difference stands as found (one machine flew them all), else
    [(machine, again's result)] for every machine that flew a judged run."""
    machines = sorted({flown_on(a) for _, a in judged})
    if len(machines) == 1 and all(flown_on(a) == machines[0]
                                  for _, a in (pool if used is None else used)):
        return None
    return [(m, again([x for x, a in pool if flown_on(a) == m],
                      [x for x, a in judged if flown_on(a) == m])) for m in machines]


def by_machine(results, verdict_of, differs=None, matches=None):
    """(verdict, [(machine, result)] it rests on, machines with too few) of
    on_same_machine()'s list. One machine that differs is enough; else one with too few
    leaves it unsettled, so that splitting the runs never passes them."""
    differs, matches = differs or DIFFERENT, matches or MATCHED
    found = [(m, r) for m, r in results if r is not None and verdict_of(r) == differs]
    if found:
        return differs, found, []
    lacking = [m for m, r in results if r is None]
    if lacking:
        return ELSEWHERE, [], lacking
    other = [(m, r) for m, r in results if verdict_of(r) != matches]
    if other:
        return verdict_of(other[0][1]), other, []
    return matches, results, []
SCORES = ("kills", "deaths", "points", "teams", "team kills", "team points")
def map_name(number):
    """What a game calls the map of that number: the last two are the campaign's."""
    return {8: "Albirea3", 9: "Poseidon2"}.get(number, f"Multi{number}")


SCREENS = ("alpha", "beta")
ORIGINALS = 3       # runs of the original it takes to know what it does alike every time
SILENCE = 10.0      # seconds; a pilot writes about every ship once a second
# A ship's row is older than this only when no more come: in the recordings up to
# 27 December 2026 the rows of a live ship were never 3 s apart.
FRESH = 5.0
RECORDS = 3         # what run.json and steps.json hold; 2: the age and owner of each row;
AGES = 2            # 3: the clients' scripts too, and nothing of NEEDED may be missing
# What has to be the same in the runs held against each other: what was flown, with what
# and against which original. NEEDED of it has to be there as well, or two runs that lack
# the same thing would agree. MAY_DIFFER is named with the verdict. The rest of run.json
# does not matter here; the original's random seed is not known at all. "game start ms": whether
# the games' clocks began at values drawn apart or all at the helper's one: with them apart
# a shield just switched off stops nothing, on the original too (29 Dec, repairs 5).
# "tractor announced": a game may keep its tractor beam to itself (original-defects.md),
# and then nobody else's copy tows, on either server.
ALIKE_RUNS = ("scene", "pilot", "helper", "client_scripts", "other", "reference_build",
              "client_build", "link", "speed", "menus", "capture", "mod", "game start ms",
              "tractor announced")
NEEDED = ("scene", "pilot", "helper", "client_scripts", "reference_build", "client_build")
MAY_DIFFER = ("locale", "minimized")
FIELDS = ("gear", "hull", "shields", "at", "id", "dead")


def starts_drawn(about):
    """Whether any game of the run began its clock elsewhere than at the helper's own
    60000 (stock_lab.clock_start). 60000 named on purpose is that value all the same."""
    at = about.get("game start ms") or []
    if isinstance(at, dict):
        at = [value for each in at.values() for value in each]
    return any(value != 60000 for value in at)


def said(run, key):
    """What a run says of one of ALIKE_RUNS or MAY_DIFFER, as it is held against others.
    A link that only taps the packets, [0, 0], adds what no link adds."""
    value = run.get(key)
    if key == "game start ms":      # each run draws its own values
        return "drawn apart" if starts_drawn(run) else "None"
    return str(None if key == "link" and value == [0, 0] else value)
SHIP_ROW = 16       # the columns of a pilot's row about a ship
# How far the same ship may be from where an original had it: at rest, and under way
# (see together). The original's own runs of a scene put a ship at rest in one place.
AT_REST, UNDER_WAY, A_SECOND = 3.0, 7.3, 7.0


def health(s):
    """Every ship's hull and shields on a screen, in percent."""
    out = {}
    for name, ship in s["ships"].items():
        hull = {"*": "100", "-": None}.get(ship["hull"], ship["hull"])
        if hull is not None:
            out[f"{name}'s hull"] = float(hull)
        for i, x in enumerate((ship["shields"] or "").split(",")):
            if x:
                out[f"{name}'s shield {i}"] = float(x)
    return out


def tally(s):
    """The score list on a screen: for each of SCORES, {number of player or team: value}."""
    return {name: {int(n): int(v) for n, _, v in (x.partition(":") for x in part.split(","))}
            if part else {}
            for name, part in zip(SCORES, (s["scores"] or "").split(" "))}


def number(s, name):
    """A player's number, None if the player is not in the game."""
    for player in (s["players"] or "").split(","):
        n, _, who = player.partition(":")
        if who == name:
            return int(n)
    return None


def booted_answer(asked, players, said):
    """Did the right player leave? The host's order was taken, the one who stays is still
    listed without the other, and the other's own game was told it was put out."""
    right = (asked == "done" and players is not None and "Alpha" in players
             and any("boot reason 4" in line for line in said))
    return "booted" if right else "not booted"


# What the runner answers for somebody coming who may be turned away. Either is what
# happened, not an order gone wrong; where the servers differ in it, that is a difference.
ADMISSION = {"got in", "joined", "not let in"}


def turned_away(rule, step):
    """Did somebody ask to come in at this step, and was not let in?"""
    return step.get("answer") == "not let in" and rule["do"].split()[0] in ("return", "join")


def refused_as(rule, answer, said, server):
    """The runner's answer for somebody turned away, where the step says by which rule of
    ours ("ours says", a line of its log): a refusal for another reason is no proof."""
    if server == "ours" and answer == "not let in" and rule.get("ours says", "") not in said:
        return "not let in, for another reason"
    return answer


def round_is_on(row, after):
    """Does this row of a pilot say it flies in a round begun after that time? A client
    back at the menus says "no game" or "joining", which is no round."""
    return row[2] == "state" and row[3] == "flying" and float(row[1]) > after


def present(scene, everyone=False, steps=None):
    """The players who are in the game at each step of a scene: those the grader reads,
    or everyone who has a game."""
    there = set(scene["players"])
    for i, rule in enumerate(scene["steps"]):
        words = rule["do"].split()
        if steps and i < len(steps) and turned_away(rule, steps[i]):
            pass                    # asked in that run, and was not let in
        elif words[0] in ("join", "return"):
            there.add(words[1])
        elif words[0] in ("leave", "drop", "close", "kill"):
            there.discard(words[1])
        elif words[:2] == ["host", "boot"]:
            there.discard(words[2])
        yield frozenset(there & ({"Alpha", "Beta", "Gamma"} if everyone
                                 else {"Alpha", "Beta"}))


def compared(scene, runs, everyone=False):
    """Who every one of these runs had at each step: what they can be compared by. That
    one let somebody in and another did not is told on its own, see grade()."""
    each = [list(present(scene, everyone, steps)) for steps in runs]
    return [frozenset.intersection(*at) for at in zip(*each)]


def only(steps, there):
    """A run without the screens of who was not in every run it is compared with."""
    return [{key: value for key, value in step.items()
             if key not in SCREENS or key.capitalize() in here}
            for step, here in zip(steps, there)]


def sound(steps, scene):
    """A copy of a run without what does not say anything about the step it is recorded
    at: the row of a ship that stopped coming, or that was another player's."""
    steps = json.loads(json.dumps(steps))
    for step, there in zip(steps, present(scene, steps=steps)):
        for side in SCREENS:
            s = step.get(side)
            if not s:
                continue
            for name in ("Alpha", "Beta"):
                ship = s["ships"].setdefault(name, {})
                for key in FIELDS:
                    ship.setdefault(key, None)
                if name not in there:
                    continue        # what is left of a player who left stays as seen
                old = (ship.get("age") or 0.0) > FRESH and ship["dead"] != "1"
                other = (ship.get("player") is not None and number(s, name) is not None
                         and int(ship["player"]) != number(s, name))
                if old or other:
                    ship.update(dict.fromkeys(FIELDS))
                    ship.pop("systems", None)
    return steps


def starbase_places(folder):
    """[(seconds, place)] of the Starbase as Alpha's game wrote it down, one entry each
    time it was somewhere else: a new round has a new one."""
    out = []
    try:
        with open(os.path.join(folder, "alpha.tsv"), encoding="utf-8", errors="replace") as f:
            for line in f:
                row = line.split("\t")
                if len(row) > 8 and row[2] == "ship" and row[4] == "Starbase":
                    at = [float(x) for x in row[6:9]]
                    if not out or apart(at, out[-1][1]) > 0.1:
                        out.append((int(row[0]) / 1000, at))
    except (OSError, ValueError):
        pass
    return out


def from_starbase(steps, scene, folder):
    """A scene may put a ship beside the Starbase, which is somewhere else in every launch
    of either server. That ship's place is then told from the Starbase, until it is another
    ship or is put elsewhere, so that runs can be held against each other. In the step that
    puts it there the other screen still shows it on its way, and nothing compares its
    place there. Where the Starbase was is read from the run's own record, never from
    where the ship went: without that the place is unknown. steps is changed and returned;
    a scene that puts nothing beside a Starbase is not touched."""
    places, placed = None, {}           # who was put beside it -> the id of that ship
    for step, rule in zip(steps, scene["steps"]):
        words = rule["do"].split()
        who = "Alpha"
        if words[0] in ("beta", "gamma"):
            who, words = words[0].title(), words[1:]
        placing = words[:2] == ["beside", "Starbase"]
        if placing and who in ("Alpha", "Beta"):
            own = step.get(who.lower()) or step.get("alpha")
            placed[who] = own["ships"][who]["id"]
            places = starbase_places(folder) if places is None else places
        elif words[:1] in (["place"], ["beside"]):
            placed.pop(who, None)
        if not placed:
            continue
        base = None
        for at, where in places:
            if at <= step.get("ended", at) or base is None:
                base = where
        for name, ident in list(placed.items()):
            for side in SCREENS:
                ship = (step.get(side) or {}).get("ships", {}).get(name)
                if not ship or ship.get("id") not in (None, ident):
                    if ship and side == name.lower():
                        del placed[name]            # its own game has a new one
                        break
                    continue
                if ship["at"]:
                    if not base:
                        ship["no Starbase"] = True      # its place cannot be told
                    ship["at"] = base and [round(a - b, 3) for a, b in zip(ship["at"], base)]
                if placing and name == who and side != who.lower():
                    ship["on its way"] = True
    return steps


def needed(event, side):
    """Of which ship, and what of it, has to be known on a screen to say whether an event
    happened: (name, field), and whether also at the step before."""
    name, _, what = event.partition(" ")
    words = what.split()
    if name == "round" or what in ("here", "gone") or words[0] in (
            "hears", "misses", "kills", "deaths", "points"):
        return []
    if what == "alive":
        return [(name, "dead", False)]
    if what == "new ship":
        return [(name, "id", True), (name, "dead", False)]
    if words[0] in ("hull", "shield"):
        return [(name, "hull" if words[0] == "hull" else "shields", True)]
    if side != name.lower():        # only a player's own screen says what they set
        return []
    return [(name, "at", True) if what == "moves" else (name, "gear", False)]


SHIP_LOOKS = ("gear", "hurt", "lost", "place", "beam")  # what of a look is read off a ship


def round_over(runs, i, side):
    """Is the round over on this screen after this step, in every run?"""
    return all((run[i].get(side) or {}).get("state") == "round over" for run in runs)


def missing(rules, there, runs, i):
    """What a step needs and a run does not have: {(side, name, field): run numbers}."""
    out = {}
    look = rules[i]["look"].split()
    for side in [x for x in SCREENS if runs[0][i].get(x)]:
        if round_over(runs, i, side):
            continue
        want = [(name, field, False) for name in there[i] for field, needs in
                (("at", True), ("gear", "gear" in look or "beam" in look),
                 ("hull", "hurt" in look),
                 ("shields", "hurt" in look), ("dead", "lost" in look)) if needs]
        want += [w for event in rules[i]["events"] for w in needed(event, side)
                 if w[0] in there[i]]
        for name, field, before in want:
            for j in [i] + ([i - 1] if before and i and name in there[i - 1] else []):
                for n, run in enumerate(runs):
                    if run[j][side]["ships"][name][field] in (None, "", "-"):
                        out.setdefault((side, name, field), set()).add(n)
    return out


def about_field(key):
    """The ship and field that a compared value is made from, None if from no ship."""
    name, found, what = key.partition("'s ")
    if not found:
        return None
    if key.endswith(SAME_PLACE):
        return name, "at"
    if "shield" in what:
        return name, "shields"
    if what.startswith("system "):
        return name, "systems"
    return name, "hull" if what == "hull" else "gear"


def known_of(values, side, lacking):
    """These values without the ones made from something a run does not have."""
    gone = {(name, field) for s, name, field in lacking
            if s == side or field == "at"}      # a place is compared across the screens
    return {k: v for k, v in values.items() if about_field(k) not in gone and not (
        k == "ships there" and any(field == "dead" for _, field in gone))}


def apart(p, q):
    return sum((a - b) ** 2 for a, b in zip(p, q)) ** 0.5


def run_has_it_on_its_way(steps, side, name):
    """Whether this screen still shows the ship flying to where the step put it."""
    return any(step[side]["ships"][name].get("on its way") for step in steps)


def paths(runs, i, side, name):
    """Whether our ship is where the original's runs had it: None, or what is wrong and
    whether that is certain. Both screens agreeing with each other does not show that."""
    *known, ours = [run[i][side] for run in runs]
    at = ours["ships"][name]["at"]
    spread = max(apart(a["ships"][name]["at"], b["ships"][name]["at"])
                 for a in known for b in known)
    far = []
    for run, s in zip(runs, known):
        there = s["ships"][name]["at"]
        then = run[i - 1][side]["ships"][name]["at"] if i and run[i - 1].get(side) else None
        room = AT_REST
        if then and apart(then, there) > 0.5:
            room = UNDER_WAY + A_SECOND * abs((s.get("silent") or 0.0) -
                                              (ours.get("silent") or 0.0))
        off = apart(at, there)
        if off <= room:
            return None
        far.append((off, off > spread + room, there))
    off, _, there = min(far)
    axis = max(range(3), key=lambda k: abs(at[k] - there[k]))
    way = ("+" if at[axis] > there[axis] else "-") + "xyz"[axis]
    return (f"{side} sees {name}'s path {off:.0f} from the original's, towards {way}: {at}",
            all(sure for _, sure, _ in far))


def from_own(run, i, side, name):
    """How far this screen has another player's ship from where that ship's own game has
    it, and whether that is more than the room a path has. None if that cannot be told."""
    own = name.lower()
    here, there = run[i].get(side), run[i].get(own)
    if side == own or not here or not there:
        return None
    at, true = here["ships"][name]["at"], there["ships"][name]["at"]
    if not at or not true:
        return None
    then = run[i - 1][own]["ships"][name]["at"] if i and run[i - 1].get(own) else None
    room = AT_REST
    if then and apart(then, true) > 0.5:
        room = UNDER_WAY + A_SECOND * abs((here.get("silent") or 0.0) -
                                          (there.get("silent") or 0.0))
    off = apart(at, true)
    return off, off > room


def by_own_game(runs, i, side, name):
    """DIFF-48: after a restart the original can fly another player's ship off although it
    stands still in its own game. Where every one of the original's runs has it off, ours is
    held to that ship's own game instead: (what is wrong or None,). None if the rule does
    not apply here."""
    seen_by = [from_own(run, i, side, name) for run in runs[:-1]]
    if not seen_by or not all(x and x[1] for x in seen_by):
        return None
    ours = from_own(runs[-1], i, side, name)
    if not ours:
        return None
    off, wrong = ours
    at = runs[-1][i][side]["ships"][name]["at"]
    if not wrong:
        return (None,)
    true = runs[-1][i][name.lower()]["ships"][name]["at"]
    axis = max(range(3), key=lambda k: abs(at[k] - true[k]))
    way = ("+" if at[axis] > true[axis] else "-") + "xyz"[axis]
    return (f"{side} sees {name}'s path {off:.0f} from its own game's (DIFF-48), "
            f"towards {way}: {at}",)


def happened(event, before, s, side):
    """Whether something a scene is about shows on a screen. Before is what the same screen
    showed after the step before, None if nothing."""
    name, _, what = event.partition(" ")
    if name == "round":
        return (s["state"] == "round over") == (what == "over")
    if what in ("here", "gone"):
        return (number(s, name) is not None) == (what == "here")
    own, words = side == name.lower(), what.split()
    ship = s["ships"].get(name)     # a third player's ship is not read, only its score
    old = before["ships"].get(name) if before else None
    if words[0] in ("hears", "misses"):
        return not own or (words[1] in [m[0] for m in s["messages"]]) == (words[0] == "hears")
    if what == "alive":
        return ship["dead"] == "0"
    if what == "new ship":
        return bool(old) and ship["dead"] == "0" and ship["id"] != old["id"]
    if what == "moves":
        return not own or bool(old and old["at"] and ship["at"]) and ship["at"] != old["at"]
    if words[0] in ("hull", "shield"):
        key = f"{name}'s " + " ".join(words[:-1])
        now, then = health(s).get(key), health(before).get(key) if before else 100.0
        return None not in (now, then) and (now < then) == (words[-1] == "falls")
    if words[0] in ("kills", "deaths", "points"):
        n = number(s, name)
        change = tally(s).get(words[0], {}).get(n, 0) - (
            tally(before).get(words[0], {}).get(n, 0) if before else 0)
        return n is not None and (change > 0 if words[1] == "rise" else change < 0
                                  if words[1] == "fall" else change == int(words[1]))
    key, _, value = what.partition("=")
    gear = dict(w.split("=", 1) for w in (ship["gear"] or "").split())
    if key.startswith("power["):
        return not own or gear.get("power", "").split(",")[int(key[6:-1]):][:1] == [value]
    if key not in ("target", "phasers", "ammo", "alert", "cloak", "tractor"):
        raise ValueError(f"unknown event {event!r}")
    return not own or gear.get(key) == value


def announced(steps, kind):
    """Whether the others were told that the system went off, None if that is not known."""
    for step in steps:
        if step["what"] == kind["do"]:
            gear = step[kind["screen"]]["ships"][kind["of"]]["gear"]
            if not gear:
                return None
            power = dict(w.split("=", 1) for w in gear.split())["power"].split(",")
            return power[kind["power"]].startswith("-")
    return None


def together(step, before, name):
    """Whether both screens have a ship at the same place. They write their rows at other
    times, up to a second apart, in which a ship that flies gets on."""
    own, other = (step[x]["ships"][name]["at"] for x in SCREENS)
    room = 3.0
    then = (before or {}).get("alpha")
    if then and then["ships"].get(name, {}).get("at") not in (None, own):
        # A ship under way is shown up to 0.96 s late on either server (runs y and z),
        # which is 7.3 for a Vor'cha. With 5 the original differed from itself (k1).
        room = 7.3 + 7.0 * abs((step["alpha"].get("silent") or 0.0) -
                               (step["beta"].get("silent") or 0.0))
    return sum((p - q) ** 2 for p, q in zip(own, other)) ** 0.5 < room


def seen(step, side, look, before=None):
    """What a screen showed after a step that is either the same or not."""
    s, look = step[side], look.split()
    out = {}
    if "gear" in look:
        for name, ship in s["ships"].items():
            for word in (ship["gear"] or "").split():
                key, _, value = word.partition("=")
                if key == "power" and name.lower() != side:
                    value = ",".join(p if i == ANNOUNCED.get(name) or p == "-" else
                                     p.lstrip("-") for i, p in enumerate(value.split(",")))
                out[f"{name}'s {key}"] = value
    if "beam" in look:          # the tractor beam alone, without the rest of the gear
        for name, ship in s["ships"].items():
            for word in (ship["gear"] or "").split():
                if word.startswith("tractor="):
                    out[f"{name}'s tractor"] = word[len("tractor="):]
    if "scores" in look:
        for name, values in tally(s).items():
            # Who is on the list. What the points are is measured.
            out[name] = sorted(values) if "points" in name else values
    if "round" in look:
        out["round"] = "over" if s["state"] == "round over" else "on"
    if "players" in look:
        out["players"] = sorted(s["players"].split(","))
    if "messages" in look:
        out["messages"] = [m for m in s["messages"] if int(m[0]) >= 44]
    if "lost" in look:
        out["ships there"] = {n: x["dead"] for n, x in s["ships"].items()}
    if "place" in look and side == "beta":
        for name, ship in s["ships"].items():
            own = step["alpha"]["ships"][name]
            if ship["at"] and own["at"]:
                out[f"{name}{SAME_PLACE}"] = together(step, before, name)
    if "hurt" in look:
        for name in s["ships"]:
            out[f"{name}'s fallen shields"] = [
                k for k, x in health(s).items() if k.startswith(f"{name}'s shield") and x < 98]
    return out


SAME_PLACE = "'s place, same on both screens"


def measured(step, side, look):
    """What a screen showed that is measured: {what: (kind, value, value if untouched)}."""
    out = {}
    if "hurt" in look.split():
        for key, value in health(step[side]).items():
            out[key] = ("hull" if key.endswith("hull") else "shield", value, 100.0)
    if "hurt" in look.split():
        for name, ship in step[side]["ships"].items():
            for i, value in enumerate(ship.get("systems") or ()):
                out[f"{name}'s system {i}"] = ("system", value, 100.0)
    if "scores" in look.split():
        for name, values in tally(step[side]).items():
            if "points" in name:
                out.update({f"{name} of {n}": ("points", v, 0) for n, v in values.items()})
    return out


def under_fire(steps, players):
    """The ships somebody is firing phasers at as one of these runs reads a step: their
    hull, shields and systems are still changing, so a reading of them says when it was
    taken, not what the fire did. Only a ship's own screen names its target; a ship that
    fires at nobody named may hit any other one."""
    out = set()
    for step in steps:
        firing, target = set(), {}
        for side in [x for x in SCREENS if step.get(x)]:
            for name, ship in step[side]["ships"].items():
                for word in (ship.get("gear") or "").split():
                    key, _, value = word.partition("=")
                    if key == "phasers" and value.endswith("/1"):
                        firing.add(name)
                    elif key == "target":
                        target[name] = value
        for name in firing:
            out |= {target[name]} if name in target else set(players) - {name}
    return out


def life(run, i, side, name):
    """Which life of a ship a screen shows at a step: how many ships of that name it has
    had, and whether this one is dead. None if the ship is not there."""
    seen_ids = []
    for step in run[:i + 1]:
        ship = ((step.get(side) or {}).get("ships") or {}).get(name)
        # a row cleared as stale has no id: that is no other ship
        if ship and ship.get("id") is not None and ship.get("id") not in seen_ids:
            seen_ids.append(ship.get("id"))
    ship = run[i][side]["ships"].get(name)
    return (len(seen_ids), ship.get("dead")) if ship else None


def of_ship(key):
    """The ship a reading is of, None for one that is not a ship's condition."""
    name, mark, what = key.partition("'s ")
    return name if mark and what.split()[0] in ("hull", "shield", "system", "fallen") else None


def another_fight(values, fired_at):
    """The ships of which the first run of the original has a part or the hull hurt and ours
    has not, or the other way round, where another run of the original went ours' way: the
    original does both, so this pair's two runs had different fights and say nothing of
    each other. Where no run of the original goes ours' way it stays a difference."""
    out = set()
    for key, (kind, value, _) in values[-1].items():
        name = of_ship(key)
        if not name or name in fired_at or kind not in ("hull", "system") or key not in values[0]:
            continue
        hurt = value < 100
        if (values[0][key][1] < 100) != hurt \
                and any(key in v and (v[key][1] < 100) == hurt for v in values[1:-1]):
            out.add(name)
    return out


def near(value, original, untouched, tolerance):
    """Whether a measured value is the original's. The tolerance never takes in half of what
    happened, so a hit that is missing always shows."""
    return abs(value - original) <= min(tolerance, abs(original - untouched) / 2)


def order_later(game, seconds, what):
    """Order an action after so many seconds, beside the steps that follow. The timer and
    the list its failure lands in, and whom and what it was, for settle_later()."""
    errors, due, given = [], threading.Event(), []

    def give():
        due.set()
        try:
            given.append(game.give(what))
        except Exception as e:          # it would end the timer's thread and no more
            errors.append(str(e) or type(e).__name__)

    timer = threading.Timer(seconds, give)
    timer.daemon = True
    timer.start()
    return timer, due, errors, (game, what, given)


def join_later(seconds, join):
    """Bots that come in after so many seconds, beside the steps that follow, as while a
    game stands still. No pilot answers it; order_later()'s shape, for settle_later()."""
    errors, due = [], threading.Event()

    def give():
        due.set()
        try:
            join()
        except Exception as e:          # it would end the timer's thread and no more
            errors.append(str(e) or type(e).__name__)

    timer = threading.Timer(seconds, give)
    timer.daemon = True
    timer.start()
    return timer, due, errors, (None, "join", [])


def listed(log, name):
    """The time a screen's log first has NAME in its list of players, None if never."""
    try:
        with open(log, encoding="utf-8", errors="replace") as f:
            for line in f:
                row = line.rstrip("\n").split("\t")
                if len(row) > 3 and row[2] == "players" and \
                        name in [p.partition(":")[2] for p in row[3].split(",")]:
                    return float(row[1])
    except (OSError, ValueError):
        pass
    return None


def order_when(game, log, name, what, patience=600.0):
    """Order an action as soon as LOG lists the player NAME, beside the step that brings
    them: a slow join moves the order with it. Returns what order_later returns."""
    errors, due, given = [], threading.Event(), []

    class Watch(threading.Thread):
        stop = threading.Event()

        def run(self):
            end = time.monotonic() + patience
            while listed(log, name) is None:
                if self.stop.wait(0.1) or time.monotonic() > end:
                    return
            due.set()
            try:
                given.append(game.give(what))
            except Exception as e:      # it would end the thread and no more
                errors.append(str(e) or type(e).__name__)

        def cancel(self):
            self.stop.set()

    thread = Watch(daemon=True)
    thread.start()
    return thread, due, errors, (game, what, given)


def screen_rows(folder, who):
    """The rows of one game's log, split."""
    with open(os.path.join(folder, f"{who}.log"), encoding="utf-8", errors="replace") as f:
        return [line.rstrip("\n").split("\t") for line in f]


def join_missed(folder, scene):
    """For a scene about joining while ships explode, setup "dies_as_joins": {"ships",
    "before", "after"}: None, or why this run did not meet the moment. Each of the ships
    has to be read dead, on Alpha's screen, no more than "before" seconds before the
    newcomer is listed there and no more than "after" seconds after the newcomer's own
    game first has its ship."""
    rule = scene.get("setup", {}).get("dies_as_joins")
    if not rule:
        return None
    try:
        alpha, gamma = screen_rows(folder, "alpha"), screen_rows(folder, "gamma")
    except OSError as error:
        return f"a log is missing: {error}"
    on_list = listed(os.path.join(folder, "alpha.log"), "Gamma")
    in_ship = next((float(r[1]) for r in gamma
                    if len(r) > 14 and r[2] == "ship" and r[3] == "Gamma"), None)
    if on_list is None or in_ship is None:
        return "the newcomer did not get in"
    for name in rule["ships"]:
        died = next((float(r[1]) for r in alpha
                     if len(r) > 14 and r[2] == "ship" and r[3] == name and r[14] == "1"), None)
        if died is None:
            return f"{name}'s ship did not die"
        if not on_list - rule["before"] <= died <= in_ship + rule["after"]:
            return (f"{name} died {died - on_list:+.1f} s from the newcomer being listed, "
                    "outside the join")
    return None


def newcomer(steps, folder):
    """What the newcomer's own screen showed, for such a scene: the scores and players at
    the end, whose wrecks it saw, and the most ships it had under one name at once."""
    end = steps[-1].get("gamma") or {}
    wrecks, alive, most = set(), {}, {}
    for r in screen_rows(folder, "gamma"):
        if len(r) > 14 and r[2] == "ship":
            if r[14] == "1":
                wrecks.add(r[3])
                alive.get(r[3], set()).discard(r[4])
            else:
                alive.setdefault(r[3], set()).add(r[4])
                most[r[3]] = max(most.get(r[3], 0), len(alive[r[3]]))
    return {"scores": end.get("scores"), "players": end.get("players"),
            "wrecks seen": ",".join(sorted(wrecks)) or "none",
            "ships under one name": max(most.values(), default=0)}


def newcomer_differs(runs, folders, scene):
    """Where our newcomer's screen shows what no run of the original's showed: the last of
    runs and folders is ours. Empty for a scene without "dies_as_joins"."""
    if not scene.get("setup", {}).get("dies_as_joins"):
        return []
    *theirs, ours = [newcomer(steps, folder) for steps, folder in zip(runs, folders)]
    return [f"{key}: original {' or '.join(sorted({str(t[key]) for t in theirs}))}"
            f" | ours {value}"
            for key, value in ours.items() if value not in [t[key] for t in theirs]]


def answer_to(number, what):
    """A reader of a pilot's lines, one after another: gives what it said of order NUMBER
    at the line that says it, else None. The pilot reads its orders once a second, so a
    following order may have replaced this one unread: only its own "orders" line shows
    that it was read, and the answer follows."""
    read = False

    def see(f):
        nonlocal read
        if f[2] == "orders" and f"'act': '{number} {what}'" in f[3]:
            read = True
        elif read and f[2] == "act" and f[3] == what:
            return f[4]
        return None

    return see


def answered(game, number, what, seconds=8):
    """The pilot's answer to an order, waited for a while; None if it never read it or said
    nothing. Every line is read once."""
    see, said, had = answer_to(number, what), [], len(game.lines)

    def heard(f):
        said.append(see(f))
        return said[-1] is not None

    if not any(heard(f) for f in game.lines[:had]):
        passed = [had]              # wait() begins at the first line again

        def new(f):
            if passed[0]:
                passed[0] -= 1
                return False
            return heard(f)

        game.wait(new, seconds)
    return said[-1] if said else None


def settle_later(pending):
    """At the end of a scene: a step whose delayed order failed, was not yet due, or was
    never answered as done by the pilot, says so instead of "scheduled", which makes the
    run one that cannot be graded."""
    for step, (timer, due, errors, (game, what, given)) in pending:
        if not due.is_set():
            timer.cancel()
            errors.append("the scene ended before it was due")
        timer.join()
        if not errors and game is not None:
            said = answered(game, given[0], what)
            if said != "done":
                errors.append("the pilot never answered it" if said is None
                              else f"the pilot said {said}")
        if errors:
            step["answer"] = f"failed: {errors[0]}"
            print(f"{step['what']}: {step['answer']}")


def invalid(steps, scene, bot=False):
    """Why a run cannot be graded, None if it can."""
    rules = scene["steps"]
    for i, rule in enumerate(rules):
        if i >= len(steps) or steps[i]["what"] != rule["do"]:
            return f"step {i + 1} of {len(rules)} is not '{rule['do']}'"
    if len(steps) != len(rules):
        return f"{len(steps)} steps instead of {len(rules)}"
    for step, rule, there in zip(steps, rules, present(scene, steps=steps)):
        what = rule["do"]
        for side in SCREENS:
            s = step.get(side)
            if bool(s) != (side.capitalize() in there and not (bot and side == "beta")):
                return f"{side} was {'' if s else 'not '}there at '{what}'"
            if not s:
                continue
            if s["errors"]:
                return f"{side}'s pilot failed at '{what}': {s['errors'][0]}"
            # What is known of it then is old. Older runs only show the former.
            # A finished round has nothing new to say: then the pilot was asked whether
            # it still takes orders (see heard), and only its yes forgives the silence.
            quiet = s["state"] == "round over" and s.get("heard") is True
            if s["state"] is None or (not quiet and (s.get("silent") or 0.0) > SILENCE):
                return f"{side} wrote nothing at '{what}'"
            if not s.get("map") or not s["players"] or s["scores"] is None:
                return f"{side} has no map, players or scores at '{what}'"
        # That nobody died or won is a result, not a failed order.
        if step["answer"] != rule["answer"] and not step["answer"].startswith("never") \
                and not turned_away(rule, step):
            return f"the order '{what}' was not carried out: {step['answer']}"
    # A game under another name is nobody to any reading.
    for name in sorted({n for there in present(scene, steps=steps) for n in there}):
        screens = [x for x in SCREENS if x != name.lower() and any(s.get(x) for s in steps)] \
            or [name.lower()]
        lists = [s[x]["players"] for s in steps for x in screens if s.get(x)]
        if lists and not any(p.partition(":")[2] == name for l in lists for p in l.split(",")):
            return f"{name} never appears in a player list under that name"
    return None


def tractor_announced(folder):
    """For each ship that held a tractor beam on its own screen, whether any other copy
    of the game showed it too: "Alpha no, Beta yes". None if no beam was held, or if the
    run has no other copy's log to say so."""
    held, told, copies = set(), set(), set()
    for log in glob.glob(os.path.join(glob.escape(folder), "*.log")):
        who = os.path.splitext(os.path.basename(log))[0]
        with open(log, encoding="utf-8", errors="replace") as f:
            for line in f:
                row = line.rstrip("\n").split("\t")
                if len(row) < 5 or row[2] != "gear":
                    continue
                copies.add(who)
                if any(w.startswith("tractor=") and w.endswith("/1") for w in row[4].split()):
                    (held if row[3].lower() == who else told).add(row[3])
    if not held or len(copies) < 2:
        return None
    return ", ".join(f"{s} {'yes' if s in told else 'no'}" for s in sorted(held))


def load(folder):
    """The steps of a run, and what else is known about it."""
    out = []
    for name, nothing in (("steps.json", []), ("run.json", {})):
        path, text = os.path.join(folder, name), ""
        if os.path.exists(path):
            with open(path, encoding="utf-8") as f:
                text = f.read()
        out.append(json.loads(text) if text.strip() else nothing)
    if out[1]:              # read from the logs, so that older runs say it as well
        announced = tractor_announced(folder)
        if announced is not None:
            out[1]["tractor announced"] = announced
    return out


def with_systems(steps, folder):
    """The steps with each ship's systems as each screen had them when the step was read,
    from the pilot's rows of once a second: steps.json leaves them out."""
    views = world_check.views_of(folder)
    for step in steps:
        if step.get("ended") is None:       # an older recording: no telling which row
            continue
        for side in [x for x in SCREENS if step.get(x)]:
            # A player who comes back may do so with another copy of the game: beta2.
            mine = [v for v in views.values() if v.player == side.capitalize()]
            for name, ship in step[side]["ships"].items():
                try:
                    number = int(ship["id"]) & 0xFFFFFFFF
                except (TypeError, ValueError):
                    continue
                last = [sample for view in mine
                        for sample in view.ships.get((number, ship.get("as", name)), ())
                        if sample.t <= step["ended"] and sample.systems is not None]
                if last:
                    ship["systems"] = max(last, key=lambda x: x.t).systems
    return steps


def moved_over(folder, name, when):
    """How far the pilot set this player's new ship back of its place, when it appeared:
    it does that where the place is taken, as by the ghost of the ship before."""
    path = os.path.join(folder, name.lower() + ".log")
    if not os.path.exists(path):
        return 0.0
    with open(path, encoding="utf-8", errors="replace") as f:
        for x in (line.rstrip("\r\n").split("\t") for line in f):
            if len(x) > 3 and x[2] == "moved over" and abs(float(x[1]) - when) < 2.0:
                return float(x[3])
    return 0.0


def captains_of(rows, started):
    """The programs that fly a server's captains, from rows of (pid, parent, exe). What
    was started is the server, or at another speed the launcher that started it."""
    servers = {started} | {pid for pid, parent, exe in rows
                           if parent == started and exe == b"openbc-server.exe"}
    return [pid for pid, parent, exe in rows
            if parent in servers and exe == b"openbc-bot.exe"]


def processes():
    """(pid, parent, exe) of everything running, and the system's own calls."""
    import ctypes
    from ctypes import wintypes

    class Entry(ctypes.Structure):              # PROCESSENTRY32
        _fields_ = [("size", wintypes.DWORD), ("usage", wintypes.DWORD),
                    ("pid", wintypes.DWORD), ("heap", ctypes.c_size_t),
                    ("module", wintypes.DWORD), ("threads", wintypes.DWORD),
                    ("parent", wintypes.DWORD), ("priority", wintypes.LONG),
                    ("flags", wintypes.DWORD), ("exe", ctypes.c_char * 260)]

    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.CreateToolhelp32Snapshot.restype = kernel.OpenProcess.restype = wintypes.HANDLE
    kernel.Process32First.argtypes = kernel.Process32Next.argtypes = [
        wintypes.HANDLE, ctypes.POINTER(Entry)]
    kernel.TerminateProcess.argtypes = [wintypes.HANDLE, wintypes.UINT]
    kernel.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    shot = kernel.CreateToolhelp32Snapshot(2, 0)        # the processes
    entry, rows = Entry(), []
    entry.size = ctypes.sizeof(Entry)
    more = kernel.Process32First(shot, ctypes.byref(entry))
    while more:
        rows.append((entry.pid, entry.parent, entry.exe.lower()))
        more = kernel.Process32Next(shot, ctypes.byref(entry))
    kernel.CloseHandle(shot)
    return rows, kernel


def end_captains(server):
    """End the program that flies the server's own captains, which the server is to start
    again. Only that server's: other tests may fly captains on this machine. By the
    system's own calls: some machines of the farm have no tool that lists processes."""
    rows, kernel = processes()
    found = "none found"
    for pid in captains_of(rows, server):
        handle = kernel.OpenProcess(1, False, pid)    # to end it
        if handle and kernel.TerminateProcess(handle, 1):
            found = "ended"
        if handle:
            kernel.CloseHandle(handle)
    return found


def server_rounds(scene):
    """How our server is to start the next round: never by itself in a scene, as the
    original's host does not. Where the pilot restarts, a second restart put every ship
    back on the pilot's other place; where it does not, a round that ended began again
    under ours only. A scene of ours alone, where nobody touches the server, says in its
    setup after how many seconds ("restart_after")."""
    return ["--restart-after", str(scene.get("setup", {}).get("restart_after", 0))]


def past_ghosts(steps, scene, about, folder):
    """The known difference "restart ghost". At a round's restart an original's game
    passes over ships while it removes them (original-defects.md), so a player's old ship
    can stay on a screen under the player's name, with the new one beside it as NAME1.
    Neither server takes it away then (DIFF-13). So the new ship is read as the player's,
    and at the place it would have had with the ghost's free: the pilot sets it back from a
    taken one. Gives the steps, changed in place, and what was read otherwise."""
    at = next((i for i, rule in enumerate(scene["steps"]) if rule["do"] == "restart"), None)
    found = []
    if at is None or at == 0 or len(steps) <= at or about.get("server") not in ("stock", "ours"):
        return steps, found
    for side in SCREENS:
        path = os.path.join(folder, side + ".log")
        if not steps[at - 1].get(side) or not os.path.exists(path):
            continue
        with open(path, encoding="utf-8", errors="replace") as f:
            rows = [x for x in (line.rstrip("\r\n").split("\t") for line in f)
                    if len(x) >= SHIP_ROW and x[2] == "ship"]
        for name in ("Alpha", "Beta"):
            old = steps[at - 1][side]["ships"].get(name, {}).get("id")
            for step in steps[at:]:
                ship = (step.get(side) or {}).get("ships", {}).get(name)
                if not ship or old is None or ship.get("id") != old or step.get("ended") is None:
                    continue
                new = [x for x in rows if x[3].startswith(name) and x[3][len(name):].isdigit()
                       and x[4] != old and float(x[1]) <= step["ended"]]
                if not new or step["ended"] - float(new[-1][1]) > FRESH:
                    continue
                row = new[-1]
                born = next(float(x[1]) for x in new if x[4] == row[4])
                place = stock_lab.numbers(row[6:9])
                if place:           # None if it is no number: nothing is asked of it then
                    place[0] += moved_over(folder, name, born)
                ship.pop("systems", None)
                ship.update({"hull": row[12], "shields": row[13], "id": row[4],
                             "at": place, "player": row[5],
                             "dead": row[14], "age": step["ended"] - float(row[1]),
                             "as": row[3]})
                note = f"{side} reads {name}'s new ship {row[3]}, the old one left as a ghost"
                if note not in found:
                    found.append(note)
    return steps, found


OWN_SCORES = SCORES[:3]       # kills, deaths, points: by player number


SCORE_CHANGE, END_GAME = "54", "56"         # message kinds: a ship destroyed, the round over


def short_of(theirs, ours, kind):
    """How many fewer of a kind our score table holds than an original's."""
    return sum(tally(theirs)[kind].values()) - sum(tally(ours)[kind].values())


def past_early_end(ours, originals, side, kept, limits):
    """A kept score counts toward the round's limit, so our round can end sooner and say
    less (JOIN-22). Read past only in the step where the round ends, only if the returner
    is over the limit with the kept score and under it without, our kills fall short of
    every original's by as many as that score is worth, and only as many score messages
    are missing as ships were not destroyed: a spared kill is its victim, and at most one
    death of the killer's own with it. kept: step -> (number, kills, points) kept at it.
    ours already has the kept score taken off, and is changed in place; gives what was
    read otherwise."""
    found = []
    limit = (limits or {}).get("frags")
    if not limit:
        return found
    scored = limits.get("points") != 0              # ten thousands of points, or kills
    kind, limit = ("points", limit * 10000) if scored else ("kills", limit)
    for i in range(1, len(ours)):
        s, was = ours[i].get(side), ours[i - 1].get(side)
        if not kept.get(i) or not s or not was or s.get("state") != "round over" \
                or was.get("state") == "round over" or any(i >= len(r) for r in originals):
            continue
        theirs = [(r[i - 1].get(side), r[i].get(side)) for r in originals]
        if not theirs or not all(before and now for before, now in theirs):
            continue
        ends = [(tally(s)[kind].get(who, 0), k if kind == "kills" else p)
                for who, k, p in kept[i]]
        ends = [(left, had) for left, had in ends if left < limit <= left + had]
        spared = {(short_of(now, s, "kills"), short_of(now, s, "deaths")) for _, now in theirs}
        kills, missing = spared.pop()
        if len(ends) != 1 or spared or kills < 1 or not kills <= missing <= 2 * kills:
            continue
        left = ends[0][0]
        said = sum(m[0] == SCORE_CHANGE for m in s["messages"])
        if not all(
                now.get("state") == "round over"
                and short_of(before, was, "kills") == short_of(before, was, "deaths") == 0
                and sum(m[0] == SCORE_CHANGE for m in now["messages"]) - said == missing
                # what was still to go, in kills of this original's size
                and kills == (math.ceil((limit - left) * sum(tally(now)["kills"].values())
                                        / sum(tally(now)["points"].values()))
                              if scored else limit - left)
                for before, now in theirs):
            continue
        at = next((k for k, m in enumerate(s["messages"]) if m[0] in (SCORE_CHANGE, END_GAME)),
                  len(s["messages"]))
        s["messages"] = s["messages"][:at] + [[SCORE_CHANGE, ""]] * missing + s["messages"][at:]
        found.append(f"{side}: the limit is reached {kills} kill(s) sooner for the kept "
                     f"score: {missing} score messages fewer")
    return found


def past_returns(ours, originals, limits=None):
    """The known difference "returner's score" (DIFF-01, JOIN-22): a player who comes back
    under the same name gets the old kills, deaths and points on ours and starts at zero on
    the original. Read past only where exactly that is seen at the return: ours under the
    new number equals the old row, which is not empty, and every original has nothing
    there. From then on that old row, and no more, is taken off ours, after the player has
    gone again too, so that anything else is compared as before. A new round empties the
    table, and nothing is left to take off. ours is changed in place; gives what was read
    otherwise."""
    found = []
    for side in SCREENS:
        # Any name can come back, a bot's too.
        names = dict.fromkeys(
            who for step in ours if step.get(side)
            for who in (x.partition(":")[2] for x in (step[side]["players"] or "").split(","))
            if who and who != "Unknown")
        kept = collections.defaultdict(list)        # step -> what is kept at it
        for name in names:
            last, old = None, {}            # number; returner's number -> old row, theirs
            numbers = [None] * len(originals)       # the number each original last showed
            left = {}                       # earlier number -> its row when the next took over
            over = False                    # whether the round was over when last seen
            for i, step in enumerate(ours):
                s = step.get(side)
                if not s:
                    continue
                screens = [run[i].get(side) if i < len(run) else None for run in originals]
                here = [x and number(x, name) for x in screens]
                numbers = [m or was for m, was in zip(here, numbers)]
                now = tally(s)                      # the old number's row stays in the table
                n = number(s, name)
                # A new round empties the table, and there is nothing left to take off.
                # The first look may already show what was earned since: the round was
                # over before, or a kill or death count is below what is carried.
                again = over and s.get("state") != "round over"
                over = s.get("state") == "round over"
                if again:
                    left.clear()
                for who, (row, theirs) in list(old.items()):
                    listed = any(who in now[kind] for kind in OWN_SCORES)
                    if again or listed and (
                            not any(now[kind].get(who, 0) for kind in OWN_SCORES)
                            or any(who in now[kind] and now[kind][who] < row[kind]
                                   for kind in ("kills", "deaths"))):
                        old[who] = dict.fromkeys(OWN_SCORES, 0), theirs
                        left.clear()
                if n and last and n != last:
                    # The last row, and what reached an earlier number since: a payment
                    # for damage can come after its player has gone and come back.
                    had = {kind: now[kind].get(last, 0)
                           + sum(now[kind].get(k, 0) - was[kind] for k, was in left.items())
                           for kind in OWN_SCORES}
                    zero = [bool(m) and not any(tally(x)[kind].get(m, 0) for kind in OWN_SCORES)
                            for x, m in zip(screens, here)]
                    if (any(had.values()) and zero and all(zero)
                            and all(now[kind].get(n, 0) == had[kind] for kind in OWN_SCORES)):
                        old[n] = had, numbers      # and the originals' for it
                        left[last] = {kind: now[kind].get(last, 0) for kind in OWN_SCORES}
                        found.append(f"{side}: {name} is back with the old "
                                     + ", ".join(f"{v} {k}" for k, v in had.items()))
                    else:
                        old.pop(n, None)
                last = n or last
                for who, (row, theirs) in old.items():
                    # A kind with nothing left is dropped where no original lists the number
                    drop = {kind for kind in OWN_SCORES
                            if not any(x and m in tally(x)[kind]
                                       for x, m in zip(screens, theirs))}
                    parts = (s["scores"] or "").split(" ")
                    for k, kind in enumerate(SCORES):
                        if kind not in OWN_SCORES or k >= len(parts):
                            continue
                        entries = []
                        for entry in filter(None, parts[k].split(",")):
                            num, _, value = entry.partition(":")
                            if int(num) == who:
                                value = int(value) - row[kind]
                                if not value and kind in drop:
                                    continue
                            entries.append(f"{num}:{value}")
                        parts[k] = ",".join(entries)
                    s["scores"] = " ".join(parts)
                kept[i] += [(who, row["kills"], row["points"]) for who, (row, _) in old.items()
                            if any(row.values())]
        found += past_early_end(ours, originals, side, kept, limits)
    return found


def either(values):
    return " or ".join(dict.fromkeys(map(str, values)))


def without(run, i, side, rule):
    """A screen without the scores of those the rule sets apart: ours keeps the score of
    a player who comes back, on purpose (JOIN-22)."""
    step = run[i]
    s, numbers = step[side], set()
    for name in rule.get("apart", ()):
        # Every number the player has had: the entry stays when its owner has gone.
        had = {number(earlier[side], name) for earlier in run[:i + 1] if earlier.get(side)}
        numbers |= had - {None}
    if not numbers:
        return step
    words = []
    for part in (s["scores"] or "").split(" "):
        words.append(",".join(x for x in part.split(",")
                              if x and int(x.partition(":")[0]) not in numbers))
    return {**step, side: {**s, "scores": " ".join(words)}}


def grouped(amounts, room):
    """The original's numbers in groups: two belong together if no further apart than
    room, and so does what lies between."""
    groups = []
    for x in sorted(amounts):
        if groups and x - groups[-1][-1] <= room:
            groups[-1].append(x)
        else:
            groups.append([x])
    return groups


# Where the original's own runs differ on a reading, the original has no one value and ours
# is not held to one. A value at least this many of its runs showed is within its own
# spread. One that a single run showed is undecided, "seen once on the original": it
# neither excuses ours nor accuses it, and more runs of the original settle it. One that
# none showed is a flag. How often each value comes is for group_judge.py, which holds
# groups of runs against each other and may alone say MATCHED for a scene.
SPREAD = 2


KNOWN_DIFFERENCES = os.path.join(ROOT, "docs", "validation", "known-differences.json")


def known_differences(scene):
    """The differences of this scene that are open and recorded: each is one reading at one
    step, with the value of ours and the original's it was found as."""
    with open(KNOWN_DIFFERENCES, encoding="utf-8") as f:
        return [d for d in json.load(f) if d["scene"] == scene]


def recorded(differences, step, do, key, ours, amounts):
    """Which recorded difference this reading is, None if it is another: nothing but that
    step, that reading and those values count."""
    for d in differences:
        if (d["step"], d["do"], d["reading"], d["ours"]) == (step, do, key, ours) \
                and all(min(d["original"]) <= x <= max(d["original"]) for x in amounts):
            return d
    return None


def grade(rules, tolerance, runs, players, names, seen_in_groups, within, differences=(),
          found_known=None, own_game=None):
    """Hold the last of these runs against the others, which are the original's. Gives for
    each step, as (what is wrong, what is unclear), the events, the numbers, the paths of
    the ships and the evidence that is not there. within counts, by what was read, the
    readings on which the original's runs differ and ours is as one of them. own_game: a
    set, for a run of ours: DIFF-48 applies, and what was judged by it is put there."""
    # By (name, ours' id of the ship), so that both hold for one life of it only:
    unread = set()      # condition so far only read while it was under fire
    read = set()        # condition read with nobody firing at it
    apart = set()       # had another fight in ours than in the original this run pairs
    restarted = False   # from the scene's "restart" on
    for i, rule in enumerate(rules):
        steps = [run[i] for run in runs]
        fired_at = under_fire(steps, players[i])
        restarted = restarted or rule["do"].split()[:1] == ["restart"]
        events, numbers, path, evidence = ([], []), ([], []), ([], []), ([], [])
        lacking = missing(rules, players, runs, i)
        for (side, name, field), who in sorted(lacking.items()):
            evidence[1].append(f"insufficient evidence: {side} has no {name}'s {field} in "
                               + ", ".join(names[n] for n in sorted(who)))
        answers = [step.get("answer") for step in steps]
        if answers[-1] in ADMISSION and answers[-1] not in answers[:-1]:
            events[0].append(f"'{rule['do']}' was '{answers[-1]}' on ours, "
                             f"'{answers[0]}' on the original")
        for side in [x for x in SCREENS if steps[0].get(x)]:
            # A game whose round is over lists no ships: nothing is asked of one then, on
            # either side. Over for one side only is a difference, whatever is looked at.
            over, look = round_over(runs, i, side), rule["look"]
            if over:
                look = " ".join(w for w in look.split() if w not in SHIP_LOOKS)
            else:
                *known, mine = [(run[i].get(side) or {}).get("state") == "round over"
                                for run in runs]
                if mine not in known:
                    numbers[0].append(f"{side}: the round is {'over' if mine else 'on'} on "
                                      f"ours, {'on' if mine else 'over'} on the original")
            for name in [] if over else sorted(players[i]):
                if (side, name, "at") not in lacking \
                        and not run_has_it_on_its_way(steps, side, name):
                    judged = (by_own_game(runs, i, side, name)
                              if own_game is not None and restarted else None)
                    if judged:
                        own_game.add((side, name, rule["do"]))
                        if judged[0]:
                            path[0].append(judged[0])
                        continue
                    found = paths(runs, i, side, name)
                    if found:
                        path[0 if found[1] else 1].append(found[0])
            for event in rule["events"]:
                if any((side, n, f) in lacking for n, f, _ in needed(event, side)) \
                        or over and needed(event, side):
                    continue
                there = [happened(event, run[i - 1].get(side) if i else None, run[i][side],
                                  side) for run in runs]
                *known, mine = there
                if all(known):
                    if not mine:
                        events[0].append(f"{side}: '{event}' did not happen on ours")
                elif not any(known):
                    if mine:
                        events[0].append(f"{side}: '{event}' happened on ours, never on "
                                         "the original")
                    else:
                        events[1].append(f"{side}: '{event}' did not happen on the original")
                # Only some of the original's runs show it: one run of ours is judged as
                # a number is. How often each side shows it is set_judge.py's question.
                elif known.count(mine) >= SPREAD:
                    within[f"{side}: '{event}'"] += 1
                else:
                    events[1].append(f"{side}: '{event}' "
                                     f"{'happened' if mine else 'did not happen'} on ours, "
                                     "as on only one run of the original")
            values = [known_of(seen(without(run, i, side, rule), side, look,
                                    run[i - 1] if i else None), side, lacking)
                      for step, run in zip(steps, runs)]
            for key in dict.fromkeys(k for v in values for k in v):
                if of_ship(key) in fired_at:
                    continue
                # The paths above already hold ours to the ship's own game.
                if key.endswith(SAME_PLACE) and own_game and any(
                        (x, key[:-len(SAME_PLACE)], rule["do"]) in own_game for x in SCREENS):
                    continue
                *known, ours = [v.get(key) for v in values]
                line = f"{side} sees {key}: original {either(known)} | ours {ours}"
                if any(k != known[0] for k in known):
                    if known.count(ours) >= SPREAD:
                        within[key] += 1
                    elif ours in known:
                        numbers[1].append("seen once on the original: " + line)
                    else:
                        numbers[0].append("never on the original, whose runs differ: " + line)
                elif SAME_PLACE in key and not known[0]:
                    numbers[1].append("not even on the original: " + line)
                elif ours != known[0]:
                    numbers[0].append(line)
            values = [known_of(measured(without(run, i, side, rule), side, look),
                               side, lacking) for run in runs]
            ours_ships = (runs[-1][i].get(side) or {}).get("ships") or {}
            ident = {name: (ship or {}).get("id") for name, ship in ours_ships.items()}
            lives = {name: [life(run, i, side, name) for run in runs]
                     for name in {of_ship(k) for v in values for k in v} - {None}}
            for name, at in sorted(lives.items()):
                who = (name, ident.get(name))
                if who in apart or at[0] != at[-1]:     # the paired one shows another life
                    continue
                alike = [v for v, x in zip(values, at) if x == at[-1]]
                if name in another_fight(alike, fired_at):
                    apart.add(who)
                    evidence[1].append(f"insufficient evidence: {side}: {name} was hurt on one "
                                       "side only, as the original is in some games: another fight")
            for key in dict.fromkeys(k for v in values for k in v):
                name, mine = of_ship(key), values
                who = (name, ident.get(name))
                if who in apart:
                    continue
                if name in fired_at:
                    if who not in read:
                        unread.add(who)
                    continue
                if name:        # held only against runs that show the same life of the ship
                    mine = [v for v, x in zip(values[:-1], lives[name]) if x == lives[name][-1]]
                    if not mine:
                        line = f"{side}: {name} is not the same life on ours and on any original"
                        if line not in numbers[1]:
                            numbers[1].append(line)
                        continue
                    mine.append(values[-1])
                    read.add(who)
                    unread.discard(who)
                have = [key in v for v in mine]
                if not all(have):
                    if "points" not in key:     # who has points is compared above
                        numbers[any(h != have[0] for h in have[:-1])].append(
                            f"{side} does not see {key} in every run")
                    continue
                kind, ours, _ = mine[-1][key]
                known = [v[key][1:] for v in mine[:-1]]
                room = tolerance.get(kind, tolerance.get("hull", 0) if kind == "system" else 0)
                amounts = [x for x, _ in known]
                line = f"{side} sees {key}: original {either(amounts)} | ours {ours}"
                # Where the scene says the original's points fall in groups, being like a
                # run of any of them will do, once every group was seen twice.
                groups = grouped(amounts, room) if kind in rule.get("groups", ()) else []
                settled = bool(groups) and all(len(g) >= 2 for g in groups)
                if len(groups) > 1:
                    seen_in_groups[key] = f"{key} in groups: " + ", ".join(
                        f"{g[0]} to {g[-1]} (original {len(g)}, ours "
                        f"{int(any(near(ours, x, 0, room) for x in g))})" for g in groups)
                alike = sum(near(ours, x, untouched, room) for x, untouched in known)
                if not alike:
                    d = recorded(differences, i, rule["do"], key, ours, amounts)
                    if d:
                        found_known.append(f"{d['check']}: {line}")
                    else:
                        numbers[0].append(line)
                elif not settled and max(amounts) - min(amounts) > room:
                    if alike >= SPREAD:
                        within[key] += 1
                    else:
                        numbers[1].append("seen once on the original: " + line)
        if i == len(rules) - 1:
            evidence[1].extend(f"insufficient evidence: {name}'s condition was never read with "
                               "nobody firing at it" for name in sorted({n for n, _ in unread}))
        yield events, numbers, path, evidence


LIMITS = os.path.join(ROOT, "docs", "validation", "speed-limits.json")


def limit_for(about):
    """(the limit of a run's scene, why no flight of it at this speed can count), of a
    run faster than real time."""
    scene = str(about.get("scene", "")).split(" ")[0]
    with open(LIMITS, encoding="utf-8") as f:
        limit = json.load(f).get(scene)
    if not limit:
        return None, f"scene '{scene}' has no limit for runs at speed"
    if float(about["speed"]) > limit["speed"]:
        return limit, (f"speed {about['speed']}, and '{scene}' is shown to hold only up to "
                       f"{limit['speed']}")
    return limit, None


def spoiled(about):
    """Why a run counts as not flown, None if it does: something outside it may have hit
    it, and who found out wrote so into its run.json."""
    why = about.get("spoiled")
    return f"spoiled: {why}" if why else None


def outside_limit(about):
    """Why a run faster than real time counts neither way, None if it counts (and for a
    run at speed 1). Worked out from what was recorded and LIMITS, so a changed limit
    holds for older runs too; the run's own "within limit" is not asked. A spoiled run
    counts neither way at any speed."""
    if spoiled(about):
        return spoiled(about)
    speed = about.get("speed")
    if not speed or str(speed) == "1":
        return None
    limit, why = limit_for(about)
    if why:
        return why
    scene = str(about.get("scene", "")).split(" ")[0]
    recorded = about.get("halt ms") or {}
    # A game there for a moment has no halt to tell of, and run.json names it.
    unknown = sorted(n for n, h in recorded.items()
                     if h is None and n not in (about.get("not judged") or []))
    if unknown:
        return "no halt was recorded of " + ", ".join(unknown)
    halts = [h for h in recorded.values() if h is not None]
    if not halts:
        return "no halt was recorded, so none can be ruled out"
    if max(halts) > limit["halt_ms"]:
        return f"a game halted {max(halts)} ms, and '{scene}' allows {limit['halt_ms']}"
    return None


PICTURES = 55       # a drawn game below this in its middle second did not keep up
# The longest halt a run may show for a scene speed-limits.json says nothing of, wherever
# a run is let in by its own halts: the drawn baseline here, farm.py's release.
HALT_MS = 500


# The rule for drawn runs on this PC, fixed on 29 December 2026 at 06:50 after a trial of
# five drawn flights with two at once: under the old load (up to nine games beside) 87 of
# 208 halted over 500 ms in mid-scene, under two at once 2 of 5, each a single game or both
# clients at a heavy moment (a ship blowing up, the round's end), which a player's drawn
# game has too. Throwing those out would leave only flights in which nothing happened.
QUIET_BESIDE = 2    # fights beside it on a quiet PC: one drawn and one undrawn
DRAWN_HALT_MS = 1000    # in the scene's steps, on a quiet PC; 500 to this is named


# A game that joins while the scene runs loads inside it, and stalls there. Agreed on 30 Dec
# after such stalls were seen and before any result of those runs was read: one stall in a
# "join" step is left out of the halts, in runs flown from then on.
JOIN_LOAD_SINCE = 1798662100
JOIN_LOAD_MS = 2000     # the longest that is left out


def watch_join(game, folder, name, seconds, clock=time.time):
    """Photograph a game again and again from its start until it flies (JOIN-05): what its
    player sees while joining. Every picture that differs from the one before is kept, and
    NAME.tsv says when it was taken and what the pilot had said last by then. False if the
    game did not get to fly."""
    started, end = clock(), clock() + seconds
    last, kept, flying = None, [], False
    while not flying and clock() < end and game.process.poll() is None:
        game.window.minimize = False
        game.window.bring_up()
        # as often as pictures can be taken: a stage of a join may show for moments only
        time.sleep(0.02)
        flying = game.in_state("flying")
        picture = os.path.join(folder, f"{name}-{len(kept):03}.png")
        if not game.window.photograph(picture):
            continue
        with open(picture, "rb") as f:
            data = f.read()
        if data == last:
            os.remove(picture)
            continue
        last = data
        said = [f for f in game.lines if f[2] in ("told", "network", "state", "map")]
        kept.append(f"{os.path.basename(picture)}\t{clock() - started:.2f}\t"
                    + (" ".join(said[-1][2:]) if said else ""))
    with open(os.path.join(folder, f"{name}.tsv"), "w", encoding="utf-8") as f:
        f.write("".join(line + "\n" for line in kept))
    print(f"{name}: {len(kept)} pictures while joining")
    return flying


def join_load(steps, spans, n, game):
    """Whether this line of frames is a joining game's load: of the game of the player who
    joins (a second coming has a number after the name), wholly inside its "join" step,
    no longer than JOIN_LOAD_MS, and the picture steady again before the next step."""
    start, end, line = spans[n]
    if not DRAWN_HALT_MS < line[6] <= JOIN_LOAD_MS:
        return False
    for i, step in enumerate(steps):
        words = str(step.get("what", "")).split()
        if words[:1] == ["join"] and len(words) > 1 \
                and game.rstrip("0123456789").lower() == words[1].lower() \
                and step["began"] <= start and end <= step["ended"]:
            following = steps[i + 1]["began"] if i + 1 < len(steps) else step["ended"]
            return any(a >= end and b <= following and x[6] <= DRAWN_HALT_MS
                       and x[1] * 1000 / x[0] >= PICTURES
                       for a, b, x in spans[n + 1:] if len(x) > 6)
    return False


def step_halts(folder, loads=None):
    """The longest halt of each game from the scene's first step to its last, from the
    .frames files; None if they cannot tell. A game's first log line is written as its
    first line of frames ends. loads: a dict to take the joining games' loads, {game: ms},
    which are then left out of what is returned."""
    steps, _ = load(folder)
    if not steps or not steps[0].get("began") or not steps[-1].get("ended"):
        return None
    began, ended = steps[0]["began"], steps[-1]["ended"]
    found = {}
    for name in sorted(os.listdir(folder)):
        if not name.endswith(".frames"):
            continue
        game = name[:-len(".frames")]
        with open(os.path.join(folder, name), encoding="ascii") as f:
            lines = [[int(n) for n in x.split("\t")] for x in f.read().split("\n")[:-1]]
        try:
            with open(os.path.join(folder, game + ".log"), encoding="latin-1") as f:
                first = f.readline()
                at = float(first.split("\t")[1]) - lines[0][0] / 1000
                # A game the scene tells to leave has nothing to tell from then on, nor has
                # one it drops or the host throws out: they are stopped without such a line.
                until = min([ended] + [s["began"] for s in steps if s.get("what", "").lower()
                                       in (f"drop {game}", f"host boot {game}")])
                for row in (x.rstrip("\r\n").split("\t") for x in f):
                    if row[2:4] == ["act", "quit"]:
                        until = min(until, float(row[1]))
        except (OSError, IndexError, ValueError):
            return None
        worst, spans = None, []
        for line in lines:
            spans.append((at, at + line[0] / 1000, line))
            at += line[0] / 1000
        last = at
        for i, (start, end, line) in enumerate(spans):
            if i >= LOADING and len(line) > 6 and end > began and start < ended:
                halt = line[6]
                if loads is not None and game not in loads and join_load(steps, spans, i, game):
                    loads[game], halt = halt, 0
                worst = halt if worst is None else max(worst, halt)
        # A log that stops before the scene does says nothing of the rest of it.
        if worst is None or last < until - 1.0:
            return None
        found[game] = worst
    return found or None


def joining_measured(scene):
    """Is how a player joins what the scene measures? Then the whole flight counts."""
    versions = scenes.SCENES.get(scene)
    return bool(versions and versions[-1].get("menus")) \
        or scene.startswith(("late", "takeover", "rejoin"))


# Machines whose drawn runs count only in a comparison of their own runs with each other,
# and the scenes of which not even then, each until it is known why (30 Dec: laptop-drawn
# reads other shield values than the reference, and halts for over a second where ships ram).
PAIRED_ONLY = {"laptop-drawn": ("ram", "matesram")}


def paired_only(about, folder=None):
    """Whether a run counts only against originals flown on the same machine: drawn, on
    such a machine not judged for drawn fights, and keeping up as a drawn baseline must."""
    machine = about.get("machine")
    if about.get("machine trusted") is not False or machine not in PAIRED_ONLY \
            or str(about.get("scene", "")).split(" ")[0] in PAIRED_ONLY[machine]:
        return False
    return drawn_baseline(about, folder, machine) is not None


def without_shields(rules):
    """A scene's steps, asking nothing about shields."""
    return [{**rule, "events": [e for e in rule["events"] if "shield" not in e]}
            if rule.get("events") else rule for rule in rules]


def about_shields(name, scene):
    """Whether a scene measures shields: by its name, by what a step expects of them, or by
    a step that looks at what is hurt, shields with it."""
    kept_back = (KINDS.get(name) or {}).get("kept back") or {}
    events = [e for rule in scene["steps"] for e in rule.get("events", [])]
    return "shield" in name or any(
        "hurt" in rule.get("look", "").split() for rule in scene["steps"]) or any(
        "shield" in e for e in events + [e for each in kept_back.values() for e in each])


def paired_verdict(verdict, name, scene):
    """What a comparison without shield values may say: no match where the scene is about
    them, for that would pass what was never looked at."""
    return INCONCLUSIVE if verdict == MATCHED and about_shields(name, scene) else verdict


def even_shields(steps):
    """A run whose shields all read full, so that no run differs from another by them and
    none lacks them."""
    for step in steps:
        for side in SCREENS:
            for ship in ((step.get(side) or {}).get("ships") or {}).values():
                if ship.get("shields"):
                    ship["shields"] = ",".join("100" for _ in ship["shields"].split(","))
    return steps


def drawn_baseline(about, folder=None, machine="this-pc"):
    """Why a drawn run on this PC counts, None if it does not. Drawn runs here are what
    everything else is judged against: no machine stands above this one to judge it, so
    each run shows for itself that it kept up, by its frame rate and its halts. On a
    quiet PC no halt in the scene's steps (the whole flight where joining is measured)
    may be over DRAWN_HALT_MS; under more load, or where that cannot be told, no halt of
    the whole flight may be over the scene's limit or HALT_MS."""
    if about.get("machine") != machine or about.get("no_draw") is not None \
            or about.get("speed") or spoiled(about):
        return None
    pictures = [n for game, n in (about.get("pictures") or {}).items()
                if game != "server" and isinstance(n, (int, float))]
    if not pictures or min(pictures) < PICTURES:
        return None
    reason = f"drawn baseline: {min(pictures):g} pictures a second or more"
    scene = str(about.get("scene", "")).split(" ")[0]
    whole = [h for h in (about.get("halt ms") or {}).values() if h is not None]
    loads = {} if about.get("began", 0) >= JOIN_LOAD_SINCE else None
    beside = about.get("fights beside")
    quiet = isinstance(beside, int) and beside <= QUIET_BESIDE
    if quiet:
        halts, where = whole, "the whole flight"
        if folder and not joining_measured(scene):
            inside = step_halts(folder, loads) or {}
            timed = {g for g, h in (about.get("halt ms") or {}).items() if h is not None}
            if not inside or not timed <= set(inside):
                return None         # a game's steps cannot be told of
            halts, where = list(inside.values()), "the scene's steps"
        if halts and max(halts) <= DRAWN_HALT_MS:
            named = ", over 500: name it with the proof" if max(halts) > HALT_MS else ""
            left = "".join(f", join load left out: {game} {ms} ms"
                           for game, ms in sorted((loads or {}).items()))
            return reason + f", quiet PC, halts in {where} up to {max(halts)} ms{named}{left}"
        if halts:
            return None
    with open(LIMITS, encoding="utf-8") as f:
        limit = json.load(f).get(scene, {}).get("halt_ms", HALT_MS)
    if not whole or max(whole) > limit:
        return None
    return reason + f", halts up to {max(whole)} of {limit} ms"


def untrusted(about, folder=None, paired=False):
    """Why a run counts for nothing because of who flew it, None if it counts. paired: the
    comparison holds it against runs of its own machine only, and sees to the rest."""
    if about.get("machine trusted") is False and not drawn_baseline(about, folder) \
            and not (paired and paired_only(about, folder)):
        return "flown by a machine not judged for this many fights at once"
    return None


def silent_at_alert_0(about):
    """Whether a run's games ran where the client never tells that its shields went off at
    alert 0: Windows 10 with every game's clock starting at the helper's one value. With the
    starts drawn apart it told in 24 of 24 runs there, against 23 of 328 (29 Dec); every
    other Windows sometimes does. Scenes with an alert order are compared within one kind."""
    return str((about.get("machine info") or {}).get("system")).startswith("Windows-10-") \
        and not starts_drawn(about)


# One run of ours that differs may differ by chance: an original held against the other
# originals does so too, on scenes whose outcome varies. So a difference is DIFFERENT only
# when a second run of ours of the same build (--again) differs on the same reading in the
# same direction, else TO BE CONFIRMED, which is never a match: fly 2 more. What no
# original does by chance is DIFFERENT at once: a player or ship missing or one too many,
# a message, the scores. An invalid run (a crash among the reasons) is NO COMPARISON as
# before. Where the original differs from itself in more than 1 run of CHANCY, one run says
# nothing and only group_judge.py judges.
CHANCY = 5
# Readings by name that are sure, and events.
SURE = re.compile(r" sees (players|messages|ships there|kills|deaths|team|round|points)\b|"
                  r" in every run$|'(\w+ (here|gone|new ship|alive|hears \w+|misses \w+|"
                  r"(kills|deaths|points) [+-]?\w+)|round \w+)' did not happen on ours")


PATH = re.compile(r"(.+'s path) \d+ from (?:the original's|its own game's \(DIFF-48\)), "
                  r"towards (\S+): ")


def readings(found):
    """{(step, reading): (way ours lies from the original, sure)} of what grade() calls
    different, step by step."""
    out = {}
    for at, parts in enumerate(found):
        for line in (line for wrong, _ in parts for line in wrong):
            text = line.removeprefix("never on the original, whose runs differ: ")
            way = "="
            path = PATH.match(text)
            if path:
                text, way = path[1], path[2]
            elif " | " in text:
                left, ours = text.rsplit(" | ", 1)
                text, known = left.split(": ", 1) if ": " in left else (left, "")
                known, ours = known.removeprefix("original "), ours.removeprefix("ours ")
                try:
                    values = [float(x) for x in known.replace(" to ", " or ").split(" or ")]
                    way = "+" if float(ours) > max(values) else \
                          "-" if float(ours) < min(values) else "="
                except ValueError:
                    way = ours
            out[at, text] = (way, bool(SURE.search(line)))
    return out


def stopped_games(about, folder):
    """The games of a run that stood still when they should not: those the lab says hung
    at its end, and those hang.txt names, on the way or at the end, went on again or not.
    A hang.txt that names none (a report taken for another reason) says nothing here."""
    found = list(about.get("games hung") or [])
    if folder is None:
        return found
    try:
        with open(os.path.join(folder, "hang.txt"), encoding="utf-8", errors="replace") as f:
            text = f.read()
    except OSError:
        return found
    named = re.findall(r"^(\S+) (?:has said nothing for |was silent at the end)", text,
                       re.MULTILINE)
    return list(dict.fromkeys(found + named))


def broke(about, again, one, two, lone=False, originals=()):
    """The verdict on a run of ours in which something stopped that should not have, else
    None. Our server stopping is no chance; games crash on the original too, so one crash
    is to be confirmed by a second run that has one. lone: the comparison is of runs that
    count only against their own machine's."""
    ours = about[-1]
    if ours.get("server") != "ours":
        return None
    if ours.get("server stopped"):
        print(f"{DIFFERENT}: our server stopped ({one} | {two})")
        return DIFFERENT
    halted = stopped_games(ours, two)
    if not ours.get("games crashed") and not halted:
        return None
    # only a run that could confirm anything else: ours, of the same build and set up alike
    like = []
    for run in again:
        try:
            x = load(run)[1]
        except (OSError, ValueError):
            x = {}
        if x and not behind(x) and not outside_limit(x) and not untrusted(x, run, paired=lone) \
                and (not lone or x.get("machine") == ours.get("machine")) and all(said(x, k) == said(ours, k)
                                        for k in ALIKE_RUNS + MAY_DIFFER + ("server", "openbc_build")):
            like.append((x, run))
        else:
            print(f"note: {run} cannot confirm the crash: another kind of run, or unreadable")
    # a crash and a stop are two things: each is counted by its own kind, on both sides
    found = []
    if ours.get("games crashed"):
        found.append(("a game crashed", lambda x, run: bool(x.get("games crashed"))))
    if halted:
        found.append((f"STOPPED GAME ({', '.join(halted)})",
                      lambda x, run: bool(stopped_games(x, run))))
    folders = list(originals) + [None] * len(about)
    worst = TO_CONFIRM
    for what, same in found:
        more = sum(same(x, run) for x, run in like)
        theirs = sum(same(x, run) for x, run in zip(about[:-1], folders))
        verdict = DIFFERENT if more else TO_CONFIRM
        print(f"{verdict}: {what} on ours, and in {more} of {len(like)} further runs "
              f"of ours; on the original in {theirs} of {len(about) - 1} ({one} | {two})")
        if verdict == DIFFERENT:
            worst = DIFFERENT
    return worst


def recording(folder):
    """What tells a recording from every other: its records' contents, which hold their
    own times. A copy of a folder gives the same, under any name. None for a folder with
    nothing in its records: two of those are not one recording."""
    mark, held = hashlib.sha256(), False
    names = ["run.json", "steps.json"] + sorted(
        os.path.basename(p) for p in glob.glob(os.path.join(glob.escape(folder), "*.tsv")))
    for name in names:
        path = os.path.join(folder, name)
        if os.path.exists(path):
            with open(path, "rb") as f:
                content = f.read()
            if content:
                held = True
                mark.update(name.encode() + b"\0" + content + b"\0")
    return mark.hexdigest() if held else None


def twice(folders):
    """The first two folders that hold one recording, None if each is its own."""
    seen = {}
    for folder in folders:
        keys = [os.path.normcase(os.path.realpath(folder))]
        if os.path.isdir(folder):
            content = recording(folder)
            keys += [content] if content else []
        for key in keys:
            if key in seen:
                return seen[key], folder
        seen.update(dict.fromkeys(keys, folder))
    return None


def behind(about):
    """Whether a run could not keep up with its speed, or nothing shows that it did."""
    return about.get("kept up") is False or \
        bool(about.get("speed") and about.get("kept up") is not True)


def other_maps(runs, scene):
    """The maps of these runs, if they are not the scene's."""
    maps = {s[x]["map"] for steps in runs for s in steps for x in SCREENS if s.get(x)}
    return maps if maps != {map_name(scene["setup"]["map"])} else set()


def unfit(steps, about, scene, folder=None, paired=False):
    """Why a run cannot be held to the scene, None if it can: what compare() asks of
    every run it judges, asked of one that is to confirm."""
    if not about or not steps:
        return "it did not finish, or wrote no record"
    if about.get("records", 1) >= 3:
        lacking = [key for key in NEEDED if not known(about.get(key))]
        if lacking:
            return "it does not say its " + ", ".join(lacking)
    if behind(about):
        return "it could not keep up with its speed, or nothing shows that it did"
    why = untrusted(about, folder, paired) or outside_limit(about) \
        or invalid(steps, scene, about.get("other") == "bot") \
        or (folder and join_missed(folder, scene))
    if why:
        return why
    maps = other_maps([steps], scene)
    return "not the scene's map: " + ", ".join(sorted(maps)) if maps else None


def compare(one, two, more=(), name=None, calibrate=False, again=(), found=None,
            apart=()):
    """Hold a run on our server against one on the original, and more of the original's.
    To calibrate, the second is a run on the original too, made under other conditions.
    found: a dict to take what was read as different, {(step, reading): way}.
    apart: of ALIKE_RUNS, what the second run may say otherwise, being what is tried."""
    names = [one, *more, two]
    others = list(again)
    try:
        runs, about = zip(*map(load, names))
    except ValueError as error:
        print(f"valid run:    no\nNO COMPARISON: a record cannot be read: {error}")
        return NO_COMPARISON

    def refuse(why):
        print(f"valid run:    no\nNO COMPARISON: {why} ({one} | {two})")
        return NO_COMPARISON

    same = twice(names + others)    # a copy under another name is no second flight
    if same:
        return refuse(f"a run is given twice: {same[0]} | {same[1]}")
    for run, x in zip(names, about):
        if x and (why := untrusted(x, run, paired=True)):
            return refuse(f"{why} in {run}")
    for run, x in zip(names, about):    # a longer load on one server is a finding
        why = x and x.get("machine trusted") is False \
            and drawn_baseline(x, run, x.get("machine"))
        if why and "join load" in why:
            print(f"note: {run} ({x.get('server')}): {why[why.index('join load'):]}")
    mended = [run for run, x in zip(names, about) if x and x.get("mend_first_switch")]
    if mended and any(x and x.get("server") == "stock" for x in about):
        return refuse(f"{mended[0]} was flown with --mend-first-switch, which mends a defect "
                      "of the original: it is no pair against it")
    lone = any(paired_only(x, run) for run, x in zip(names, about) if x)
    if lone and len({x.get("machine") for x in about if x}) > 1:
        return refuse(f"runs of {'/'.join(PAIRED_ONLY)} count only against runs of the "
                      "same machine")
    for key in ALIKE_RUNS:
        values = {said(x, key) for x in (about[:-1] if key in apart else about)}
        if len(values) > 1:
            return refuse(f"not the same {key}: " + " | ".join(sorted(values)))
    for mod in dict.fromkeys(filter(None, (modded(x) for x in about if x))):
        print(f"modded runs, mod {mod}: what follows says nothing about the stock game")
    if any(x.get("records", 1) >= 3 for x in about):
        missing = [key for key in NEEDED if any(not known(x.get(key)) for x in about)]
        if missing:
            return refuse("a run does not say its " + ", ".join(missing))
    drawn = [x.get("no_draw") is None for x in about if x]
    if len(set(drawn)) > 1:    # no ground to refuse: see docs/guides/staged-fights.md
        print(f"note: drawn and undrawn runs are held against each other: ours was "
              f"{'drawn' if drawn[-1] else 'not drawn'}, {sum(drawn[:-1])} of "
              f"{len(drawn) - 1} runs of the original were drawn")
    # a run that is spoiled, too slow or outside its limit counts neither way: refused below
    if about[-1] and not calibrate and not behind(about[-1]) and not outside_limit(about[-1]):
        verdict = broke(about, others, one, two, lone, names[:-1])
        if verdict:
            return verdict
    if any(behind(x) for x in about if x):
        return refuse("a run could not keep up with its speed, or nothing shows that it did")
    outside = [f"{run}: {why}" for run, x in zip(names, about)
               if x and (why := outside_limit(x))]
    if outside:
        return refuse("outside its limit for speed, counts neither way: " + "; ".join(outside))
    for run, x in zip(names, about):
        if x and x.get("not judged"):
            print(f"note: {run}: in it too short a time to tell whether it kept up: "
                  + ", ".join(x["not judged"]))
    if any(about):
        unfinished = [n for n, x, steps in zip(names, about, runs) if not x or not steps]
        if unfinished:
            return refuse("the run did not finish, or wrote no record: " + ", ".join(unfinished))
    if about[0]:
        second = "stock" if calibrate else "ours"
        if [x.get("server") for x in about] != ["stock"] * (len(names) - 1) + [second]:
            return refuse("the first and the --scatter runs have to be the original's, "
                          f"the second {'the original too' if calibrate else 'ours'}")
        if name and about[0]["scene"].split()[0] != name:
            return refuse(f"these are runs of {about[0]['scene']}")
        try:
            scene = scenes.find(about[0]["scene"])
        except ValueError as error:
            return refuse(error)
    elif name:
        scene = scenes.SCENES[name][0]      # from before the scenes had versions
    else:
        return refuse("no run.json tells which scene this is; say it with --scene")
    for steps, folder in zip(runs, names):
        why = invalid(steps, scene, about[0].get("other") == "bot") \
            or join_missed(folder, scene)
        if why:
            return refuse(f"{why} in {folder}")
    maps = other_maps(runs, scene)
    if maps:
        return refuse("not the same map, or not the scene's: " + ", ".join(sorted(maps)))

    ghosts = [past_ghosts(steps, scene, x, folder)
              for steps, x, folder in zip(runs, about, names)]
    for folder, (_, notes) in zip(names, ghosts):
        for note in notes:
            print(f"known difference 'restart ghost' in {folder}: {note}")
    runs = [from_starbase(sound(with_systems(steps, folder), scene), scene, folder)
            for (steps, _), folder in zip(ghosts, names)]
    if about[-1].get("server") == "ours":
        for note in past_returns(runs[-1], runs[:-1], scene["setup"].get("limits")):
            print(f"known difference 'returner's score' (JOIN-22): {note}")
    there = compared(scene, runs)
    runs = [only(steps, there) for steps in runs]
    rules, kind = scene["steps"], KINDS.get((name or about[0]["scene"]).split()[0])
    # A tractor scene is about its beam, whatever its steps ask to be looked at.
    if (name or about[0]["scene"]).startswith("tow"):
        rules = [{**rule, "look": f"{rule['look']} beam".strip()} for rule in rules]
    if kind and any(rule["do"] == kind["do"] for rule in scene["steps"]):
        told = [announced(steps, kind) for steps in runs]
        if told[-1] is None:
            print(f"insufficient evidence: whether '{kind['do']}' was announced on ours")
            print(f"{INCONCLUSIVE}: ({one} | {two})")
            return INCONCLUSIVE
        same = [i for i, x in enumerate(told) if x == told[-1]]
        what = "announced" if told[-1] else "kept back"
        print(f"'{kind['do']}' was {what} on ours, and in {len(same) - 1} of "
              f"{len(told) - 1} runs of the original")
        if len(same) == 1:
            return refuse("the original's client did the other thing in every run")
        if 0 not in same:
            print(f"note: the original this run is paired with did the other thing and is left "
                  f"out: {one}. What follows is ours against the other originals, not this "
                  "pair; do not record it as the pair's")
        runs, names = [runs[i] for i in same], [names[i] for i in same]
        rules, done = [], set()
        for rule in scene["steps"]:
            if not told[-1] and rule["do"] in kind["kept back"] and rule["do"] not in done:
                done.add(rule["do"])
                rule = {**rule, "events": kind["kept back"][rule["do"]]}
            rules.append(rule)

    if lone:
        rules = without_shields(rules)
        runs = [even_shields(steps) for steps in runs]
    # What is known to differ is ours from the original: between two runs of the original
    # nothing is excused.
    differences = [] if calibrate else known_differences((name or about[0]["scene"]).split()[0])
    # Before grading ours: how often an original differs from the other originals.
    originals, odd = runs[:-1], 0
    picks = range(min(len(originals), 12))
    if len(originals) >= 3:
        for i in picks:
            rest = originals[:i] + originals[i + 1:]
            with contextlib.redirect_stdout(io.StringIO()):
                odd += bool(readings(grade(rules, scene.get("tolerance", {}),
                                           rest + [originals[i]], there,
                                           names[:i] + names[i + 1:-1] + [names[i]],
                                           {}, collections.Counter())))
        print(f"an original differs from the others in {odd} of {len(picks)}")
    # What is recorded as known neither needs confirming nor confirms.
    # Only for a run of ours: not where a run of the original stands in its place.
    own_game = (set() if not calibrate and about[-1].get("server") == "ours"
                and not about[-1].get("stands for ours") else None)
    mine = readings(grade(rules, scene.get("tolerance", {}), runs, there, names, {},
                          collections.Counter(), differences, [], own_game))
    if found is not None:
        found.update({key: way for key, (way, _) in mine.items()})
    confirmed = {key for key, (_, sure) in mine.items() if sure}
    for run in others:
        try:
            steps, x = load(run)
        except (OSError, ValueError) as error:
            print(f"note: {run} cannot confirm: a record cannot be read: {error}")
            continue
        unlike_runs = [k for k in ALIKE_RUNS + MAY_DIFFER + ("server", "openbc_build")
                       if said(x, k) != said(about[-1], k)] if about[0] else []
        why = (f"not the same {', '.join(unlike_runs)}" if unlike_runs else
               unfit(steps, x, scene, run, paired=lone) if about[0] else
               invalid(steps, scene, x.get("other") == "bot"))
        if not why and lone and x.get("machine") != about[-1].get("machine"):
            why = "another machine's"
        if not why:
            steps, _ = past_ghosts(steps, scene, x, run)
            steps = from_starbase(sound(with_systems(steps, run), scene), scene, run)
            steps = even_shields(steps) if lone else steps
            if kind and any(r["do"] == kind["do"] for r in scene["steps"]) \
                    and announced(steps, kind) != announced(runs[-1], kind):
                why = "announced otherwise"
        if why:
            print(f"note: {run} cannot confirm: {why}")
            continue
        theirs = readings(grade(rules, scene.get("tolerance", {}), originals + [steps],
                                there, names[:-1] + [run], {}, collections.Counter(),
                                differences, [],
                                None if own_game is None else set()))
        confirmed |= {key for key, (way, _) in mine.items()
                      if key in theirs and theirs[key][0] == way}

    first, done = None, 0
    count = {x: [0, 0] for x in ("right event", "right number", "right path",
                                 "all evidence")}
    in_groups, within, open_ones = {}, collections.Counter(), []
    for rule, parts in zip(rules, grade(rules, scene.get("tolerance", {}), runs, there, names,
                                        in_groups, within, differences, open_ones,
                                        own_game)):
        wrong, unclear = (sum((part[i] for part in parts), []) for i in (0, 1))
        for part, n in zip(parts, count.values()):
            n[0] += bool(part[0])
            n[1] += bool(part[1])
        for side in [x for x in SCREENS if rule.get("apart") and runs[-1][done].get(x)]:
            theirs, ours = (run[done][side]["scores"] for run in (runs[0], runs[-1]))
            if theirs != ours:
                print(f"          (apart, JOIN-22) {side} sees scores: original {theirs} | ours {ours}")
        done += 1
        first = first or wrong and rule["do"]
        print(("DIFFERS " if wrong else "unclear " if unclear else "same    ") + rule["do"])
        for line in wrong + ["(unclear) " + x for x in unclear]:
            print("          " + line)
    print("valid run:    yes")
    for part, (wrong, unclear) in count.items():
        print(f"{part + ':':14}" + (f"no, {wrong} steps differ" if wrong else
                                    f"unclear in {unclear} steps" if unclear else "yes"))
    few = len(names) - 1 < ORIGINALS
    if few:
        print(f"a match takes {ORIGINALS} runs of the original: give more with --scatter")
    verdict = (DIFFERENT if first else
               INCONCLUSIVE if few or any(n[1] for n in count.values()) else MATCHED)
    if verdict == DIFFERENT and not confirmed:
        verdict = TO_CONFIRM
        print(f"{len(mine)} readings differ, none confirmed: give 2 more runs with --again")
    elif verdict == DIFFERENT:
        print(f"confirmed: {len(confirmed)} of {len(mine)} readings that differ")
    if len(picks) >= 8 and odd * CHANCY > len(picks) and verdict != MATCHED and \
            not any(sure for _, sure in mine.values()):
        verdict = INCONCLUSIVE
        print("the original differs from itself too often for one run to tell: "
              "judge this scene with group_judge.py")
    # What each screen saw over the whole run, not only at the end of a step. It can
    # only take a match away.
    left = []
    unlike = world_check.against_originals(names[:-1], names[-1],
                                           compared(scene, runs, True),
                                           about[0].get("other") == "bot",
                                           world_check.kinds_of(scene), left)
    if lone:
        unlike = [x for x in unlike if not x.startswith("shields")]
    if left:
        print(f"note: left out of the world check: {len(left)} of {len(names) - 1} runs of "
              "the original, whose records have a gap: " + "; ".join(why[0] for _, why in left))
    print(f"{'world:':14}" + ("; ".join(unlike) if unlike else "yes"))
    if unlike and verdict == MATCHED:
        verdict = INCONCLUSIVE
    # The two first players' screens are compared above; a newcomer's only here, and it
    # too can only take a match away.
    unseen = newcomer_differs(runs, names, scene)
    if scene["setup"].get("dies_as_joins"):
        print(f"{'newcomer:':14}" + ("; ".join(unseen) if unseen else "yes"))
    if unseen and verdict == MATCHED:
        verdict = INCONCLUSIVE
    notes = list(in_groups.values())
    if own_game:
        judged = sorted({f"{side} of {name}" for side, name, _ in own_game})
        notes.append("DIFF-48: the place after the restart was judged by the ship's own game, "
                     f"not the original's screen ({', '.join(judged)}): no check about where "
                     "ships are can close as Matched from this comparison")
    if lone:
        notes.append(f"{about[-1].get('machine')}, same machine; shield values not compared")
        held = paired_verdict(verdict, (name or about[0]["scene"]).split()[0], scene)
        if held != verdict:
            verdict = held
            notes.append("the scene is about shields, which were not looked at: no match")
        if verdict in (DIFFERENT, TO_CONFIRM):
            notes.append("on this machine a difference is a lead: the check stays open")
    if open_ones:
        notes.append("known differences, still open: " + "; ".join(open_ones))
    if within:
        notes.append(f"{sum(within.values())} readings within the original's own spread")
    if any(world_check.untimed(n) for n in names):
        notes.append("older recording: what was seen is only known to cover what the "
                     "other records do")
    helped = sum(len(x.get("host_errors") or []) for x in about[:-1])
    if helped:
        notes.append(f"assisted: the original's host stepped over {helped} script errors")
    if any(x.get("records", 1) < AGES for x in about):
        notes.append("older recording: how old each ship's row was is not known")
    if any(about) and not all(known(x.get("client_scripts")) for x in about):
        notes.append("older recording: nothing shows the clients' scripts were the same")
    for key in MAY_DIFFER:
        values = {str(x.get(key)) for x in about}
        if len(values) > 1:
            notes.append(f"not the same {key}: " + " | ".join(sorted(values)))
    print(f"{verdict}: {len(scene['steps'])} steps"
          + (f", the first that differs is '{first}'" if first else "")
          + f", {len(names) - 1} runs of the original ({one} | {two})"
          + "".join(f"; {x}" for x in notes))
    return verdict


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("lab", nargs="?")
    ap.add_argument("--third", metavar="LAB",
                    help="another lab, whose client copy plays Gamma while Beta is still there")
    ap.add_argument("--launcher")
    ap.add_argument("--minimize", action="store_true",
                    help="keep the players' windows out of the way too")
    ap.add_argument("--own-clock", action="store_true",
                    help="let the games have Windows' own clocks (needs --launcher)")
    ap.add_argument("--link", type=int, nargs=2, metavar=("LEAST", "MOST"),
                    help="packets are this many ms late, not all equally, as on a network")
    ap.add_argument("--lose", type=float, default=0.0, metavar="PERCENT",
                    help="that many of the packets are lost, each way")
    ap.add_argument("--dup", type=float, default=0.0, metavar="PERCENT",
                    help="that many of the packets arrive twice")
    ap.add_argument("--burst", type=float, default=1.0, metavar="PACKETS",
                    help="with --lose: lost in runs of that many on average")
    ap.add_argument("--cut", type=float, nargs=2, metavar=("AT", "SECONDS"),
                    help="nothing gets through for so long, so long after the start")
    ap.add_argument("--link-seed", type=int, default=0, choices=range(len(slow_link.SEEDS)),
                    help="which recorded chances of the link; 0 is the control")
    ap.add_argument("--tap", action="store_true",
                    help="write down every packet, to wire.tsv, for wire_view.py")
    ap.add_argument("--port", type=int, default=PORT,
                    help="for tests side by side: each its own port and its own LAB")
    ap.add_argument("--lane", type=int, default=0, help="where its windows go: 0, 1, 2...")
    ap.add_argument("--bin", default=os.path.join(ROOT, "build"))
    ap.add_argument("--server", choices=("ours", "stock"), default="ours")
    ap.add_argument("--other", choices=("client", "bot"), default="client")
    ap.add_argument("--scene", choices=sorted(scenes.SCENES),
                    help="default controls; for --compare, of runs without a run.json")
    ap.add_argument("--build", default="", help="a name for this build, as its commit")
    ap.add_argument("--copy", default="client", help="the copy of the game Alpha uses")
    ap.add_argument("--manual", action="store_true",
                    help="a person plays Alpha and is told what to do (scene manual)")
    ap.add_argument("--calibrate", action="store_true",
                    help="with --compare: the second run is the original's too")
    ap.add_argument("--out")
    ap.add_argument("--compare", nargs=2, metavar="RESULTS",
                    help="hold a run of ours against one of the original. A ship's hull, shields "
                         "and systems count only when no screen reads phasers firing at it. Pulse "
                         "fire is not in what a screen tells, so readings under it DO count: see "
                         "docs/validation/README.md for the scenes this reaches")
    ap.add_argument("--scatter", nargs="+", default=[], metavar="RESULTS",
                    help="more runs on the first server, to see what it does alike every time")
    ap.add_argument("--again", nargs="+", default=[], metavar="RESULTS",
                    help="with --compare: further runs of ours, to confirm a difference")
    a = ap.parse_args()
    if a.compare:
        return 0 if compare(*a.compare, a.scatter, a.scene, a.calibrate, a.again) == MATCHED else 1
    if not a.lab or not a.out:
        ap.error("LAB and --out are needed")
    if not slow_link.possible(a.lose / 100, a.burst):
        ap.error("so much loss cannot come in runs that short: a longer --burst")
    a.scene = a.scene or "controls"
    clashes = scenes.shared_addresses(scenes.SCENES[a.scene][-1])
    if clashes:
        ap.error(f"scene {a.scene}: two on one address: " + "; ".join(sorted(set(clashes))))
    if a.other == "bot" and any(r["do"].split()[:3] == ["host", "boot", "Beta"]
                                for r in scenes.SCENES[a.scene][-1]["steps"]):
        ap.error(f"scene {a.scene} throws out Beta's game: not with --other bot")
    if a.manual:
        other = [r["do"] for r in scenes.SCENES[a.scene][-1]["steps"] if r["do"] not in ASK]
        if other or a.minimize:
            ap.error(f"a person cannot be asked to: {other}" if other else
                     "a person needs the window: leave --minimize out")
    if game_clock.SPEED != 1 and (not a.launcher or a.link or a.lose or link_faults(a) or
                                  a.manual or a.own_clock or not os.environ.get("OPENBC_NO_DRAW")):
        ap.error("a speed other than 1 needs --launcher and OPENBC_NO_DRAW, and goes "
                 "without --link, --own-clock and --manual")
    if game_clock.SPEED != 1:       # an older helper would leave the games at 1
        helper = os.path.join(os.path.dirname(os.path.abspath(a.launcher)), "openbc-clock.dll")
        with open(helper, "rb") as f:
            if b"OPENBC_GAME_SPEED" not in f.read():
                ap.error(f"{helper} is too old to run games faster")
    # before anything is made or started: our server, the original's and a link in between
    linked = a.link or a.lose or link_faults(a) or a.tap
    for port in [a.port] + ([a.port + 500] if linked else []):
        stock_lab.refuse_port(port, a.launcher)
    about = run(a)
    if about.get("games hung"):       # 4: a game hung; failed, and not flown again
        print("HUNG: " + ", ".join(about["games hung"]))
        return 4
    # 3: a run at speed that does not count and another flight might, for whoever
    # flies it to fly it again
    if about["speed"] and not limit_for(about)[1] and \
            not (about["kept up"] and about["within limit"]):
        return 3
    return 0


if __name__ == "__main__":
    sys.exit(main())
