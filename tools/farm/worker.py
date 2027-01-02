"""The worker: on a machine that lends its spare time. It asks the scheduler for jobs,
fetches what a job names by hash, flies it with our own runner and sends the recording
back. It opens no port. Everything it has is in one folder; deleting the folder removes it.

It runs what its scheduler sends, so whoever holds worker.key and can answer at the
scheduler's address can run programs as this user.
"""
import concurrent.futures
import ctypes
import glob
import io
import hashlib
import json
import os
import socket
import pathlib
import platform
import shutil
import subprocess
import sys
import threading
import time
import urllib.request
import zipfile

import lane
import quiet
import telemetry
import wire

SHARED_FILES = ("stbc.exe", "mss32.dll", "binkw32.dll")
AT_ONCE = 3             # requests for the game at the same time
BOT_SEATS = 70          # fights of bots count from here: no lab, port 22600 + seat
BOTS = 2                # of them at once, unless worker.json says otherwise
AGAIN_WITHIN = 3600     # seconds: a try that fails after longer than this is not flown again
THIRD_SEATS = 100       # a seat's second lab, for a third client: its number and this
MOST = 32               # fights at once: the farm's labs are first_lab .. first_lab+31


class Refused(Exception):
    pass


# Windows and its ways. On other systems the games do not run; the rest does, for tests.

def with_console(argv):
    """The runner under python.exe where the worker itself runs under pythonw.exe. pythonw
    has no console, so each console program a runner starts would open one of its own, which
    Windows hands to the user's terminal: it grew by gigabytes in a few days. Under
    python.exe, started without a window, they all share one hidden console."""
    head, name = os.path.split(argv[0])
    plain = os.path.join(head, "python.exe")
    if name.lower() == "pythonw.exe" and os.path.isfile(plain):
        return [plain, *argv[1:]]
    return argv


class Tree:
    """Processes that are ended together, and when this program ends, however it ends."""

    def __init__(self):
        self.handle = None
        if os.name != "nt":
            return
        from ctypes import wintypes
        k = ctypes.WinDLL("kernel32", use_last_error=True)
        k.CreateJobObjectW.restype = wintypes.HANDLE
        k.CreateJobObjectW.argtypes = [ctypes.c_void_p, wintypes.LPCWSTR]
        k.SetInformationJobObject.argtypes = [wintypes.HANDLE, ctypes.c_int,
                                              ctypes.c_void_p, wintypes.DWORD]
        k.AssignProcessToJobObject.argtypes = [wintypes.HANDLE, wintypes.HANDLE]
        k.TerminateJobObject.argtypes = [wintypes.HANDLE, wintypes.UINT]
        k.GetCurrentProcess.restype = wintypes.HANDLE
        k.CloseHandle.argtypes = [wintypes.HANDLE]

        class Basic(ctypes.Structure):
            _fields_ = [("process_time", ctypes.c_int64), ("job_time", ctypes.c_int64),
                        ("flags", wintypes.DWORD), ("min_set", ctypes.c_size_t),
                        ("max_set", ctypes.c_size_t), ("active", wintypes.DWORD),
                        ("affinity", ctypes.c_size_t), ("priority", wintypes.DWORD),
                        ("scheduling", wintypes.DWORD)]

        class Extended(ctypes.Structure):
            _fields_ = [("basic", Basic), ("io", ctypes.c_uint64 * 6),
                        ("process_memory", ctypes.c_size_t), ("job_memory", ctypes.c_size_t),
                        ("peak_process", ctypes.c_size_t), ("peak_job", ctypes.c_size_t)]

        self.k = k
        self.handle = k.CreateJobObjectW(None, None)
        limit = Extended()
        limit.basic.flags = 0x2000          # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        if not k.SetInformationJobObject(self.handle, 9, ctypes.byref(limit),
                                         ctypes.sizeof(limit)):
            raise ctypes.WinError(ctypes.get_last_error())

    def add(self, process=None):
        """A process just started, or with none this one and all it will start."""
        if self.handle:
            handle = int(process._handle) if process else self.k.GetCurrentProcess()
            if not self.k.AssignProcessToJobObject(self.handle, handle) and process is None:
                raise ctypes.WinError(ctypes.get_last_error())

    def kill(self, process):
        if self.handle:
            self.k.TerminateJobObject(self.handle, 1)
            self.k.CloseHandle(self.handle)
            self.handle = None
        else:
            try:
                os.killpg(process.pid, 9)
            except (ProcessLookupError, PermissionError):
                pass
        process.wait()


SPARE_PORTS = range(22700, 22800)


STARTUP_MOVIES = ("paramount", "activision", "tg", "bclogo", "opening")


def startup_movie(rel):
    """Whether this file of a game is one of the videos it starts with."""
    parts = rel.lower().split("/")
    return parts[1:-1] == ["data", "movies"] and \
        parts[-1] in [x + ".bik" for x in STARTUP_MOVIES]


def unvoice(folder):
    """Take the videos a game starts with out of the copies in this lab."""
    for where in glob.glob(os.path.join(glob.escape(folder), "*", "[Dd]ata", "[Mm]ovies", "*")):
        if startup_movie(os.path.relpath(where, folder).replace(os.sep, "/")):
            wire.remove(where)


def under_wine():
    """Whether this Windows Python runs under Wine or Proton."""
    return os.name == "nt" and hasattr(ctypes.windll.ntdll, "wine_get_version")


def end_leftovers(folder):
    """End every process whose program lies in this folder of ours: a game that outlived
    its fight. Returns their names.

    Not under Wine: the seats' programs are hard links to one file, and Wine can name
    another seat's path for a process, so that every fight's games were ended with one
    seat's. A game left there only holds a port, and each try takes a free one."""
    if under_wine():
        return []
    under = os.path.normcase(os.path.abspath(folder)) + os.sep
    ended = []
    if os.name != "nt":
        for entry in glob.glob("/proc/[0-9]*"):
            try:
                if os.path.normcase(os.readlink(entry + "/exe")).startswith(under):
                    os.kill(int(os.path.basename(entry)), 9)
                    ended.append(os.path.basename(entry))
            except OSError:
                pass
        return ended
    from ctypes import wintypes
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.OpenProcess.restype = wintypes.HANDLE
    k.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    k.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD,
                                             wintypes.LPWSTR, ctypes.c_void_p]
    k.TerminateProcess.argtypes = [wintypes.HANDLE, wintypes.UINT]
    k.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
    k.CloseHandle.argtypes = [wintypes.HANDLE]
    pids = (wintypes.DWORD * 8192)()
    size = wintypes.DWORD()
    if not ctypes.WinDLL("psapi").EnumProcesses(pids, ctypes.sizeof(pids), ctypes.byref(size)):
        return ended
    for pid in pids[:size.value // 4]:
        # to ask its path, to end it, and to wait until it has
        handle = k.OpenProcess(0x1000 | 0x0001 | 0x100000, False, pid)
        if not handle:
            continue
        name, length = ctypes.create_unicode_buffer(1024), wintypes.DWORD(1024)
        if k.QueryFullProcessImageNameW(handle, 0, name, ctypes.byref(length)) and \
                os.path.normcase(name.value).startswith(under) and k.TerminateProcess(handle, 1):
            k.WaitForSingleObject(handle, 10000)
            ended.append(os.path.basename(name.value))
        k.CloseHandle(handle)
    return ended


def port_free(port):
    """Whether nothing holds this UDP port, on loopback or on all addresses."""
    for address in ("127.0.0.1", "0.0.0.0"):
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            try:
                s.bind((address, port))
            except OSError:
                return False
    return True


def free_seat(first, taken):
    """The lowest seat from first on that no fight has, never one of the campaign's."""
    return next((n for n in range(first, first + 2 * MOST)
                 if n not in taken and n not in lane.LABS), None)


def idle_seconds():
    """How long nobody has touched this machine; None where that cannot be told."""
    if os.name != "nt":
        return None

    class Last(ctypes.Structure):
        _fields_ = [("size", ctypes.c_uint), ("tick", ctypes.c_uint)]

    last = Last(ctypes.sizeof(Last), 0)
    if not ctypes.windll.user32.GetLastInputInfo(ctypes.byref(last)):
        return None
    return ((ctypes.windll.kernel32.GetTickCount() - last.tick) & 0xFFFFFFFF) / 1000


def memory_free_mb():
    if os.name != "nt":
        return None

    class Status(ctypes.Structure):
        _fields_ = [("size", ctypes.c_ulong), ("load", ctypes.c_ulong)] + [
            (n, ctypes.c_uint64) for n in ("total", "free", "total_page", "free_page",
                                           "total_virtual", "free_virtual", "extended")]

    status = Status(ctypes.sizeof(Status))
    ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status))
    return status.free // 2 ** 20


