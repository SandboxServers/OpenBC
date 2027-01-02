#!/usr/bin/env python3
"""Run separate copies of the original Bridge Commander with nobody at the PC.

Each copy is a folder with the game's files and tools/stock_pilot/Local.py in its
scripts folder. The game is started with its own options for hosting or joining,
takes orders from orders.cfg and reports through pilot.cfg (see Local.py); what it
reports is collected in a log. Windows only, like the game.

With OPENBC_NO_DRAW=64 in the environment the games draw nothing and need no graphics
card (needs --launcher, see steady_clock/no_draw.c). Started through the launcher, a
game also writes beside its log, in a .frames file, a line a second: milliseconds of game time,
pictures handed over, surfaces locked (only when drawn), turns of its loop.

    stock_lab.py LAB dedi [--system 3] [--survey 1]
    stock_lab.py LAB client [--address 127.0.0.1] [--name Stock] [--ship 3]
                            [--at "0 0 0"] [--do ram] [--target Bot]

LAB holds the folders "dedi" and "client".
"""
import argparse
import json
import math
import os
import random
import re
import shutil
import socket
import subprocess
import sys
import threading
import time

import game_clock
from game_windows import Window

HERE = os.path.dirname(os.path.abspath(__file__))
PILOT = os.path.join(HERE, "stock_pilot", "Local.py")
# Files a traced game writes into its own folder, and what each is kept as.
TRACES = {"packets.log": ".packets.trace"}
DEVICE = rb"(?m)^Display Device=[^\r\n]*"   # the setting naming what draws
MINIMIZE = bool(os.environ.get("OPENBC_MINIMIZE"))    # the players' windows too


def minimized(asked=True):
    """Whether a check that would minimize its players' windows does: not where the
    machine's owner is to see them (OPENBC_SHOW)."""
    return asked and not os.environ.get("OPENBC_SHOW")


# No window minimized, the host's neither: a drawn game that is, does not get on at the
# main menu (no tick, so no press) and a drawn host does not answer the search for it.
SHOWN = False


def fine_time(fields):
    """A drawn game that went through the main menu reckons in single precision from
    then on: the time of its pilot's lines moves in steps of 128 s. Such a line gets
    the time it was read instead, a fraction of a second late."""
    try:
        if float(fields[1]) % 128 == 0:
            fields[1] = "%.3f" % game_clock.now()
    except ValueError:
        pass


def numbers(texts):
    """Those texts as numbers, or None if one of them is none: the game writes "-1.#IO"
    or "-1.#IND" for a value it has lost."""
    try:
        found = [float(t) for t in texts]
    except ValueError:
        return None
    return found if all(math.isfinite(x) for x in found) else None


FIRST_WINDOW = 0        # the place of a test's first window, when several run at once


