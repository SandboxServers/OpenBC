"""The worker: on a machine that lends its spare time. It asks the scheduler for jobs,
fetches what a job names by hash, flies it with our own runner and sends the recording
back. It opens no port. Everything it has is in one folder; deleting the folder removes it.

It runs what its scheduler sends, so whoever holds worker.key and can answer at the
scheduler's address can run programs as this user.
"""
import ctypes
import glob
import io
import json
import os
import platform
import shutil
import subprocess
import sys
import threading
import time
import urllib.request
import zipfile

import wire

SHARED_FILES = ("stbc.exe", "mss32.dll", "binkw32.dll")
JOB_LIMIT = 1800        # real seconds after which a runner is ended
KEEP_TRYING = 600       # real seconds to hand a recording over before it is left on disk


class Refused(Exception):
    pass


# Windows and its ways. On other systems the games do not run; the rest does, for tests.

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


def machine_info(folder):
    return {"computer": platform.node(), "system": platform.platform(),
            "cpus": os.cpu_count(), "memory free mb": memory_free_mb(),
            "disk free gb": round(shutil.disk_usage(folder).free / 1e9, 1),
            "uptime h": uptime_hours()}


def preflight(folder, config, game_mb=700):
    """(what keeps this machine from flying, what to know about it)."""
    wrong, notes = [], []
    if os.name != "nt":
        wrong.append("the game runs on Windows only")
    elif sys.getwindowsversion().major < 10:
        wrong.append("Windows 10 or 11 is needed")
    free = shutil.disk_usage(folder).free / 1e9
    need = config["min_free_disk_gb"] + game_mb / 1000
    if free < need:
        wrong.append(f"{free:.1f} GB free on this disk, {need:.1f} needed")
    memory = memory_free_mb()
    if memory is not None and memory < config["min_free_mem_mb"]:
        wrong.append(f"{memory} MB of memory free, {config['min_free_mem_mb']} needed")
    hours = uptime_hours()
    if hours and hours > 24:
        notes.append(f"up {hours / 24:.0f} days: the game's clock gets coarse; our launcher "
                     "starts it near zero, but restart the PC if results look odd")
    if os.name == "nt" and idle_seconds() is None:
        notes.append("cannot tell whether somebody uses this machine: is there a desktop?")
    return wrong, notes


# Talking to the scheduler.

class Scheduler:
    def __init__(self, address, name, key, offset=0, told=lambda offset: None):
        host, port = wire.parse_address(address)
        self.base, self.name, self.key = f"http://{host}:{port}", name, key
        self.offset, self.told = offset, told      # seconds the scheduler's clock is ahead
        # No proxy, whatever the system says: this stays in the house.
        self.opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))

    def ask(self, method, path, body=b"", timeout=60, again=True):
        headers = wire.request_headers(self.key, self.name, method, path, body,
                                       now=time.time() + self.offset)
        request = urllib.request.Request(self.base + path, data=body if method == "POST"
                                         else None, headers=headers, method=method)

        def genuine(answer, status, data):
            want = wire.response_sign(self.key, headers["X-Farm-Nonce"], status, data)
            return wire.hmac.compare_digest(answer.headers.get("X-Farm-Sign", ""), want)

        try:
            with self.opener.open(request, timeout=timeout) as answer:
                data = answer.read()
                if not genuine(answer, answer.status, data):
                    raise Refused("the answer is not the scheduler's")
            return data
        except urllib.error.HTTPError as error:
            # Refused for the time: the scheduler says its own, signed.
            data = error.read() if error.code == 403 else b""
            if not (again and data and genuine(error, 403, data)):
                raise
            self.offset = json.loads(data)["time"] - time.time()
            self.told(self.offset)
            return self.ask(method, path, body, timeout, again=False)