def uptime_hours():
    if os.name != "nt":
        return None
    ctypes.windll.kernel32.GetTickCount64.restype = ctypes.c_uint64
    return round(ctypes.windll.kernel32.GetTickCount64() / 3.6e6, 1)


def nobody_can_sit_here():
    """Session 0: services and ssh. Nobody's desktop is there to be in the way of, and
    what Windows says about the screen there means nothing."""
    if os.name != "nt":
        return False
    session = ctypes.c_uint32()
    kernel32 = ctypes.windll.kernel32
    return bool(kernel32.ProcessIdToSessionId(os.getpid(), ctypes.byref(session))) \
        and session.value == 0


def busy_screen():
    """Somebody watches a full screen or presents, without touching anything."""
    if os.name != "nt":
        return False
    state = ctypes.c_int()
    if ctypes.windll.shell32.SHQueryUserNotificationState(ctypes.byref(state)):
        return False
    return state.value in (2, 3, 4)     # busy, full-screen Direct3D, presentation


def screen_locked():
    """The input desktop is not ours to open while the screen is locked. Behind a screen
    saver it is, but it is another one, and no game can start its 3D graphics then."""
    if os.name != "nt":
        return False
    user32 = ctypes.windll.user32
    user32.OpenInputDesktop.restype = ctypes.c_void_p
    desktop = user32.OpenInputDesktop(0, False, 0x101)      # to read, to switch
    if not desktop:
        return True
    name = ctypes.create_unicode_buffer(64)
    known = user32.GetUserObjectInformationW(ctypes.c_void_p(desktop), 2, name,
                                             ctypes.sizeof(name), None)
    user32.CloseDesktop(ctypes.c_void_p(desktop))
    return bool(known) and name.value != "Default"


def can_draw_now():
    """Drawn fights need somebody's desktop, there and not locked."""
    return not nobody_can_sit_here() and not screen_locked()


def keep_screen_on(on):
    """No screen saver and no dark screen while this thread asks for it; Windows forgets
    it with the thread, and no setting is changed."""
    if os.name == "nt":
        ctypes.windll.kernel32.SetThreadExecutionState(0x80000003 if on else 0x80000000)


def on_battery():
    if os.name != "nt":
        return False

    class Power(ctypes.Structure):
        _fields_ = [("line", ctypes.c_byte), ("flags", ctypes.c_byte * 3),
                    ("seconds", ctypes.c_uint32 * 2)]

    power = Power()
    return bool(ctypes.windll.kernel32.GetSystemPowerStatus(ctypes.byref(power))) \
        and power.line == 0


def machine_info(folder):
    return {"system": platform.platform(),
            "cpus": os.cpu_count(), "memory free mb": memory_free_mb(),
            "disk free gb": round(shutil.disk_usage(folder).free / 1e9, 1),
            "uptime h": uptime_hours()}


def links_work(folder):
    one, two = os.path.join(folder, "link.a"), os.path.join(folder, "link.b")
    try:
        open(one, "w").close()
        if os.path.exists(two):
            os.remove(two)
        os.link(one, two)
        return True
    except OSError:
        return False
    finally:
        for path in (one, two):
            if os.path.exists(path):
                os.remove(path)


def unfit(folder):
    """What keeps this machine from ever flying, as it is."""
    wrong = []
    if os.name != "nt":
        wrong.append("the game runs on Windows only")
    elif sys.getwindowsversion().major < 10:
        wrong.append("Windows 10 or 11 is needed")
    if not links_work(folder):
        wrong.append("this disk has no hard links: every seat would be a full copy")
    return wrong


def preflight(folder, config, game_mb=700):
    """(what keeps this machine from flying, what to know about it)."""
    wrong, notes = unfit(folder), []
    free = shutil.disk_usage(folder).free / 1e9
    need = config["min_free_disk_gb"] + game_mb / 1000
    if free < need:
        wrong.append(f"{free:.1f} GB free on this disk, {need:.1f} needed")
    memory = memory_free_mb()
    if memory is not None and memory < config["min_free_mem_mb"]:
        wrong.append(f"{memory} MB of memory free, {config['min_free_mem_mb']} needed")
    hours = uptime_hours()
    if hours and hours > 24:
        # no fault: our launcher starts the game's clock near zero, so it stays fine
        notes.append(f"up {hours / 24:.0f} days")
    if os.name == "nt" and idle_seconds() is None:
        notes.append("cannot tell whether somebody uses this machine: is there a desktop?")
    return wrong, notes


# Talking to the scheduler.

class Slice:
    """A piece of a file as a request's body, read where it lies."""

    def __init__(self, path, at, length):
        self.path, self.at, self.length, self.left, self.f = path, at, length, length, None

    def read(self, n=-1):
        data = self.f.read(self.left if n is None or n < 0 else min(n, self.left))
        self.left -= len(data)
        return data

    def open(self):
        self.f, self.left = open(self.path, "rb"), self.length
        self.f.seek(self.at)
        return self

    def mark(self):
        mark = hashlib.sha256()
        self.open()
        for block in iter(lambda: self.read(1 << 20), b""):
            mark.update(block)
        self.close()
        return mark.hexdigest()

    def close(self):
        self.f.close()


class Unsigned(ConnectionError):
    """An error that does not carry the scheduler's signature: anybody may have sent it,
    so it says nothing about a job."""

    def __init__(self, code):
        super().__init__(f"HTTP {code} without the scheduler's signature")
        self.code = code


class Scheduler:
    def __init__(self, address, name, key, offset=0, told=lambda offset: None):
        host, port = wire.parse_address(address)
        self.base, self.name, self.key = f"http://{host}:{port}", name, key
        self.offset, self.told = offset, told      # seconds the scheduler's clock is ahead
        # No proxy, whatever the system says: this stays in the house.
        self.opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))

    def ask(self, method, path, body=b"", timeout=60, again=True):
        """body: bytes, or a pathlib.Path whose file is sent."""
        is_slice = isinstance(body, Slice)
        is_file = isinstance(body, pathlib.Path) or is_slice
        headers = wire.request_headers(
            self.key, self.name, method, path, b"" if is_file else body,
            now=time.time() + self.offset,
            mark=body.mark() if is_slice else wire.sha_file(body) if is_file else None)
        sent = body.open() if is_slice else open(body, "rb") if is_file else body
        if is_file:
            headers["Content-Length"] = str(body.length if is_slice else os.path.getsize(body))

        def genuine(answer, status, data):
            want = wire.response_sign(self.key, headers["X-Farm-Nonce"], status, data)
            return wire.hmac.compare_digest(answer.headers.get("X-Farm-Sign", ""), want)

        try:
            request = urllib.request.Request(
                self.base + path, data=sent if method == "POST" else None,
                headers=headers, method=method)
            with self.opener.open(request, timeout=timeout) as answer:
                data = answer.read()
                if not genuine(answer, answer.status, data):
                    raise Refused("the answer is not the scheduler's")
            return data
        except urllib.error.HTTPError as error:
            # Refused for the time: the scheduler says its own, signed.
            data = error.read()
            if not genuine(error, error.code, data):
                raise Unsigned(error.code) from None
            if not (error.code == 403 and again and data):
                raise
            self.offset = json.loads(data)["time"] - time.time()
            self.told(self.offset)
            return self.ask(method, path, body, timeout, again=False)
        finally:
            if is_file:
                sent.close()