def hold(folder, name="lab.lock"):
    """Take a game folder for one game: the pilot's orders and reports are files in it,
    so two games there drive each other. Returns the open lock file; the system lets it
    go when the file is closed, also when the process that held it dies."""
    lock = open(os.path.join(folder, name), "a+b")
    try:
        lock.seek(0)
        if os.name == "nt":
            import msvcrt
            msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
        else:
            import fcntl
            fcntl.flock(lock.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        lock.close()
        raise RuntimeError(f"{folder}: a game is running there already")
    return lock


def start_with_us(command, **how):
    """Start a program that does not outlive this one, nor does what it starts itself: a
    game left over would go on in a folder whose lock is free again. Returns the process
    and what to close when it has ended; on Windows a job that ends all in it when the last
    handle on it goes, as it does when this program is killed."""
    if os.name != "nt":                 # only the tests run here
        return subprocess.Popen(command, **how), None
    import ctypes
    from ctypes import wintypes

    class Limits(ctypes.Structure):     # JOBOBJECT_EXTENDED_LIMIT_INFORMATION
        _fields_ = [("times", ctypes.c_int64 * 2), ("flags", wintypes.DWORD),
                    ("sizes", ctypes.c_size_t * 2), ("active", wintypes.DWORD),
                    ("affinity", ctypes.c_size_t), ("classes", wintypes.DWORD * 2),
                    ("io", ctypes.c_uint64 * 6), ("memory", ctypes.c_size_t * 4)]

    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.CreateJobObjectW.restype = wintypes.HANDLE
    kernel.CreateJobObjectW.argtypes = (ctypes.c_void_p, wintypes.LPCWSTR)
    kernel.SetInformationJobObject.argtypes = (wintypes.HANDLE, ctypes.c_int,
                                               ctypes.c_void_p, wintypes.DWORD)
    kernel.AssignProcessToJobObject.argtypes = (wintypes.HANDLE, wintypes.HANDLE)
    kernel.CloseHandle.argtypes = (wintypes.HANDLE,)
    resume = ctypes.WinDLL("ntdll").NtResumeProcess
    resume.argtypes = (wintypes.HANDLE,)

    job = kernel.CreateJobObjectW(None, None)
    limits = Limits(flags=0x2000)                           # kill on job close
    if not job or not kernel.SetInformationJobObject(job, 9, ctypes.byref(limits),
                                                     ctypes.sizeof(limits)):
        why = ctypes.WinError(ctypes.get_last_error())
        if job:
            kernel.CloseHandle(job)
        raise why
    process = None
    try:
        # It waits until it is in the job, or what it starts at once would not be.
        process = subprocess.Popen(command, creationflags=0x4, **how)  # suspended
        if not kernel.AssignProcessToJobObject(job, int(process._handle)) or \
                resume(int(process._handle)):
            raise ctypes.WinError(ctypes.get_last_error())
    except BaseException:
        if process:
            process.kill()      # it may not be in the job yet
        kernel.CloseHandle(job)
        raise
    def let_go():
        kernel.CloseHandle(job)
    let_go.job = job
    return process, let_go


def job_memory(job):
    """The memory of all that runs in a job of start_with_us, in bytes: "commit" (what it
    has of the page file) and "working" (what of it is in memory); where Windows will
    not say, text naming the step that failed and its error."""
    import ctypes
    from ctypes import wintypes

    class Ids(ctypes.Structure):        # JOBOBJECT_BASIC_PROCESS_ID_LIST
        _fields_ = [("assigned", wintypes.DWORD), ("listed", wintypes.DWORD),
                    ("ids", ctypes.c_size_t * 64)]

    class Memory(ctypes.Structure):     # PROCESS_MEMORY_COUNTERS_EX
        _fields_ = [("cb", wintypes.DWORD), ("faults", wintypes.DWORD)] + \
                   [(x, ctypes.c_size_t) for x in "abcdefghi"]

    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.QueryInformationJobObject.argtypes = (wintypes.HANDLE, ctypes.c_int,
                                                 ctypes.c_void_p, wintypes.DWORD,
                                                 ctypes.c_void_p)
    kernel.OpenProcess.restype = wintypes.HANDLE
    kernel.K32GetProcessMemoryInfo.argtypes = (wintypes.HANDLE, ctypes.c_void_p,
                                               wintypes.DWORD)
    kernel.CloseHandle.argtypes = (wintypes.HANDLE,)
    ids = Ids()
    if not kernel.QueryInformationJobObject(job, 3, ctypes.byref(ids), ctypes.sizeof(ids),
                                            None):
        return f"job not listed, error {ctypes.get_last_error()}"
    commit = working = 0
    why = f"{ids.listed} processes in the job"
    for pid in ids.ids[:ids.listed]:
        handle = kernel.OpenProcess(0x1000, False, pid)     # limited query
        if not handle:
            why += f", open error {ctypes.get_last_error()}"
            continue
        memory = Memory(cb=ctypes.sizeof(Memory))
        if kernel.K32GetProcessMemoryInfo(handle, ctypes.byref(memory), memory.cb):
            commit += memory.g                              # PagefileUsage
            working += memory.b                             # WorkingSetSize
        else:
            why += f", read error {ctypes.get_last_error()}"
        kernel.CloseHandle(handle)
    return {"commit": commit, "working": working} if commit or working else why


def capturing(launcher):
    """Whether the games are to keep the step trace and the packet log: a file
    data/capture.on among the programs, which a farm sends on with them, or the
    two variables."""
    if launcher and os.path.exists(os.path.join(os.path.dirname(os.path.abspath(launcher)),
                                                "data", "capture.on")):
        return True
    return os.environ.get("OPENBC_PILOT_TRACE") == "1" \
        or bool(os.environ.get("OPENBC_PACKET_LOG"))


STARTS = {}     # game -> where its clock began, each time it was started (clock_start)


def applied_start(text):
    """Where the helper begins the clock for this text: openbc_game_start of
    steady_clock/game_start.h, which takes 60000 for what it cannot use."""
    text = str(text)
    if not text or len(text) > 11 or text.strip("0123456789") or int(text) > 600000:
        return 60000
    return max(int(text), 60000)


def clock_start(launcher, game):
    """The milliseconds at which this game's clock is to begin, None for the helper's
    own 60000. OPENBC_GAME_START names them for every game. Else a file data/start.draw
    among the programs, which a farm sends on with them, has them drawn, each game its
    own; a run is repeated by writing into it what its run.json says under
    "game start ms", which is what the helper applies (applied_start). None, and nothing
    recorded, where the game keeps Windows' own clocks."""
    # as clock_dll.c reads it: one character, whatever it is
    if len(os.environ.get("OPENBC_CLOCK_KEEP_ALL", "")) == 1:
        return None
    given = os.environ.get("OPENBC_GAME_START")
    if not given:
        asked = launcher and os.path.join(os.path.dirname(os.path.abspath(launcher)),
                                          "data", "start.draw")
        if not asked or not os.path.exists(asked):
            return None
        with open(asked, encoding="utf-8") as f:
            text = f.read().strip()
        again = json.loads(text).get(game, []) if text else []
        turn = len(STARTS.get(game, []))
        given = again[turn] if turn < len(again) else \
            random.SystemRandom().randint(60000, 600000)
    at = applied_start(given)
    STARTS.setdefault(game, []).append(at)
    return at


class StockGame:
    """One running copy of the game."""

    # Held while an action gets its number and the orders are written: a scene's
    # "later" gives one from a timer, beside the foreground, through the same file.
    ordering = threading.RLock()

    def __init__(self, folder, options, log, launcher=None, settings=None, box=None, **orders):
        self.folder = os.path.abspath(folder)
        self.exe = os.path.join(self.folder, "stbc.exe")
        self.options = options
        self.launcher = os.path.abspath(launcher) if launcher else None
        self.orders = orders
        self.box = box                  # what its join screen's password box holds
        self.settings = settings or {}  # lines of options.cfg for as long as it runs
        self.were = {}
        self.log = open(log, "w", encoding="utf-8")
        self.role = os.path.basename(self.folder)
        self.frames = os.path.abspath(os.path.splitext(log)[0] + ".frames")
        self.device = None              # the setting to put back, of a game not drawn
        self.track = open(os.path.splitext(log)[0] + ".tsv", "w", encoding="utf-8")
        self.track.write("wall_ms\tsource\tkind\tship_id\tname\tclass\tx\ty\tz\t"
                         "speed\thull\tshields\tsubsystems\tdetail\n")
        self.shown = {}             # the ship lines whose parts are still to come
        self.lost = []              # the ships shown at a place that is no number
        self.lines = []             # every line reported, split at the tabs
        self.next = 0
        self.missed = False         # lines left the file before they were read
        self.dropped = 0            # how many
        self.handed = 0             # lines poll() has handed to its caller
        self.reading = threading.RLock()
        self.reader = None
        self.reader_failed = None   # the first thing the reader beside the flight raised
        self.seen = None            # the pilot's file's time and size when last read
        self.acts = 0
        self.process = None
        # The players side by side. The host has nothing to show but its messages.
        slot = 1 if self.role == "client2" else 0
        self.what = ("Host" if self.role == "dedi" else
                     f"Player {options[options.index('-Name') + 1]}")
        self.window = Window(self.exe, FIRST_WINDOW + slot, self.what,
                             minimize=not SHOWN and (self.role == "dedi" or MINIMIZE),
                             behind=SHOWN)
        self.together = [self]          # the games to listen to while waiting for one
        if self.role == "dedi":
            self.doing("running", "ORIGINAL")

    def doing(self, text, server=None):
        """Say in the title of its window on whose server this copy is, and what it does."""
        self.window.title = " | ".join(([f"{server} SERVER"] if server else [])
                                       + [self.what, text])

    def __enter__(self):
        self.lock = hold(self.folder)
        try:
            self.begin()
        except BaseException:           # no __exit__ follows: the folder is free again
            try:
                self.put_back()
            finally:
                self.lock.close()
            raise
        self.keep_reading()
        return self

    def begin(self):
        for name in ("pilot.cfg", "orders.cfg") + tuple(TRACES):
            path = os.path.join(self.folder, name)
            for wait in range(100):     # the game before may still be closing
                try:
                    if os.path.exists(path):
                        os.remove(path)
                    break
                except PermissionError:
                    if wait == 99:
                        raise
                    time.sleep(0.2)
        # The game keeps every setting it knows, ours too, in its own file.
        path = os.path.join(self.folder, "options.cfg")
        with open(path, "rb") as f:
            options = f.read()
        with open(path, "wb") as f:
            f.write(re.sub(rb"\[Pilot [^\]]*\]\r?\n(?:[^\[\r\n][^\n]*\n|\r?\n)*", b"",
                           options))
        # the original's server alone draws into nothing at this pace: a machine's setting
        held = os.environ.get("OPENBC_HOST_PICTURES") if self.role == "dedi" else None
        if held or os.environ.get("OPENBC_NO_DRAW"):
            if not self.launcher:
                raise RuntimeError("a game that draws nothing needs the launcher")
            found = re.search(DEVICE, options)
            self.device = found and found.group()
        if self.orders.get("join") and "-Name" in self.options:
            with open(path, "rb") as f:
                named = with_player_name(f.read(),
                                         self.options[self.options.index("-Name") + 1])
            write_whole(path, named)
        if self.box is not None:
            with open(path, "rb") as f:
                boxed = with_password(f.read(), self.box)
            write_whole(path, boxed)
        if self.settings:
            self.were = set_options(path, self.settings)
        shutil.copy(PILOT, os.path.join(self.folder, "scripts"))
        if capturing(self.launcher):
            self.orders.update(trace=1, often=1)
        self.order()
        self.crashed_before = self.reports()
        environment = dict(os.environ, __COMPAT_LAYER="RunAsInvoker DWM8And16BitMitigation")
        start = [self.launcher] if self.launcher else []
        if self.launcher:
            environment["OPENBC_FRAME_LOG"] = self.frames
            if held:
                environment["OPENBC_NO_DRAW"] = held
            at = clock_start(self.launcher, self.what)
            if at is not None:
                environment["OPENBC_GAME_START"] = str(at)
            if capturing(self.launcher):
                environment["OPENBC_PACKET_LOG"] = "packets.log"     # one to a copy
        self.process, self.let_go = start_with_us(start + [self.exe] + self.options,
                                                  cwd=self.folder, env=environment)
        self.began = time.monotonic()

    def keep_reading(self):
        """A pilot's file holds its last lines only, and closing or starting another game
        holds whoever runs the flight for many seconds: read beside it."""
        self.stop = threading.Event()

        def read():
            while not self.stop.wait(0.05):   # a busy host turns its ring over in 0.2 s
                try:
                    self.collect(changed_only=True)
                except Exception as e:      # it reads on: the flight's own waits do too
                    if not self.reader_failed:
                        self.reader_failed = repr(e)
                        print(f"LOG READER: {self.what}: {e!r}", flush=True)

        self.reader = threading.Thread(target=read, daemon=True)
        self.reader.start()

    def __exit__(self, *_):
        self.ended = time.monotonic()
        try:
            if self.reader:
                self.stop.set()
                self.reader.join()
                self.reader = None
            self.poll()         # what was reported last
            if self.dropped:
                print(f"LOG GAP: {self.what}: {self.dropped} lines of its pilot were lost",
                      flush=True)
        finally:                # whatever that brings, the game is not left running
            self.end()

    def end(self):
        # The launcher waits for the game: end it with everything it started.
        if os.name == "nt":
            subprocess.run(["taskkill", "/T", "/F", "/PID", str(self.process.pid)],
                           capture_output=True, check=False)
        else:               # only the tests run here, and have no launcher in between
            self.process.kill()
        self.process.wait()
        if getattr(self, "let_go", None):
            self.let_go()
        try:
            self.keep_device()
            self.put_back()
        finally:                # the game has ended, whatever becomes of its settings
            try:
                self.keep_traces()      # before the folder is another runner's to use
            finally:
                if getattr(self, "lock", None):
                    self.lock.close()
                self.log.close()
                self.track.close()

    def keep_traces(self):
        """What a traced game added to, beside its log: alpha.log, alpha.steps.trace."""
        for name, kind in TRACES.items():
            path = os.path.join(self.folder, name)
            for wait in range(100):     # the game may not have let go of it yet
                try:
                    if os.path.exists(path):
                        os.replace(path, path + ".kept")
                    # also what an earlier try renamed and could not move
                    if os.path.exists(path + ".kept"):
                        shutil.move(path + ".kept", os.path.splitext(self.log.name)[0] + kind)
                    break
                except PermissionError:
                    if wait == 99:
                        print(f"kept in the game's folder, still held: {path}")
                        break
                    time.sleep(0.2)

    def put_back(self):
        """The lines set for this game, as they were; the rest is the game's to write."""
        if self.were:
            set_options(os.path.join(self.folder, "options.cfg"), self.were, self.settings)
            self.were = {}

    def keep_device(self):
        """A game not drawn saves the stand-in as its display device: put ours back."""
        if not self.device:
            return
        path = os.path.join(self.folder, "options.cfg")
        with open(path, "rb") as f:
            options = f.read()
        with open(path, "wb") as f:
            f.write(re.sub(DEVICE, lambda _: self.device, options))

    def reports(self):
        """Crash reports in the game's folder. It writes them itself, unseen."""
        path = os.path.join(self.folder, "stbc.RPT")
        if not os.path.exists(path):
            return 0
        with open(path, encoding="utf-8", errors="replace") as f:
            return f.read().count("Exception code")

    def crashes(self):
        return self.reports() - self.crashed_before

    def keep_reports(self, path):
        """Copy this game's own crash reports to path, without those of earlier games in
        the same folder (a game that ran there after it is in both files). True if it wrote any: where it went wrong is told only there, and
        the folder is laid out anew for the next flight."""
        try:
            with open(os.path.join(self.folder, "stbc.RPT"), encoding="utf-8",
                      errors="replace") as f:
                blocks = re.split(r"^(?=//={10,})", f.read(), flags=re.M)
            new = [b for b in blocks if "Exception code" in b][self.crashed_before:]
            if new:
                with open(path, "w", encoding="utf-8") as f:
                    f.write("".join(new))
            return bool(new)
        except OSError:
            return False        # a flight is not lost for it

    def order(self, **changes):
        """Give orders; the pilot reads them once a second."""
        with self.ordering:
            self.orders.update(changes)
            text = "[Pilot Orders]\n"
            text += "".join(f"{k}={v}\n" for k, v in self.orders.items()) + "\n\n"
            path = os.path.join(self.folder, "orders.cfg")
            with open(path + ".new", "w", encoding="latin-1") as f:
                f.write(text)
            for _ in range(50):
                try:
                    os.replace(path + ".new", path)
                    return
                except PermissionError:     # the game is reading it
                    time.sleep(0.02)
            raise RuntimeError("cannot write orders.cfg")

    def give(self, what):
        """Order one action under the next number, without waiting for it. Gives that
        number."""
        with self.ordering:
            self.acts += 1
            self.order(act=f"{self.acts} {what}")
            return self.acts

    def act(self, what, seconds=8):
        """Have the pilot do one thing (see Act in Local.py) and say how it went."""
        seen = len(self.lines)
        self.give(what)
        done = self.wait(lambda f: f[2] == "act" and f[3] == what and
                         f in self.lines[seen:], seconds)
        return done[4] if done else "no answer"

    def last(self, kind, name=None):
        """The newest line of a kind, about a ship if one is named."""
        for f in reversed(self.lines):
            if f[2] == kind and (name is None or f[3] == name):
                return f
        return None

    def note_lost(self, ship, known):
        """A ship whose place or speed is no number is noted, with the time of the first
        and the last such line and of the first good one after them."""
        now = [e for e in self.lost if e["id"] == ship[4] and e["well again"] is None]
        if known:
            for entry in now:
                entry["well again"] = float(ship[1])
        elif now:
            now[0]["until"], now[0]["lines"] = float(ship[1]), now[0]["lines"] + 1
        else:
            self.lost.append({"ship": ship[3], "id": ship[4], "from": float(ship[1]),
                              "until": float(ship[1]), "lines": 1, "well again": None,
                              "first": ship[6:12]})
            print(f"NO NUMBER: {self.role} shows {ship[3]} at {' '.join(ship[6:9])}, "
                  f"speed {' '.join(ship[9:12])}, at {ship[1]}", flush=True)

    def track_line(self, f):
        """The same table as openbc-server --track and openbc-bot --track write."""
        if f[2] == "ship":
            self.shown[f[4]] = (f, [])
            self.note_lost(f, numbers(f[6:12]) is not None)
        if f[2] != "parts" or f[3] not in self.shown:
            return
        ship, parts = self.shown[f[3]]
        parts += [p for p in f[5].split("|") if p]
        if f[4] != "1":
            return
        ids = f"0x{int(ship[4]) & 0xFFFFFFFF:08X}"
        if numbers(ship[6:12]) is None:
            return                  # noted, and the log has the line as it came
        speed = sum(float(v) ** 2 for v in ship[9:12]) ** 0.5
        self.track.write("\t".join(
            [str(round(float(ship[1]) * 1000)), "stock:" + self.role, "ship", ids,
             ship[3], "-", *ship[6:9], f"{speed:.2f}", ship[12].replace("*", "100"),
             ship[13] or "-", "|".join(parts).replace("*", "100"), "-"]) + "\n")

    def poll(self):
        """Collect what was reported since the last call."""
        self.window.update()
        with self.reading:
            self.collect()
            new = self.lines[self.handed:]
            self.handed += len(new)
        return new

    def collect(self, changed_only=False):
        """Read the pilot's file into self.lines and the log; safe from two threads.
        changed_only: not if its time and size are those of the last reading."""
        with self.reading:
            try:
                now = os.stat(os.path.join(self.folder, "pilot.cfg"))
                now = (now.st_mtime_ns, now.st_size)
            except OSError:
                return
            if changed_only and now == self.seen:
                return
            self.seen = now             # from before the reading: a later save shows
            found = self.held()
            if found and min(found) > self.next:
                time.sleep(0.05)        # read again: a file half written looks like a gap
                found = {**found, **self.held()}    # the file may have moved on since
            if found and min(found) > self.next:
                self.dropped += min(found) - self.next
                self.next = min(found)      # more came than the file holds
                self.missed = True
            while self.next in found:
                fine_time(found[self.next])
                self.lines.append(found[self.next])     # kept, whatever a write raises
                self.log.write("\t".join(found[self.next]) + "\n")
                self.track_line(found[self.next])
                self.next += 1
            self.log.flush()
            self.track.flush()

    def held(self):
        """{number: fields} of the lines the pilot's file holds now."""
        try:
            with open(os.path.join(self.folder, "pilot.cfg"), encoding="latin-1") as f:
                text = f.read()
        except OSError:
            return {}
        found = {}
        # The game may be writing the file just now: a line without its end waits.
        for line in text.partition("[Pilot Log]")[2].split("\n")[:-1]:
            if line.startswith("["):
                break
            fields = line.partition("=")[2].split("\t")
            if line.startswith("L") and fields[0].isdigit() and len(fields) > 2:
                found[int(fields[0])] = fields
        return found

    def wait(self, test, seconds, clock=game_clock.now):
        """Wait for a reported line that passes a test, for so much of the games' time."""
        end = clock() + seconds
        seen = 0
        while clock() < end and self.process.poll() is None:
            for game in self.together:  # a pilot's file only holds its last lines
                game.poll()
            count = len(self.lines)     # more may come while these are looked at
            for line in self.lines[seen:count]:
                if test(line):
                    return line
            seen = count
            game_clock.sleep(0.25)
        return None

    def in_state(self, name):
        """Whether the last state it has reported is this one. Does not wait."""
        for game in self.together:
            game.poll()
        states = [f[3] for f in self.lines if f[2] == "state"]
        return bool(states) and states[-1].startswith(name)

    def state(self, name, seconds):
        # Mostly for a game to start or load, which is not done sooner at speed.
        me = (self.options[self.options.index("-Name") + 1]
              if "-Name" in self.options else None)

        def said(f):
            if f[2] == "state":
                return f[3].startswith(name)
            # A state is said once, and a burst of lines can push it out of the file
            # before it is read. A game that has lost lines and tells where its own
            # live ship is, is flying. (Two of one name cannot be told apart here.)
            return (name == "flying" and self.missed and f[2] == "ship"
                    and f[3] == me and f[14] == "0")

        return self.wait(said, seconds, clock=time.time)


GAME_PORT = 22101       # the original's own; only the launcher can give it another


def port_taken(port):
    """Is this UDP port held by anyone on this PC, at whatever address?"""
    for address in ("0.0.0.0", "127.0.0.1"):
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            if hasattr(socket, "SO_EXCLUSIVEADDRUSE"):      # else Windows shares it
                s.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
            try:
                s.bind((address, port))
            except OSError:
                return True
    return False


def refuse_port(port, launcher):
    """A run does not start where its players would reach somebody else's server: with
    its port held, or with a port of its own that nothing tells the games."""
    if port != GAME_PORT and not launcher:
        raise SystemExit(f"port {port} needs --launcher: without it the games use "
                         f"{GAME_PORT}")
    if port_taken(port):
        raise SystemExit(f"port {port} is taken on this PC: nothing is started")


def dedi(lab, log, launcher=None, system=3, mission="Mission1", password=None, **orders):
    refuse_port(int(os.environ.get("OPENBC_GAME_PORT") or GAME_PORT), launcher)
    return StockGame(os.path.join(lab, "dedi"),
                     ["-Dedicated", "-Mission", mission]
                     + (["-Password", password] if password else []),
                     log, launcher, system=system, **orders)


def server_words(defaults, more):
    """The defaults of our server's command line, then `more`, without the defaults whose
    option `more` gives itself: the server refuses one given twice with two values."""
    out, at = [], 0
    while at < len(defaults):
        word = defaults[at]
        takes = (word.startswith("-") and at + 1 < len(defaults)
                 and not defaults[at + 1].startswith("--"))
        if not (takes and word in more and word != "--master"):
            out += defaults[at:at + 1 + takes]
        at += 1 + takes
    return out + list(more)


def write_whole(path, data):
    """The file with these bytes, in one step: it is never left cut short."""
    with open(path + ".new", "wb") as f:
        f.write(data)
    os.replace(path + ".new", path)


def with_player_name(options, name):
    """options.cfg with this player's name. A game joining through the menus takes it from
    there, not from -Name, and a farm's copy of the game comes without it."""
    return with_option(options, b"Player Name-", name.encode("utf-16-le"))


def with_password(options, word):
    """options.cfg with this in the join screen's password box, which the menu fills from
    here. The game writes an empty one as one null character."""
    return with_option(options, b"Password-", word.encode("utf-16-le") or b"\0\0")


def with_option(options, key, value):
    """options.cfg with this line under [Multiplayer Options], in place of any before."""
    line = key + value + b"\r\n"
    found = re.search(rb"(?m)^" + re.escape(key) + rb"[^\n]*\n", options)
    if found:
        return options[:found.start()] + line + options[found.end():]
    head = re.search(rb"(?m)^\[Multiplayer Options\]\r?\n", options)
    if head:
        return options[:head.end()] + line + options[head.end():]
    return options + b"[Multiplayer Options]\r\n" + line


def set_options(path, settings, wrote=None):
    """Set lines of a game's options file, each named by what it begins with, and say what
    they held. Every line has to be there once; else the file is left as it was.
    With wrote, what was set before: a line still holding exactly that is replaced as a
    whole, even where a byte of it is that of a line's end."""
    with open(path, "rb") as f:
        data = f.read()
    were = {}
    for start, value in settings.items():
        line = rb"(?m)^(" + re.escape(start) + rb")([^\r\n]*)"
        found = re.findall(line, data)
        if len(found) != 1:
            raise ValueError(f"{path}: {len(found)} lines begin with {start!r}")
        were[start] = found[0][1]
        if wrote and start in wrote:
            exact = rb"(?m)^(" + re.escape(start) + rb")" + re.escape(wrote[start]) \
                    + rb"(?=\r\n|\n|\Z)"
            if len(re.findall(exact, data)) == 1:
                data = re.sub(exact, lambda m, value=value: m.group(1) + value, data)
                continue
        data = re.sub(line, lambda m, value=value: m.group(1) + value, data)
    write_whole(path, data)
    return were


def client(lab, log, launcher=None, address="127.0.0.1", name="Stock", copy="client",
           password=None, **orders):
    return StockGame(os.path.join(lab, copy),
                     ["-Client", "-IP", address, "-Name", name]
                     + (["-Password", password] if password else []), log, launcher,
                     **orders)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("lab")
    parser.add_argument("role", choices=("dedi", "client"))
    parser.add_argument("--log", default="stock.log")
    parser.add_argument("--launcher", help="openbc-play.exe")
    parser.add_argument("--seconds", type=float, default=60)
    parser.add_argument("--system", type=int, default=3)
    parser.add_argument("--mission", default="Mission1", help="Mission2 or 3 for teams")
    parser.add_argument("--time", type=int, default=-1, help="minutes; -1: no limit")
    parser.add_argument("--frags", type=int, default=-1, help="kills; -1: no limit")
    parser.add_argument("--survey", type=int, default=0)
    parser.add_argument("--cells", default="", help="grid for --survey 2")
    parser.add_argument("--rays", type=int, default=0,
                        help="lines across a ship when --survey 2 finds its box (40)")
    parser.add_argument("--points", action="store_true",
                        help="for --survey 2: also a point of the hull in every cell it fills")
    parser.add_argument("--often", type=int, default=0)
    parser.add_argument("--address", default="127.0.0.1")
    parser.add_argument("--name", default="Stock")
    parser.add_argument("--ship", type=int, help="client: species (3); --survey 2: the first ship")
    parser.add_argument("--at", default="0 0 0")
    parser.add_argument("--do", default="hold")
    parser.add_argument("--target", default="nearest")
    a = parser.parse_args()
    if a.role == "dedi":
        game = dedi(a.lab, a.log, a.launcher, a.system, a.mission, survey=a.survey, cells=a.cells,
                    **({"rays": a.rays} if a.rays else {}),
                    **({"points": 1} if a.points else {}),
                    **({"ship": a.ship} if a.ship else {}),
                    often=a.often, time=a.time, frags=a.frags)
    else:
        game = client(a.lab, a.log, a.launcher, a.address, a.name,
                      ship=a.ship or 3, at=a.at, do=a.do, target=a.target)
    game.doing({0: "running", 1: "measuring ships", 2: "measuring hull shapes",
                3: "watching ships and torpedoes"}.get(a.survey, "running")
               + f", {a.seconds:.0f} s", "ORIGINAL" if a.role == "dedi" else None)
    with game:
        end = time.time() + a.seconds
        while time.time() < end and game.process.poll() is None:
            for line in game.poll():
                print("\t".join(line), flush=True)
            time.sleep(0.25)
    return 0


if __name__ == "__main__":
    sys.exit(main())