class Worker:
    def __init__(self, folder, python=sys.executable):
        self.folder = os.path.abspath(folder)
        self.config = {"slots": None, "first_lab": 33, "min_free_mem_mb": 1500,
                       "min_free_disk_gb": 5, "idle_minutes": 5, "gate": None,
                       **wire.read_json(self.path("worker.json"))}
        if self.config["slots"] is None:
            self.config["slots"] = max(1, min(4, (os.cpu_count() or 4) // 4))
        with open(self.path("worker.key"), encoding="ascii") as f:
            key = bytes.fromhex(f.read().strip())
        self.scheduler = Scheduler(self.config["scheduler"], self.config["name"], key,
                                   self.config.get("clock_offset", 0), self.clock)
        self.store = wire.Store(self.path("cache"))
        self.python = python
        self.fetching = threading.Lock()
        self.running = {}       # job id: {"thread", "lab", "stop": Event}
        self.gate = None
        if self.config["gate"]:     # on the lab's own PC: the slots all sessions share
            sys.path.insert(0, self.config["gate"])
            import fightslots
            self.gate = fightslots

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
            if os.path.exists(known):
                with open(known, "rb") as f:
                    data = f.read()
            else:
                data = self.scheduler.ask("GET", f"/v1/bundle/{mark}")
            files = wire.manifest(data, mark)
            missing = {one: size for one, size in files.values()
                       if not self.store.has(one, size)}
            if missing:
                self.log(f"fetching {len(missing)} files, "
                         f"{sum(missing.values()) / 1e6:.0f} MB")
            for batch in wire.batches(missing):
                got = list(wire.unpack(self.scheduler.ask(
                    "POST", "/v1/blobs", wire.canonical({"want": batch}), timeout=600)))
                if [wire.sha(one) for one in got] != batch:
                    raise Refused("the files are not the ones asked for")
                for one in got:
                    self.store.put(one)
            os.makedirs(os.path.dirname(known), exist_ok=True)
            with open(known, "wb") as f:
                f.write(data)
        return files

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

    def tidy(self, keep=3):
        """Drop old programs and tools, and the files only they named. The labs hold
        links of their own to what they use."""
        marks = set()
        for kind in ("programs", "tools"):
            made = glob.glob(self.path(kind, "*"))
            made.sort(key=os.path.getmtime, reverse=True)
            marks.update(os.path.basename(x) for x in made[:keep])
            for old in made[keep:]:
                shutil.rmtree(old, ignore_errors=True)
        marks.update(wire.read_json(x, "")[:16] for x in
                     glob.glob(self.path("labs", "*", "game.id")))
        used = set()
        for known in glob.glob(self.path("cache", "bundles", "*.json")):
            if os.path.basename(known)[:16] in marks:
                used.update(one for one, _ in wire.read_json(known)["files"].values())
            else:
                os.remove(known)
        for blob in glob.glob(self.path("cache", "blobs", "*", "*")):
            if os.path.basename(blob) not in used:
                os.remove(blob)

    def lab(self, number, mark):
        """This worker's private copy of the game, for one fight at a time."""
        files = self.fetch(mark)
        folder = self.path("labs", f"stock-lab{number}")
        note = os.path.join(folder, "game.id")
        have = wire.read_json(note)
        if have != mark:
            shutil.rmtree(folder, ignore_errors=True)     # our own copy, of another game

        def shared(rel):        # what the game never writes, as tools/make_lab.py has it
            parts = rel.lower().split("/")
            return len(parts) > 2 and parts[1] in ("data", "sfx") or \
                len(parts) == 2 and parts[1] in SHARED_FILES

        wire.place(self.store, files, folder, shared)
        for game in os.listdir(folder):     # never a real master server, whatever came
            if os.path.isdir(os.path.join(folder, game)):
                with open(os.path.join(folder, game, "masterserver.txt"), "w",
                          encoding="ascii") as f:
                    f.write("127.0.0.1\n")
        wire.write_json(note, mark)
        return folder

    # Flying.

    def command(self, job, tools, programs, lab, number, out):
        """What is run, made here from the job's checked values: our own runner only."""
        return [self.python, "-E", "-s", "-B", os.path.join(tools, "tools", "stock_controls.py"),
                lab, "--scene", job["scene"], "--server", job["server"],
                "--other", job["other"], "--minimize", "--build", job["build"],
                "--launcher", os.path.join(programs, "openbc-play.exe"), "--bin", programs,
                "--port", str(22600 + number), "--lane", str(number),
                "--link-seed", str(job["seed"]), "--out", out]

    def environment(self, job):
        env = {k: v for k, v in os.environ.items() if not k.upper().startswith("OPENBC_")}
        env["OPENBC_NO_DRAW"] = "64"
        if job["speed"] != 1:
            env["OPENBC_GAME_SPEED"] = str(job["speed"])
        return env

    def run_once(self, argv, env, cwd, console, stop):
        """The runner's exit code, or None if it was ended."""
        with open(console, "wb") as out:
            tree = Tree()
            process = subprocess.Popen(argv, cwd=cwd, env=env, stdout=out,
                                       stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                                       start_new_session=os.name != "nt")
            tree.add(process)
            end = time.monotonic() + JOB_LIMIT
            try:
                while process.poll() is None:
                    if stop.is_set() or time.monotonic() > end:
                        return None
                    time.sleep(0.5)
                return process.returncode
            finally:
                tree.kill(process)      # nothing a fight started outlives it

    def check_version(self, job, tools):
        scenes = wire.read_json(os.path.join(tools, "docs", "validation", "scenes.json"))
        versions = scenes.get(job["scene"]) or []
        if not versions or versions[-1]["version"] != job["version"]:
            raise Refused(f"the tools have no version {job['version']} of {job['scene']}")

    def fly(self, job, number, stop):
        ident, rc, note = job["id"], None, ""
        results = self.path("results", ident)
        try:
            tools = self.unpack("tools", job["tools"])
            programs = self.unpack("programs", job["programs"])
            lab = self.lab(number, job["game"])
            self.check_version(job, tools)
            for attempt in (1, 2, 3):
                out = os.path.join(results, f"try{attempt}")
                shutil.rmtree(out, ignore_errors=True)
                os.makedirs(results, exist_ok=True)
                slot = self.gate.take(undrawn=True) if self.gate else None
                began = time.time()
                try:
                    rc = self.run_once(self.command(job, tools, programs, lab, number, out),
                                       self.environment(job), tools, out + ".console", stop)
                finally:
                    if slot:
                        self.gate.give(slot)
                if stop.is_set():
                    return      # the lease runs out and the job is flown elsewhere
                note = "ended after too long" if rc is None else ""
                self.log(f"{ident} {job['scene']} {job['server']}: rc={rc} "
                         f"{time.time() - began:.0f} s")
                self.send(ident, attempt, out, began)
                # 1: it did not fly, as when a player got no ship; 3: at speed, it
                # counts neither way. Flown again by that alone, each try kept.
                if rc not in (1, 3):
                    break
        except Exception as error:      # one job lost is no reason to end the rest
            note = f"{type(error).__name__}: {error}"
            self.log(f"{ident}: {note}")
        try:
            self.hand_over("POST", f"/v1/done/{ident}", wire.canonical({"rc": rc, "note": note}))
            shutil.rmtree(results, ignore_errors=True)     # the scheduler has it all
        except Exception as error:
            self.log(f"{ident}: could not be handed over, kept in {results}: {error}")

    def send(self, ident, attempt, out, began):
        os.makedirs(out, exist_ok=True)
        shutil.copyfile(out + ".console", os.path.join(out, "console.txt"))
        run = os.path.join(out, "run.json")
        about = wire.read_json(run)
        if isinstance(about, dict):
            about["machine info"] = machine_info(self.folder)
            about["began"] = int(began)
            wire.write_json(run, about)
        data = io.BytesIO()
        with zipfile.ZipFile(data, "w", zipfile.ZIP_DEFLATED) as z:
            for path, _, names in os.walk(out):
                for name in names:
                    full = os.path.join(path, name)
                    z.write(full, os.path.relpath(full, out).replace(os.sep, "/"))
        self.hand_over("POST", f"/v1/result/{ident}/{attempt}", data.getvalue())

    def hand_over(self, method, path, body):
        end = time.monotonic() + KEEP_TRYING
        while True:
            try:
                return self.scheduler.ask(method, path, body, timeout=600)
            except OSError as error:
                if getattr(error, "code", 503) != 503:
                    raise           # it answered, and no; 503 is "not just now"
                if time.monotonic() > end:
                    raise
                time.sleep(10)

    # The loop.

    def paused(self):
        """Why no new job is taken now, None if one may be."""
        idle = idle_seconds()
        if self.config["idle_minutes"] and idle is not None and \
                idle < self.config["idle_minutes"] * 60:
            return "somebody uses this machine"
        memory = memory_free_mb()
        if memory is not None and memory < self.config["min_free_mem_mb"]:
            return f"only {memory} MB of memory free"
        if shutil.disk_usage(self.folder).free < self.config["min_free_disk_gb"] * 1e9:
            return "the disk is too full"
        return None

    def once(self):
        """One sign of life, and the jobs that come back with it."""
        ended = [i for i, r in self.running.items() if not r["thread"].is_alive()]
        for ident in ended:
            del self.running[ident]
        if ended and not self.running:      # nothing is being unpacked now
            try:
                self.tidy()
            except OSError as error:
                self.log(f"could not tidy the cache: {error}")
        why = self.paused()
        free = 0 if why else self.config["slots"] - len(self.running)
        said = {"free": max(0, free), "running": list(self.running),
                "info": {**machine_info(self.folder), "slots": self.config["slots"],
                         "paused": why}}
        answer = json.loads(self.scheduler.ask("POST", "/v1/poll", wire.canonical(said)))
        for ident in answer["cancel"]:
            if ident in self.running:
                self.running[ident]["stop"].set()
        for job in answer["jobs"]:
            try:
                wire.check_job(job)
            except ValueError as error:
                self.log(f"refused a job: {error}")
                continue
            taken = {r["lab"] for r in self.running.values()}
            number = next(n for n in range(self.config["first_lab"], 1000) if n not in taken)
            stop = threading.Event()
            thread = threading.Thread(target=self.fly, args=(job, number, stop), daemon=True)
            self.running[job["id"]] = {"thread": thread, "lab": number, "stop": stop}
            thread.start()
        return why

    def work(self):
        everything = Tree()
        everything.add()        # killed or closed, this leaves nothing running
        stop = self.path("stop")
        if os.path.exists(stop):
            os.remove(stop)
        wrong, notes = preflight(self.folder, self.config)
        for text in notes:
            self.log("note: " + text)
        if wrong:
            self.log("cannot fly: " + "; ".join(wrong))
        self.log(f"{self.config['name']} asks {self.config['scheduler']}, "
                 f"{self.config['slots']} fights at once")
        said = object()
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
        for record in self.running.values():
            record["stop"].set()
        for record in self.running.values():
            record["thread"].join(30)
        self.log("stopped")