# priority "below": the games give way to whatever else the machine does.
# "drawn": how many fights with pictures; 0 where there is no card or no open desktop.
# "show": their windows are up, side by side, for somebody to watch, and the screen stays on.
# lab_roots: folders, one a drive, the seats' copies of the game and what a fight writes are
# shared out among. start_gap: seconds between one fight's start and the next.
HELD = 1_000_000_000    # bytes: server telemetry larger than this stays on the machine
PART = 500_000_000      # bytes: a recording larger than this goes up in parts
DEFAULTS = {"lab_roots": [], "start_gap": 0, "slots": None, "ahead": None, "campaign": None, "drawn": 0, "show": 0, "first_lab": 40, "min_free_mem_mb": 1500, "min_free_disk_gb": 5, "min_free_lab_gb": None, "mods": [], "mute": False,
            "idle_minutes": 5, "gate": None, "priority": "below", "max_results_gb": 5,
            "check_hours": 6,
            "server_pictures": None}


class Seats:
    """As a semaphore, but their number can change while some are taken: what is over
    finishes, and nothing new starts until it has."""

    def __init__(self, limit):
        self.limit, self.taken, self.free = limit, 0, threading.Condition()

    def acquire(self, timeout=None, seats=1):
        with self.free:
            # one that wants more than there are flies alone
            if not self.free.wait_for(lambda: self.taken + seats <= self.limit
                                      or not self.taken, timeout):
                return False
            self.taken += seats
            return True

    def release(self, seats=1):
        with self.free:
            self.taken -= seats
            self.free.notify_all()


class Worker(lane.WorkerLane):
    def __init__(self, folder, python=sys.executable):
        self.folder = os.path.abspath(folder)
        self.config = {**DEFAULTS, **wire.read_json(self.path("worker.json"))}
        self.filed = self.config["slots"]
        if self.config["slots"] is None:
            self.config["slots"] = max(1, min(4, (os.cpu_count() or 4) // 4))
        self.config["slots"] = min(self.config["slots"], MOST)
        self.delivering = None
        self.unfit = []         # set by work(): no job is taken while anything is here
        self.checked, self.bad = 0, 0       # when the cache was last read; files found bad
        with open(self.path("worker.key"), encoding="ascii") as f:
            key = bytes.fromhex(f.read().strip())
        self.scheduler = Scheduler(self.config["scheduler"], self.config["name"], key,
                                   self.config.get("clock_offset", 0), self.clock)
        self.store = wire.Store(self.path("cache"))
        self.starting, self.started_last = threading.Lock(), 0.0
        self.python = python
        self.fetching = threading.Lock()
        self.running = {}       # job id: {"thread", "lab", "stop": Event}
        self.stages = {}        # job id: where it stands, as the board shows it
        self.aloft, self.counting = {}, threading.Lock()
        self.checking = None
        self.fetched = {}       # a bundle's files, all of them here
        self.air = {}           # drawn or not: a seat in the air for each fight
        self.held = set()       # ports of seats that somebody else has
        self.ports = {}         # seat: the port its fight was given
        self.live = {}          # the session's live state, by job
        self.gate = None
        if self.config["gate"]:     # on the lab's own PC: the slots all sessions share
            sys.path.insert(0, self.config["gate"])
            import fightslots
            self.gate = fightslots
        self.muter = None       # "mute": its games are not to be heard
        if self.config["mute"] and os.name == "nt":
            self.muter = quiet.Muter(self.lab_folders, self.log, lambda: bool(self.running))
            self.muter.start()
            self.muter.looked.wait(10)

    def path(self, *parts):
        return os.path.join(self.folder, *parts)

    def log(self, text):
        line = time.strftime("%Y-%m-%d %H:%M:%S ") + text
        print(line, flush=True)
        with open(self.path("worker.log"), "a", encoding="utf-8") as f:
            f.write(line + "\n")

    def clock(self, offset):
        self.log(f"this PC's clock is {-offset:+.0f} s off the scheduler's: allowing for it")
        self.config["clock_offset"] = round(offset)
        kept = wire.read_json(self.path("worker.json"), {})
        wire.write_json(self.path("worker.json"), {**kept, "clock_offset": round(offset)})

    # What a job names.

    def fetch(self, mark):
        """A bundle's files, all of them here and checked."""
        with self.fetching:
            known = self.store.bundle_path(mark)
            data = None
            if os.path.exists(known):
                with open(known, "rb") as f:
                    data = f.read()
                if wire.sha(data) != mark:      # damaged here: asked for again
                    wire.remove(known)
                    data = None
            if data is None:
                data = self.scheduler.ask("GET", f"/v1/bundle/{mark}")
            files = wire.manifest(data, mark)
            missing = {one: size for one, size in files.values()
                       if not self.store.has(one, size)}
            if missing:
                # The list first, marked unfinished: what has come stays when the line
                # breaks, and only the rest is asked for next time.
                wire.write_bytes(known, data)
                open(known + ".partial", "w").close()
                self.log(f"fetching {len(missing)} files, "
                         f"{sum(missing.values()) / 1e6:.0f} MB")
                self.download(wire.batches(missing))
            wire.write_bytes(known, data)
            if os.path.exists(known + ".partial"):
                os.remove(known + ".partial")
        return files

    def download(self, batches):
        """A few requests at once; each batch is kept as soon as it has come."""
        def one(batch):
            got = list(wire.unpack(self.scheduler.ask(
                "POST", "/v1/blobs", wire.canonical({"want": batch}), timeout=600)))
            if [wire.sha(x) for x in got] != batch:
                raise Refused("the files are not the ones asked for")
            for x in got:
                self.store.put(x)

        with concurrent.futures.ThreadPoolExecutor(AT_ONCE) as pool:
            waiting = [pool.submit(one, batch) for batch in batches]
            try:
                for done in concurrent.futures.as_completed(waiting):
                    done.result()
            except BaseException:
                for left in waiting:
                    left.cancel()
                raise

    def unpack(self, kind, mark):
        """The folder with a bundle of programs or tools, made once."""
        files = self.fetch(mark)
        folder = self.path(kind, mark[:16])
        with self.fetching:
            if os.path.isdir(folder):
                os.utime(folder)        # last used now: tidy() keeps the newest
            if not os.path.exists(os.path.join(folder, "complete")):
                wire.place(self.store, files, folder)
                open(os.path.join(folder, "complete"), "w").close()
        return folder

    def telling(self, job, programs):
        """The folder this job's programs are run from, so that our server and bots tell
        telemetry whoever submitted the job: their tools look for data/telemetry.on among
        the programs. Not for a modded flight or a check, which measures the programs,
        nor for programs that carry data/telemetry.off or cannot tell."""
        def there(*parts):
            return os.path.exists(os.path.join(programs, *parts))

        if job["runner"] == "check" or job.get("mod") or there("data", "telemetry.on") \
                or there("data", "telemetry.off") or not there("openbc-server.exe"):
            return programs
        with open(os.path.join(programs, "openbc-server.exe"), "rb") as f:
            if b"--telemetry-tag" not in f.read():     # it would refuse the options
                return programs
        # A folder of its own: the plain one also flies the jobs that are not to tell.
        folder = self.path("told", job["programs"][:16])
        files = self.fetch(job["programs"])
        with self.fetching:
            if os.path.isdir(folder):
                os.utime(folder)
            if not os.path.exists(os.path.join(folder, "complete")):
                wire.place(self.store, files, folder)
                os.makedirs(os.path.join(folder, "data"), exist_ok=True)
                open(os.path.join(folder, "data", "telemetry.on"), "w").close()
                open(os.path.join(folder, "complete"), "w").close()
        return folder

    def check(self):
        """Read every cached file again. The seats share the game's files, so one that was
        written to is wrong for all of them: it and the labs go, and are fetched and made
        anew. Call it only while nothing flies. Reading them all also has them in memory
        before the first fight."""
        began, read = time.time(), 0
        bad = []
        for blob in [x for home in self.homes() for x in
                     glob.glob(os.path.join(home, "cache", "blobs", "*", "*"))]:
            read += os.path.getsize(blob)
            if wire.sha_file(blob) == os.path.basename(blob):
                os.chmod(blob, 0o444)
            else:
                bad.append(blob)
        if bad:
            self.fetched.clear()
            self.log(f"{len(bad)} cached files are not what they were: fetched again")
            flying = {f"stock-lab{n}" for r in self.running.values()
                      if r.get("campaign") for n in lane.LABS}
            for lab in [x for home in self.homes()
                        for x in glob.glob(os.path.join(home, "labs", "*"))]:
                if os.path.basename(lab) not in flying:
                    wire.remove_tree(lab)
            for blob in bad:
                wire.remove(blob)
            for kind in ("programs", "told", "tools"):  # may have been made from a bad one
                for done in glob.glob(self.path(kind, "*", "complete")):
                    wire.remove(done)
        # Our programs and tools too. Not the labs: walking every seat's files takes
        # minutes on a slow system and grows with the seats.
        for kind in ("programs", "tools"):
            for folder, _, names in os.walk(self.path(kind)):
                for name in names:
                    path = os.path.join(folder, name)
                    try:
                        if os.stat(path).st_nlink == 1:
                            with open(path, "rb") as f:
                                while block := f.read(1 << 20):
                                    read += len(block)
                    except OSError:
                        pass
        if read:
            self.log(f"read {read / 1e6:.0f} MB of the game and our programs "
                     f"in {time.time() - began:.0f} s")
        self.checked, self.bad = time.time(), self.bad + len(bad)
        return len(bad)

    def check_when_due(self, wait=2):
        """Start a check of the files if one is due, beside the loop: a long one is told
        to the scheduler rather than leaving the machine silent."""
        if self.checking and self.checking.is_alive():
            return
        if self.fights() or time.time() - self.checked <= 3600 * self.config["check_hours"]:
            return

        def look():
            try:
                self.check()
            except (OSError, ValueError) as error:
                self.log(f"could not check the files: {error}")

        self.checking = threading.Thread(target=look, daemon=True)
        self.checking.start()
        self.checking.join(wait)        # most are over at once

    def waiting_mb(self):
        size = 0
        for path in glob.glob(self.path("results", "*", "*.zip")):
            # one the scheduler wants no more is kept, but waits for nothing
            if os.path.exists(os.path.join(os.path.dirname(path), "refused.json")):
                continue
            try:
                size += os.path.getsize(path)
            except FileNotFoundError:       # just handed over and cleared away
                pass
        return size / 1e6

    def tidy(self, keep=3):
        """Drop old programs and tools, and the files only they named. The labs hold
        links of their own to what they use."""
        self.fetched.clear()
        marks = set()
        used = {m for r in self.running.values() for m in r.get("marks", ())}
        for kind in ("programs", "told", "tools"):
            made = glob.glob(self.path(kind, "*"))
            made.sort(key=os.path.getmtime, reverse=True)
            marks.update(os.path.basename(x) for x in made[:keep])
            for old in made[keep:]:
                if os.path.basename(old) in used:       # the session's, running
                    marks.add(os.path.basename(old))
                else:
                    wire.remove_tree(old)
        marks.update(wire.read_json(x, "")[:16] for home in self.homes()
                     for deep in (("*",), ("mod-*", "*"))      # a mod's labs are one deeper
                     for x in glob.glob(os.path.join(home, "labs", *deep, "game.id")))
        for note in glob.glob(self.path("cache", "bundles", "*.partial")):
            if time.time() - os.path.getmtime(note) < 7 * 86400:    # still being got
                marks.add(os.path.basename(note)[:16])
            else:
                os.remove(note)
        used = set()
        for known in glob.glob(self.path("cache", "bundles", "*.json")):
            if os.path.basename(known)[:16] in marks:
                try:
                    used.update(one for one, _ in wire.read_json(known)["files"].values())
                    continue
                except (ValueError, KeyError, TypeError):
                    pass        # damaged: asked for again when it is wanted
            os.remove(known)
        for blob in [x for home in self.homes() for x in
                     glob.glob(os.path.join(home, "cache", "blobs", "*", "*"))]:
            if os.path.basename(blob) not in used:
                wire.remove(blob)

    def setting(self, name, else_):
        return getattr(self, "config", {}).get(name) or else_

    def roots(self):
        """lab_roots, made absolute: a runner has another working folder than the worker,
        and a relative one is of the worker's own."""
        return [os.path.abspath(os.path.join(self.folder, root))
                for root in self.setting("lab_roots", [])]

    def homes(self):
        """The folders labs are in: the worker's own, and those of lab_roots."""
        return [self.folder, *self.roots()]

    def lab_folders(self):
        """The labs there are now, by the names lab_folder makes. Only their games are
        ours: a root may be a whole drive, with somebody's own game on it."""
        return [lab for home in self.homes() for deep in ((), ("mod-*",))
                for lab in glob.glob(os.path.join(glob.escape(home), "labs", *deep,
                                                  "stock-lab[0-9]*"))]

    def home(self, number):
        """Where a seat's lab and its fights' files are. A third client's copy is with its
        seat's."""
        roots = self.roots()
        return roots[(number % THIRD_SEATS) % len(roots)] if roots else self.folder

    def lab_folder(self, number, mod=""):
        """A modded game has folders of its own: its seats and the others' never mix."""
        return os.path.join(self.home(number), "labs", *([f"mod-{mod}"] if mod else []),
                            f"stock-lab{number}")

    def lab_store(self, home, files):
        """The game's files on this drive: a link does not cross drives."""
        if home == self.folder:
            return self.store
        store = wire.Store(os.path.join(home, "cache"))
        for mark, size in files.values():
            if not store.has(mark, size):
                target = store.blob(mark)
                os.makedirs(os.path.dirname(target), exist_ok=True)
                partial = f"{target}.{threading.get_ident()}"
                shutil.copyfile(self.store.blob(mark), partial)
                try:
                    os.replace(partial, target)
                except PermissionError:     # another seat put it there meanwhile
                    wire.remove(partial)
        return store

    def space_starts(self, stop):
        """Fights begin start_gap seconds apart: all at once, every one of them halts."""
        gap = self.setting("start_gap", 0)
        if not gap:
            return
        with self.starting:
            while (left := self.started_last + gap - time.monotonic()) > 0:
                if stop.wait(min(left, 1)):
                    return
            self.started_last = time.monotonic()

    def lab(self, number, mark, mod=""):
        """This worker's private copy of the game, for one fight at a time."""
        began = time.time()
        def audible(files):
            # Muted: what plays before the pilot turns the volume down is not put there.
            if not self.setting("mute", False):
                return files
            return {rel: one for rel, one in files.items() if not startup_movie(rel)}

        files = self.fetched.get(mark) or self.fetch(mark)
        self.fetched[mark] = files
        files = audible(files)
        folder = self.lab_folder(number, mod)
        note = os.path.join(folder, "game.id")
        store = self.lab_store(self.home(number), files)
        have = wire.read_json(note)
        if have != mark:
            wire.remove_tree(folder)        # our own copy, of another game

        def shared(rel):        # what the game never writes, as tools/make_lab.py has it
            parts = rel.lower().split("/")
            return len(parts) > 2 and parts[1] in ("data", "sfx") or \
                len(parts) == 2 and parts[1] in SHARED_FILES

        known = os.path.join(folder, "made.json")
        made = wire.read_json(known) if have == mark else None
        if made is not None:
            wire.remove(known)          # until it is right again, it is not known
            try:
                wire.restore(store, files, folder, made, shared)
            except OSError as error:
                self.log(f"lab {number} is made anew: {error}")
                made = None
                wire.remove_tree(folder)
                self.fetched.pop(mark, None)
                files = audible(self.fetch(mark))
        if made is None:
            wire.remove_tree(folder)
            wire.place(store, files, folder, shared)
            made = wire.snapshot(files, folder, shared)
        for game in os.listdir(folder):     # never a real master server, whatever came
            if os.path.isdir(os.path.join(folder, game)):
                with open(os.path.join(folder, game, "masterserver.txt"), "w",
                          encoding="ascii") as f:
                    f.write("127.0.0.1\n")
                key = f"{game}/masterserver.txt"
                if key in files:
                    stat = os.stat(os.path.join(folder, game, "masterserver.txt"))
                    made[key] = [stat.st_size, stat.st_mtime_ns]
        if self.setting("mute", False):
            unvoice(folder)     # a copy made before the muting still has them
        wire.write_json(known, made)
        wire.write_json(note, mark)
        if time.time() - began > 1:
            self.log(f"lab {number} made ready in {time.time() - began:.0f} s")
        return folder

    # Flying.

    def command(self, job, tools, programs, lab, number, out):
        """What is run, made here from the job's checked values: our own runner only."""
        if job["runner"] == "bots":
            seed, count, seconds, ships = wire.BOTS.fullmatch(job["mark"]).groups()
            return [self.python, "-E", "-s", "-B", os.path.join(tools, "tools", "bot_fight.py"),
                    "--bin", programs, "--out", out, "--port", str(self.ports[number]),
                    "--seed", seed, "--count", count, "--seconds", seconds,
                    "--ships", ",".join(ships.split())]
        if job["runner"] == "check":    # farm.py's own words, the rest filled in here
            tool, words = wire.check_words(job["mark"])
            return [self.python, "-E", "-s", "-B", os.path.join(tools, "tools", tool), lab,
                    "--server", job["server"], *words,
                    "--launcher", os.path.join(programs, "openbc-play.exe"), "--bin", programs,
                    "--port", str(self.ports.get(number, 22600 + number)),
                    "--lane", str(number - self.config["first_lab"]), "--out", out]
        runner = "stock_world.py" if job["runner"] == "world" else "stock_controls.py"
        argv = [self.python, "-E", "-s", "-B", os.path.join(tools, "tools", runner), lab,
                "--scene", job["scene"], "--server", job["server"],
                "--launcher", os.path.join(programs, "openbc-play.exe"), "--bin", programs,
                "--port", str(self.ports.get(number, 22600 + number)),
                "--lane", str(number - self.config["first_lab"]), "--out", out]
        if job["runner"] == "world":
            return argv
        if not (job["draw"] and self.config["show"]):
            argv.append("--minimize")
        argv += ["--other", job["other"], "--build", job["build"],
                 "--link-seed", str(job["seed"])]
        link = job["link"]
        if "delay" in link:
            argv += ["--link", *(str(int(x)) for x in link["delay"])]
        for key in ("lose", "dup", "burst"):
            if key in link:
                argv += [f"--{key}", str(link[key])]
        if "cut" in link:
            argv += ["--cut", *map(str, link["cut"])]
        return argv + (["--tap"] if job["tap"] else [])

    def stored(self, programs):
        """The store takes nothing from a flight unless who submitted it asked, with a file
        data/telemetry.store among its programs."""
        return bool(programs) and os.path.exists(os.path.join(programs, "data", "telemetry.store"))

    def environment(self, job, programs=""):
        env = {k: v for k, v in os.environ.items() if not k.upper().startswith("OPENBC_")}
        # No limit on a telemetry file: a flight's is wanted whole, and room is checked here.
        # Older tools don't set this themselves, older programs don't read it.
        env["OPENBC_TELEMETRY_MAX_MB"] = "0"
        if not job["draw"]:
            env["OPENBC_NO_DRAW"] = "64"
        elif job["runner"] == "check" and not self.config["show"]:
            env["OPENBC_MINIMIZE"] = "1"    # a fight is told so by --minimize
        elif job["runner"] == "check":
            env["OPENBC_SHOW"] = "1"        # for the checks that minimize by themselves
        if job["draw"] and self.config.get("server_pictures"):
            # a machine whose drawn original server would run far faster than elsewhere
            env["OPENBC_HOST_PICTURES"] = str(int(self.config["server_pictures"]))
        if job.get("mod"):
            env["OPENBC_MOD"] = job["mod"]
        if not self.stored(programs):       # a telemetry.on that names a store sends live
            env["OPENBC_TELEMETRY_NO_STORE"] = "1"
        if job["speed"] != 1:
            env["OPENBC_GAME_SPEED"] = str(job["speed"])
        for name in job["switches"]:
            env[wire.SWITCHES[name]] = "1"
        return env

    def run_once(self, argv, env, cwd, console, stop, seconds):
        """The runner's exit code, or None if it was ended."""
        flags = 0
        if os.name == "nt":     # no console window for the runner or what it starts
            flags = 0x08000000 | (0x4000 if self.config["priority"] == "below" else 0)
            argv = with_console(argv)
        with open(console, "wb") as out:
            tree = Tree()
            process = subprocess.Popen(argv, cwd=cwd, env=env, stdout=out,
                                       stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                                       creationflags=flags, start_new_session=os.name != "nt")
            tree.add(process)
            end = time.monotonic() + seconds
            try:
                while process.poll() is None:
                    if stop.is_set() or time.monotonic() > end:
                        return None
                    time.sleep(0.5)
                return process.returncode
            finally:
                tree.kill(process)      # nothing a fight started outlives it

    def takes_third(self, job, tools):
        if job["runner"] == "check":
            return not job["mark"].startswith("join ")
        if job["runner"] != "scene" or job["other"] != "client":
            return False
        return wire.needs_third((wire.scene_versions(tools, job["scene"]) or [{}])[-1])

    def check_mark(self, job, tools):
        """The tools have the very version of the scene the job is for."""
        versions = wire.scene_versions(tools, job["scene"])
        have = None
        if versions:
            text = json.dumps(versions[-1], sort_keys=True).encode()
            have = f"{job['scene']} {versions[-1]['version']} {wire.sha(text)[:8]}"
        if have != job["mark"]:
            raise Refused(f"the tools have {have or 'no such scene'}, not {job['mark']}")

    def clear(self, number):
        """End what still runs out of this seat."""
        ended = [x for mod in ["", *self.setting("mods", [])]
                 for x in end_leftovers(self.lab_folder(number, mod))]
        if ended:
            self.log(f"lab {number}: ended what an earlier fight left running: "
                     + ", ".join(ended))

    def take_port(self, number):
        """A port for this seat's next fight: the seat's own, 22600 + its number, unless
        something holds it, then a spare. A held one stays held: Proton's wineserver can
        keep the socket of a game that was cut off, until its container ends. None if no
        port is to be had."""
        with self.counting:
            taken = {p for n, p in self.ports.items() if n != number}
            for port in (22600 + number, *SPARE_PORTS):
                if port <= 22799 and port not in taken and port_free(port) \
                        and port_free(port + 500):      # the slow link's
                    break
                if port == 22600 + number and port not in self.held:
                    self.held.add(port)
                    self.log(f"lab {number}: port {port} is held, another is taken")
            else:
                self.ports.pop(number, None)
                return None
            self.ports[number] = port
            return port

    def fly(self, job, number, stop):
        """Fly a job's tries, keep their recordings and note what is to be handed over."""
        ident, rc, note, tries = job["id"], None, "", []
        results = self.path("results", ident)
        unpacked = None         # a try begun whose recording is not yet packed
        keep = False            # results are not to be cleared: something lies only there
        own = None              # a folder of programs no other fight runs from
        try:
            os.makedirs(results, exist_ok=True)
            tools = self.unpack("tools", job["tools"])
            if job["runner"] == "scene":
                self.check_mark(job, tools)
            programs = self.telling(job, self.unpack("programs", job["programs"]))
            if job["runner"] == "check" and job["mark"].startswith("host "):
                # stock_host measures what runs from this folder: only its own may
                own = self.path("own", ident)
                shutil.rmtree(own, ignore_errors=True)
                shutil.copytree(programs, own)
                programs = own
            bots = job["runner"] == "bots"
            mod = job.get("mod", "")
            lab = None if bots else self.lab(number, job["game"], mod)
            # Gamma, while Beta is still there, plays from a second lab of this seat
            third = self.lab(number + THIRD_SEATS, job["game"], mod) \
                if not bots and self.takes_third(job, tools) else None
            for attempt in (1, 2, 3):
                # on the seat's drive while it flies; what goes home is the zip
                home = self.home(number)
                out = os.path.join(results if bots or home == self.folder
                                   else os.path.join(home, "out", ident), f"try{attempt}")
                os.makedirs(os.path.dirname(out), exist_ok=True)
                if os.path.isdir(out) and not os.path.exists(out + ".zip") \
                        and not self.set_aside(ident, out):
                    raise OSError("an earlier try that is nowhere else lies in the way")
                shutil.rmtree(out, ignore_errors=True)
                turn = None if bots else self.turn(job["draw"])
                seats = wire.FAST_SEATS if job.get("speed", 1) > 1 and not job["draw"] else 1
                while turn and not turn.acquire(1, seats):
                    if stop.is_set():
                        return
                slot = self.gate.take(undrawn=not job["draw"]) \
                    if self.gate and not bots else None
                if not bots:
                    self.space_starts(stop)
                began = time.time()
                if self.take_port(number) is None:
                    if slot:
                        self.gate.give(slot)
                    if turn:
                        turn.release(seats)
                    raise OSError("no free port for this seat")
                unpacked = (attempt, out, began, programs)
                self.stage(ident, "flying")
                if not bots:
                    self.takes_off(ident, True)
                self.log(f"{ident}: try {attempt} starts in lab {number}, "
                         f"{len(self.aloft) - 1} beside")
                try:
                    argv = self.command(job, tools, programs, lab, number, out)
                    if third:
                        argv = argv + ["--third", third]
                    rc = self.run_once(argv,
                                       self.environment(job, programs), tools,
                                       out + ".console", stop,
                                       60 * job["minutes"])
                finally:
                    beside = None if bots else self.takes_off(ident, False)
                    self.clear(number)
                    if third:
                        self.clear(number + THIRD_SEATS)
                    with self.counting:     # ended: what still holds it, port_free sees
                        self.ports.pop(number, None)
                    if slot:
                        self.gate.give(slot)
                    if turn:
                        turn.release(seats)
                if stop.is_set():
                    return      # the lease runs out and the job is flown elsewhere
                note = "ended after too long" if rc is None else ""
                self.log(f"{ident} {job['scene']} {job['server']}: rc={rc} "
                         f"{time.time() - began:.0f} s")
                self.stage(ident, "packing")
                self.pack(out, began, beside, (rc,), programs)
                self.bring_home(out, results)
                unpacked = None
                tries.append(attempt)
                # 1: it did not fly, as when a player got no ship; 3: at speed, it
                # counts neither way. Flown again by that alone, each try kept. A crash late
                # in a long flight also ends in 1: hours are not flown a second time.
                if rc not in (1, 3) or time.time() - began >= AGAIN_WITHIN:
                    break
        except (urllib.error.URLError, ConnectionError, TimeoutError) as error:
            if not tries:       # nothing flown: the lease runs out and it is flown again
                self.log(f"{ident}: the scheduler could not be reached: {error}")
                return
            note = f"{type(error).__name__}: {error}"
            rc = None if rc == 0 else rc
        except Exception as error:      # one job lost is no reason to end the rest
            note = f"{type(error).__name__}: {error}"
            rc = None if rc == 0 else rc    # flown, but not to be had: not done
            self.log(f"{ident}: {note}")
        if own:
            shutil.rmtree(own, ignore_errors=True)
        if unpacked:        # what there is of a try that broke off is handed over too
            try:
                self.pack(unpacked[1], unpacked[2], programs=unpacked[3])
                self.bring_home(unpacked[1], results)
                tries.append(unpacked[0])
            except Exception as error:
                self.say(f"{ident}: try {unpacked[0]} could not be packed: {error}")
                keep = not self.set_aside(ident, unpacked[1])
        # Without this note nothing is handed over and the job is flown again, over what
        # is here. A full disk: asked again until there is room, the job still this one's.
        while True:
            try:
                wire.write_json(os.path.join(results, "pending.json"),
                                {"rc": rc, "note": note, "tries": tries,
                                 **({"keep": True} if keep else {})})
                self.stage(ident, "waiting")
                return
            except OSError as error:
                self.stage(ident, "held", why="the disk is full")
                self.say(f"{ident}: its note could not be written: {error}")
                if stop.wait(10):
                    return

    def stage(self, ident, name, **more):
        """Where a job stands: "flying", "packing", "waiting", "sending" or "held". since
        is when it came to that."""
        stages = self.__dict__.setdefault("stages", {})
        was = stages.get(ident) or {}
        since = was["since"] if was.get("stage") == name else int(time.time())
        stages[ident] = {"stage": name, "since": since, **more}

    def say(self, line):
        """log, where the disk may be too full to take it."""
        try:
            self.log(line)
        except OSError:
            pass

    def set_aside(self, ident, out):
        """A try that could not be packed, out of the way of what clears results and of a
        later flight of the job: to held/ beside it, by name alone, which needs no room."""
        held = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(out))), "held")
        name = os.path.join(held, f"{ident}-{os.path.basename(out)}-{int(time.time())}")
        done = True
        for old, new in ((out, name), (out + ".console", name + ".console")):
            try:
                if os.path.exists(old):
                    os.makedirs(held, exist_ok=True)
                    os.replace(old, new)
            except OSError as error:
                self.say(f"{ident}: left where it is, {old}: {error}")
                done = False
        return done

    def hand_in(self, out, programs=""):
        """Where the submit asked for it (stored) and worker.json names the store's settings
        ("telemetry_store"), what the flight's programs wrote goes there from this machine;
        it stays in the recording either way. The rows
        counted, for the record and for whoever would load them again; None if not done.
        A modded game's rows are not sent: they may carry the mod's own texts."""
        settings = self.config.get("telemetry_store") if hasattr(self, "config") else None
        files = sorted(f for f in glob.glob(os.path.join(glob.escape(out), "telemetry-*.zst"))
                       if os.path.getsize(f))
        if not settings or not files or not self.stored(programs):
            return None
        run = os.path.join(out, "run.json")
        if os.path.exists(run) and (wire.read_json(run) or {}).get("mod"):
            return None
        try:
            beside = os.path.dirname(os.path.abspath(__file__))     # the kit; else the repo
            sys.path += [beside, os.path.join(beside, "..", "telemetry")]
            import store
            who = store.config(settings)
            run = os.path.basename(out)
            if run.startswith("try"):       # as the runners name it (bot_fight.run_name)
                run = os.path.basename(os.path.dirname(os.path.abspath(out))) + "/" + run
            began = time.time()
            lines = store.lines_in(who, files)
            have = store.hand_in(who, files, run, lines, priority=10, max_threads=2)
            self.log(f"{run}: {have} of {lines} telemetry rows in the store, "
                     f"{time.time() - began:.0f} s")
            return {"lines": lines, "stored": have}
        except (Exception, SystemExit) as error:        # the recording has them all
            self.log(f"{out}: telemetry not loaded: {str(error)[:300]}")
            return None

    def pack(self, out, began, beside=None, ran=None, programs=""):
        """ran: (the runner's exit code,) for a try that came to an end. programs: the
        folder it flew from, for the record of whether telemetry was asked of it."""
        os.makedirs(out, exist_ok=True)
        shutil.copyfile(out + ".console", os.path.join(out, "console.txt"))
        run = os.path.join(out, "run.json")
        about = wire.read_json(run) if os.path.exists(run) else {}  # stock_world has none
        if isinstance(about, dict):
            about["machine info"] = machine_info(self.folder)
            about["began"] = int(began)
            # Sets begun before telemetry was on for all must still be read rightly:
            # "file": our server wrote its own here; "asked": the programs were marked
            # and there is no such file (a store took the rows, or nothing told).
            if any(n.startswith("telemetry-server") for n in os.listdir(out)):
                about["server telemetry"] = "file"
            elif programs and os.path.exists(os.path.join(programs, "data", "telemetry.on")):
                about["server telemetry"] = "asked"
            else:
                about["server telemetry"] = "no"
            rows = self.hand_in(out, programs)
            if rows:
                about["telemetry rows"] = rows
            held = self.hold(out)
            if held:
                about["server telemetry"] = "file"
                about["server telemetry held"] = held
            if ran:             # of this try; the job's own are those of its last
                about["rc"], about["ended"] = ran[0], int(time.time())
            if beside is not None:
                about["fights beside"] = beside
            wire.write_json(run, about)
        with zipfile.ZipFile(out + ".zip", "w", zipfile.ZIP_DEFLATED) as z:
            for path, _, names in os.walk(out):
                for name in names:
                    full = os.path.join(path, name)
                    z.write(full, os.path.relpath(full, out).replace(os.sep, "/"))

    def hold(self, out):
        """Server telemetry too large to travel in the recording: moved, never cut, to
        held/<job> on the drive the try was flown on (a lab root's, else this worker's
        folder), with a note where it was. {name: bytes}."""
        held = {}
        job = os.path.basename(os.path.dirname(out))
        top = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(out))), "held")
        for name in sorted(os.listdir(out)):
            full = os.path.join(out, name)
            if name.startswith("telemetry-server") and os.path.getsize(full) > HELD:
                folder = os.path.join(top, job)
                os.makedirs(folder, exist_ok=True)
                size = os.path.getsize(full)
                to = os.path.join(folder, f"{os.path.basename(out)}-{name}")
                if os.path.exists(to):      # an earlier flight's: kept too
                    os.replace(to, f"{to}.{int(os.path.getmtime(to))}")
                shutil.move(full, to)
        # by what lies there: a second packing of the try finds none left in out
        # (in the worker's own folder too: where it was put before it stayed on the drive)
        start = os.path.basename(out) + "-"
        for folder in dict.fromkeys((self.path("held", job), os.path.join(top, job))):
            for name in sorted(os.listdir(folder)) if os.path.isdir(folder) else ():
                if name.startswith(start) and name.endswith((".zst", ".jsonl")):
                    held[name[len(start):]] = os.path.getsize(os.path.join(folder, name))
        if held:
            with open(os.path.join(out, "TELEMETRY-HELD.txt"), "w", encoding="utf-8") as f:
                f.write("Too large to travel with the recording; kept on the machine that "
                        "flew it, in the held folder on the drive it flew on:\n" + "".join(
                            f"  {name}  {size} bytes\n" for name, size in held.items()))
        return held

    def bring_home(self, out, results):
        """A try packed on another drive: its zip to the results, the rest goes."""
        if os.path.dirname(out) == results:
            return
        shutil.move(out + ".zip", os.path.join(results, os.path.basename(out) + ".zip"))
        wire.remove_tree(os.path.dirname(out))

    def pending(self):
        """Jobs flown here whose recordings the scheduler does not have yet."""
        found = glob.glob(self.path("results", "*", "pending.json"))
        def size(note):     # the small ones first: none waits behind a large one
            return sum(os.path.getsize(z) for z in
                       glob.glob(os.path.join(os.path.dirname(note), "*.zip"))
                       if os.path.exists(z)), note
        return [os.path.basename(os.path.dirname(x)) for x in sorted(found, key=size)]

    def send(self, ident, attempt, packed):
        """One recording: in one piece, or a large one in parts, going on where the
        scheduler has got to."""
        total = os.path.getsize(packed)
        if total <= PART:
            self.scheduler.ask("POST", f"/v1/result/{ident}/{attempt}", packed, timeout=600)
            return
        at, stalls = 0, 0
        while True:
            try:
                have = json.loads(self.scheduler.ask(
                    "POST", f"/v1/part/{ident}/{attempt}/{at}-{total}",
                    Slice(packed, at, min(PART, total - at)), timeout=600))["have"]
            except Unsigned:        # a scheduler that knows no parts
                if total > 4_000_000_000:
                    raise
                self.scheduler.ask("POST", f"/v1/result/{ident}/{attempt}", packed,
                                   timeout=600)
                return
            stalls = 0 if have > at else stalls + 1
            at = have
            self.stage(ident, "sending", sent=at, bytes=total)
            if at >= total:
                break
            if stalls > 2:
                raise OSError(f"no headway at {at} of {total} bytes")
        said = self.scheduler.ask("POST", f"/v1/whole/{ident}/{attempt}",
                                  wire.canonical({"sha": wire.sha_file(packed)}), timeout=600)
        said = json.loads(said)
        if said.get("busy") or said.get("full"):
            raise OSError("the scheduler cannot take it now: it goes again")
        if said.get("again"):
            raise OSError("the parts did not add up to the whole: it goes again")

    def deliver(self):
        """Hand over what is waiting. What cannot go now stays, and goes later, also after
        this program or the scheduler was started again."""
        for ident in self.pending():
            results = self.path("results", ident)
            note = os.path.join(results, "pending.json")
            said = wire.read_json(note)
            try:
                for attempt in list(said["tries"]):
                    self.stage(ident, "sending")
                    self.send(ident, attempt, pathlib.Path(results, f"try{attempt}.zip"))
                    said["tries"].remove(attempt)
                    wire.write_json(note, said)
                self.scheduler.ask("POST", f"/v1/done/{ident}", wire.canonical(
                    {"rc": said["rc"], "note": said["note"]}))
                if said.get("keep"):    # what could not be packed stays
                    os.replace(note, os.path.join(results, "refused.json"))
                else:
                    shutil.rmtree(results, ignore_errors=True)  # the scheduler has it all
                self.stages.pop(ident, None)
            except urllib.error.HTTPError as error:
                if error.code == 404:       # it wants none of it: kept, not asked again
                    os.replace(note, os.path.join(results, "refused.json"))
                    self.stages.pop(ident, None)
                    self.log(f"{ident}: the scheduler wants it no more, kept in {results}")
                elif error.code != 503:
                    self.stage(ident, "held", why=f"the scheduler answered {error.code}")
                    self.log(f"{ident}: not handed over: {error}")
            except (OSError, Refused) as error:     # the next one is tried all the same
                self.stage(ident, "waiting")
                self.log(f"{ident}: not handed over yet: {error}")

    # The loop.

    def paused(self):
        """Why no new job is taken now, None if one may be. Running fights finish."""
        if self.unfit:
            return "cannot fly: " + "; ".join(self.unfit)
        if self.checking and self.checking.is_alive():
            return "checking its files"
        if getattr(self, "muter", None) and not self.muter.ok:
            return f"cannot mute games: {self.muter.why}"
        if self.config["idle_minutes"] and not nobody_can_sit_here():
            idle = idle_seconds()
            if idle is not None and idle < self.config["idle_minutes"] * 60:
                return "somebody uses this machine"
            if busy_screen():
                return "something has the whole screen"
        if on_battery():        # also where nobody sits: a laptop without its cable
            return "on battery"
        memory = memory_free_mb()
        if memory is not None and memory < self.config["min_free_mem_mb"]:
            return "memory is short"
        if shutil.disk_usage(self.folder).free < self.config["min_free_disk_gb"] * 1e9:
            return "the disk is too full"
        full = self.full_seat_drive()
        if full:
            return full
        if self.waiting_mb() > 1000 * self.config["max_results_gb"]:
            return "too many recordings wait to be handed over"
        return None

    def full_seat_drive(self):
        """Why the drives of lab_roots take no more, None if they do. They may hold other
        people's data, so each keeps min_free_lab_gb free (min_free_disk_gb if unsaid)."""
        floor = self.config.get("min_free_lab_gb")
        if floor is None:       # 0 is a floor too: none
            floor = self.config["min_free_disk_gb"]
        for root in self.roots():
            while not os.path.exists(root) and os.path.dirname(root) != root:
                root = os.path.dirname(root)        # not made yet: its drive
            try:
                if shutil.disk_usage(root).free < floor * 1e9:
                    return f"a seat drive has less than {floor:g} GB free"
            except OSError:
                return "a seat drive cannot be read"
        return None

    def lab_free(self):
        """{"lab free gb": the least free on a drive of lab_roots}: flights are recorded
        there, which need not be the drive of the worker's folder. {} without lab_roots,
        or where one cannot be read: the folder's own figure stands then."""
        free = []
        for root in self.roots():
            while not os.path.exists(root) and os.path.dirname(root) != root:
                root = os.path.dirname(root)        # not made yet: its drive
            try:
                free.append(shutil.disk_usage(root).free)
            except OSError:
                return {}
        return {"lab free gb": round(min(free) / 1e9, 1)} if free else {}

    def held_gb(self):
        """{"held gb": what lies in the held folders}, {} for nothing. Never cleared by us."""
        total = 0
        for home in dict.fromkeys(os.path.abspath(h) for h in self.homes()):
            for path, _, names in os.walk(os.path.join(home, "held")):
                for name in names:
                    try:
                        total += os.path.getsize(os.path.join(path, name))
                    except OSError:
                        pass
        return {"held gb": round(total / 1e9, 1)} if total else {}

    def turn(self, draw):
        """What holds the fights in the air to the seats there are, while more than that
        are being made ready."""
        with self.counting:
            if draw not in self.air:
                seats = self.config["drawn" if draw else "slots"]
                self.air[draw] = Seats(seats) if seats else None
            return self.air[draw]

    def reseat(self):
        """slots in worker.json, when it is changed there: no restart is needed."""
        wanted = (wire.read_json(self.path("worker.json"), {}) or {}).get("slots")
        if wanted == self.filed:
            return
        self.filed = wanted
        if type(wanted) is not int or not 0 < wanted <= MOST or not self.config["slots"]:
            return
        with self.counting:
            self.log(f"{wanted} fights at once, was {self.config['slots']}")
            self.config["slots"] = wanted
            if self.air.get(False):
                with self.air[False].free:
                    self.air[False].limit = wanted
                    self.air[False].free.notify_all()

    def ahead(self):
        """Seats made ready while the others fly: a quarter of them, one at least."""
        wanted = self.config.get("ahead")
        return max(1, self.config["slots"] // 4) if wanted is None else wanted

    def flying_now(self):
        """What flies at this moment by kind and speed, as "drawn-x1:2 undrawn-x4:6"."""
        count = {}
        for ident in list(self.aloft):
            record = self.running.get(ident)
            if record:
                kind = f"{'drawn' if record['draw'] else 'undrawn'}-x{record['speed']}"
                count[kind] = count.get(kind, 0) + 1
        return " ".join(f"{kind}:{n}" for kind, n in sorted(count.items()))

    def takes_off(self, ident, up):
        """Note a try starting or ending, and the most that flew beside each."""
        with self.counting:
            if up:
                self.aloft[ident] = 0
                for other in self.aloft:
                    self.aloft[other] = max(self.aloft[other], len(self.aloft) - 1)
                return None
            return self.aloft.pop(ident, None)

    def once(self):
        """One sign of life, and the jobs that come back with it."""
        ended = [i for i, r in self.running.items() if not r["thread"].is_alive()]
        for ident in ended:
            del self.running[ident]
        waiting = [i for i in self.pending() if i not in self.running]
        if waiting and not (self.delivering and self.delivering.is_alive()):
            self.delivering = threading.Thread(target=self.deliver, daemon=True)
            self.delivering.start()
        if ended and not self.fights():     # nothing of theirs is being unpacked now
            try:
                self.tidy()
            except OSError as error:
                self.log(f"could not tidy the cache: {error}")
        self.check_when_due()
        self.reseat()
        why = self.paused()
        games = [r for r in self.fights() if not r.get("bots")]
        drawn = sum(r["draw"] for r in games)
        if self.config["show"]:     # between fights too: a locked screen takes no more
            keep_screen_on(not on_battery())
        room = MOST - len(games)    # the labs, for both kinds together
        free_drawn = 0
        if not why and self.config["drawn"] > drawn and can_draw_now():
            free_drawn = max(0, min(self.config["drawn"] - drawn, room))
        free = 0 if why else max(0, min(self.config["slots"] + (self.ahead() if self.config["slots"] else 0)
                                            - (len(games) - drawn),
                                        room - free_drawn))
        seats = self.config.get("bots")
        if seats is None:       # a worker for drawn fights only takes none
            seats = BOTS if self.config["slots"] else 0
        free_bots = 0 if why else max(0, min(seats, 20)
                                      - (len(self.fights()) - len(games)))
        said = {"fields": wire.FIELDS + [wire.KNOWS_JOIN_MORE], "free": free, "free bots": free_bots, "third": True,
                "checks": True, "drawn checks": True, "mods": self.config.get("mods") or [],
                "holds server": bool(self.config.get("server_pictures")),
                "free drawn": free_drawn, "running": [*self.running, *waiting],
                "stages": {i: self.stages.get(i) or {"stage": "waiting"}
                           for i in [*self.running, *waiting]
                           if i in self.stages or i in waiting},
                "free campaign": self.campaign_free(why), "campaign": dict(self.live),
                "info": {**machine_info(self.folder), **self.lab_free(), **self.held_gb(),
                         "slots": self.config["slots"], "drawn": self.config["drawn"],
                         "paused": why, "cache files found bad": self.bad}}
        answer = json.loads(self.scheduler.ask("POST", "/v1/poll", wire.canonical(said)))
        for ident in answer["cancel"]:
            if ident in self.running:
                self.running[ident]["stop"].set()
        for ident in answer.get("end", []):
            if ident in self.running and "end" in self.running[ident]:
                self.running[ident]["end"].set()
        for job in answer["jobs"]:
            try:
                job = wire.filled(job)
                wire.check_job(job)
            except ValueError as error:
                self.log(f"refused a job: {error}")
                continue
            if job["runner"] == "campaign":
                stop, end = threading.Event(), threading.Event()
                thread = threading.Thread(target=self.fly_campaign, args=(job, stop, end),
                                          daemon=True)
                self.running[job["id"]] = {
                    "thread": thread, "lab": lane.LABS[0], "stop": stop, "end": end,
                    "draw": False, "speed": 1, "campaign": True,
                    "marks": (job["programs"][:16], job["tools"][:16])}
                thread.start()
                continue
            taken = {r["lab"] for r in self.running.values()}
            bots = job["runner"] == "bots"
            number = free_seat(BOT_SEATS if bots else self.config["first_lab"], taken)
            if number is None:
                self.log(f"{job['id']}: no seat is free; the job's lease will run out")
                continue
            stop = threading.Event()
            thread = threading.Thread(target=self.fly, args=(job, number, stop), daemon=True)
            self.running[job["id"]] = {"thread": thread, "lab": number, "stop": stop,
                                       "draw": job["draw"], "speed": job["speed"], "bots": bots}
            thread.start()
        return why

    def work(self):
        everything = Tree()
        everything.add()        # killed or closed, this leaves nothing running
        stop = self.path("stop")
        if os.path.exists(stop):
            os.remove(stop)
        self.campaign_recover()
        wrong, notes = preflight(self.folder, self.config)
        # What does not pass by itself: it asks on, and offers nothing.
        self.unfit = unfit(self.folder)
        for text in notes:
            self.log("note: " + text)
        if wrong:
            self.log("cannot fly: " + "; ".join(wrong))
        self.log(f"{self.config['name']} asks {self.config['scheduler']}, "
                 f"{self.config['slots']} fights at once"
                 + (", under Wine: leftover games are not ended" if under_wine() else ""))
        said = object()
        ended = threading.Event()
        telemetry.Telemetry(self.folder, self.scheduler, self.flying_now, ended).start()
        try:
            while not os.path.exists(stop):
                try:
                    now = self.once() or "ready"
                except (OSError, Refused, ValueError) as error:
                    now = f"no answer from the scheduler ({error})"
                    if getattr(error, "code", None) == 403:
                        now = "the scheduler does not let this PC in: was it forgotten? " \
                              "Delete this folder and join with a new file"
                if now != said:
                    self.log(now)
                    said = now
                for _ in range(10):
                    if os.path.exists(stop):
                        break
                    time.sleep(0.5)
        except KeyboardInterrupt:
            pass
        ended.set()
        for record in self.running.values():
            record["stop"].set()
        for record in self.running.values():
            record["thread"].join(lane.GRACE + 60 if record.get("campaign") else 30)
        if self.delivering:
            self.delivering.join(30)
        self.log("stopped")
