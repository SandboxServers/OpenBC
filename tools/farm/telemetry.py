"""What a farm worker tells the scheduler besides its fights: its log as it grows, and how
loaded the machine is over time. Standard library only, and next to no work: a reading
every 15 s while fights run and one a minute when idle. What cannot be sent is kept and
sent later. The scheduler puts its own time to each reading, from its age."""

import base64
import ctypes
import hashlib
import json
import os
import shutil
import subprocess
import sys
import threading
import time

BUSY, IDLE = 15, 60         # seconds between readings
KEPT = 2000                 # readings kept while the scheduler is away
CHUNK = 150_000             # bytes of log at once
GAMES = ("stbc", "openbc-server", "openbc-bot", "wineserver")


class Windows:
    """The counters of Windows, through ctypes."""

    def __init__(self, folder):
        from ctypes import wintypes
        self.w = wintypes
        k = self.k = ctypes.WinDLL("kernel32", use_last_error=True)
        k.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
        k.OpenProcess.restype = wintypes.HANDLE
        k.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
        k.GetProcessTimes.argtypes = [wintypes.HANDLE] + [ctypes.c_void_p] * 4
        k.CloseHandle.argtypes = [wintypes.HANDLE]
        self.query = self.counter = None
        try:        # a limited account may not be given this: then there is no figure
            class Value(ctypes.Structure):
                _fields_ = [("status", wintypes.DWORD), ("value", ctypes.c_double)]
            self.Value = Value
            p = self.pdh = ctypes.WinDLL("pdh")
            p.PdhOpenQueryW.argtypes = [wintypes.LPCWSTR, ctypes.c_void_p, ctypes.c_void_p]
            p.PdhAddEnglishCounterW.argtypes = [ctypes.c_void_p, wintypes.LPCWSTR,
                                                ctypes.c_void_p, ctypes.c_void_p]
            p.PdhCollectQueryData.argtypes = [ctypes.c_void_p]
            p.PdhGetFormattedCounterValue.argtypes = [ctypes.c_void_p, wintypes.DWORD,
                                                      ctypes.c_void_p, ctypes.c_void_p]
            query, counter = ctypes.c_void_p(), ctypes.c_void_p()
            drive = os.path.splitdrive(os.path.abspath(folder))[0]
            if not p.PdhOpenQueryW(None, None, ctypes.byref(query)) and \
                    not p.PdhAddEnglishCounterW(query, rf"\LogicalDisk({drive})\% Idle Time",
                                                None, ctypes.byref(counter)):
                p.PdhCollectQueryData(query)
                self.query, self.counter = query, counter
        except (OSError, AttributeError):
            pass

    def processor(self):
        """(time busy, time in all), ever rising."""
        idle, kernel, user = (ctypes.c_uint64() for _ in range(3))
        if not self.k.GetSystemTimes(ctypes.byref(idle), ctypes.byref(kernel),
                                     ctypes.byref(user)):
            return None
        total = kernel.value + user.value      # the kernel's time holds the idle time
        return total - idle.value, total

    def memory_free_mb(self):
        class State(ctypes.Structure):
            _fields_ = [("length", ctypes.c_uint32), ("load", ctypes.c_uint32)] + \
                [(x, ctypes.c_uint64) for x in "abcdefg"]
        state = State(length=ctypes.sizeof(State))
        if not self.k.GlobalMemoryStatusEx(ctypes.byref(state)):
            return None
        return state.b // (1 << 20)     # available physical

    def disk_busy(self, _):
        if not self.query or self.pdh.PdhCollectQueryData(self.query):
            return None
        value = self.Value()
        if self.pdh.PdhGetFormattedCounterValue(self.counter, 0x200, None,
                                                ctypes.byref(value)):
            return None
        return max(0.0, min(100.0, 100 - value.value))

    def games(self):
        """{pid: (name, seconds of processor used)} of the games it may look at."""
        w, k = self.w, self.k

        class Entry(ctypes.Structure):
            _fields_ = [("size", w.DWORD), ("usage", w.DWORD), ("pid", w.DWORD),
                        ("heap", ctypes.c_size_t), ("module", w.DWORD), ("threads", w.DWORD),
                        ("parent", w.DWORD), ("priority", w.LONG), ("flags", w.DWORD),
                        ("name", ctypes.c_wchar * 260)]

        found = {}
        snapshot = k.CreateToolhelp32Snapshot(2, 0)
        entry = Entry(size=ctypes.sizeof(Entry))
        more = k.Process32FirstW(snapshot, ctypes.byref(entry))
        while more:
            name = entry.name.lower()
            if name.startswith(GAMES):
                handle = k.OpenProcess(0x1000, False, entry.pid)
                if handle:
                    times = [ctypes.c_uint64() for _ in range(4)]
                    if k.GetProcessTimes(handle, *[ctypes.byref(x) for x in times]):
                        found[entry.pid] = (name.removesuffix(".exe"),
                                            (times[2].value + times[3].value) / 1e7)
                    k.CloseHandle(handle)
            more = k.Process32NextW(snapshot, ctypes.byref(entry))
        k.CloseHandle(snapshot)
        return found


class Linux:
    """The counters of /proc. In a container they are what its /proc shows."""

    def __init__(self, proc="/proc"):
        self.proc, self.disks = proc, {}

    def read(self, *parts):
        try:
            with open(os.path.join(self.proc, *parts), encoding="utf-8",
                      errors="replace") as f:
                return f.read()
        except OSError:
            return ""

    def processor(self):
        words = self.read("stat").split("\n")[0].split()[1:9]
        if len(words) < 5:
            return None
        times = [int(x) for x in words]
        return sum(times) - times[3] - times[4], sum(times)      # idle and waiting

    def memory_free_mb(self):
        for line in self.read("meminfo").split("\n"):
            if line.startswith("MemAvailable:"):
                return int(line.split()[1]) // 1024
        return None

    def disk_busy(self, seconds):
        """The busiest whole disk's share of the time since the last reading."""
        now = {}
        for line in self.read("diskstats").split("\n"):
            words = line.split()
            if len(words) < 14:
                continue
            name = words[2]
            stem = name.rstrip("0123456789")
            if (stem in ("sd", "vd", "xvd") or name.startswith(("sd", "vd", "xvd"))
                    and name == stem) or (name.startswith("nvme") and "p" not in name[4:]) \
                    or (name.startswith("md") and "p" not in name):
                now[name] = int(words[12])          # milliseconds it was at work
        before, self.disks = self.disks, now
        busy = [(now[x] - before[x]) / (10 * seconds) for x in now if x in before]
        return max(0.0, min(100.0, max(busy))) if busy and seconds else None

    def games(self):
        found, tick = {}, os.sysconf("SC_CLK_TCK") if hasattr(os, "sysconf") else 100
        try:
            pids = [x for x in os.listdir(self.proc) if x.isdigit()]
        except OSError:
            return found
        for pid in pids:
            text = self.read(pid, "stat")
            start, end = text.find("("), text.rfind(")")
            name = text[start + 1:end].lower()
            if end > 0 and name.startswith(tuple(x[:15] for x in GAMES)):
                words = text[end + 2:].split()
                found[int(pid)] = (name.removesuffix(".exe"),
                                   (int(words[11]) + int(words[12])) / tick)
        return found


class Darwin:
    """Counters through sysctl and vm_stat on macOS."""

    def __init__(self):
        self.disks = {}
        self._page = None

    def page_size(self):
        if self._page is None:
            out = subprocess.run(["sysctl", "-n", "hw.pagesize"], capture_output=True,
                                 text=True, check=True).stdout.strip()
            self._page = int(out)
        return self._page

    def processor(self):
        try:
            out = subprocess.run(["sysctl", "-n", "kern.cp_time"], capture_output=True,
                                   text=True, check=True).stdout
            user, nice, system, idle, intr = (int(x) for x in out.split())
        except (OSError, ValueError, subprocess.SubprocessError):
            return None
        busy = user + nice + system + intr
        return busy, busy + idle

    def memory_free_mb(self):
        try:
            counts = {}
            for line in subprocess.run(["vm_stat"], capture_output=True, text=True,
                                       check=True).stdout.splitlines():
                if ":" not in line:
                    continue
                key, rest = line.split(":", 1)
                try:
                    counts[key.strip()] = int(rest.strip().rstrip("."))
                except ValueError:
                    continue
            pages = counts.get("Pages free", 0) + counts.get("Pages inactive", 0)
            return pages * self.page_size() // (1 << 20)
        except (OSError, ValueError, subprocess.SubprocessError):
            return None

    def disk_busy(self, seconds):
        return None

    def games(self):
        found = {}
        try:
            out = subprocess.run(["ps", "-axo", "pid=,comm="], capture_output=True, text=True,
                                   check=True, env=dict(os.environ, LC_ALL="C")).stdout
        except (OSError, subprocess.SubprocessError):
            return found
        for line in out.splitlines():
            words = line.split(None, 1)
            if len(words) != 2 or not words[0].isdigit():
                continue
            name = words[1].lower()
            if name.startswith(tuple(x[:15] for x in GAMES)):
                found[int(words[0])] = (name.removesuffix(".exe"), 0.0)
        return found


def graphics():
    """(load %, its clock MHz, memory clock MHz) where nvidia-smi says, else Nones."""
    program = shutil.which("nvidia-smi")
    if program:
        try:
            out = subprocess.run(
                [program, "--query-gpu=utilization.gpu,clocks.sm,clocks.mem",
                 "--format=csv,noheader,nounits"], capture_output=True, text=True, timeout=10,
                creationflags=0x08000000 if os.name == "nt" else 0, check=True).stdout
            return tuple(float(x) for x in out.split("\n")[0].split(","))[:3]
        except (OSError, ValueError, subprocess.SubprocessError):
            pass
    return None, None, None


class Sampler:
    def __init__(self, folder):
        if os.name == "nt":
            self.system = Windows(folder)
        elif sys.platform == "darwin":
            self.system = Darwin()
        elif os.path.isdir("/proc"):
            self.system = Linux()
        else:
            self.system = Linux()
        self.cpus = os.cpu_count() or 1
        self.last = None            # (when, processor, {pid: seconds})

    def read(self, fights):
        now = time.monotonic()
        processor, games = self.system.processor(), self.system.games()
        before, self.last = self.last, (now, processor, games)
        seconds = now - before[0] if before else 0
        cpu = None
        if before and processor and before[1] and processor[1] > before[1][1]:
            cpu = 100 * (processor[0] - before[1][0]) / (processor[1] - before[1][1])
        used = {}
        for pid, (name, total) in games.items():
            if before and pid in before[2] and seconds:     # cores it used
                used.setdefault(name, []).append((total - before[2][pid][1]) / seconds)
        gpu, clock, memory = graphics()
        return {"cpu": cpu, "mem_free_mb": self.system.memory_free_mb(),
                "disk_busy": self.system.disk_busy(seconds), "gpu": gpu, "gpu_mhz": clock,
                "gpu_mem_mhz": memory, "fights": fights,
                "games": " ".join(f"{name}:" + "+".join(f"{x:.2f}" for x in sorted(each))
                                  for name, each in sorted(used.items()))}


class Telemetry(threading.Thread):
    """Reads and sends beside the worker. fights(): what flies now, as one word."""

    def __init__(self, folder, scheduler, fights, stop):
        super().__init__(daemon=True)
        self.folder, self.scheduler, self.fights, self.stop = folder, scheduler, fights, stop
        self.sampler = Sampler(folder)
        self.samples = []       # (monotonic time, reading)
        self.kept = os.path.join(folder, "telemetry.json")

    def chunk(self):
        """The part of worker.log the scheduler does not have, in whole lines."""
        try:
            with open(os.path.join(self.folder, "worker.log"), "rb") as f:
                mark = hashlib.sha256(f.readline()).hexdigest()[:16]
                size = f.seek(0, os.SEEK_END)
                try:
                    with open(self.kept, encoding="utf-8") as k:
                        at = json.load(k)
                    at = at["at"] if at["id"] == mark and at["at"] <= size else 0
                except (OSError, ValueError, KeyError, TypeError):
                    at = 0
                f.seek(at)
                data = f.read(CHUNK)
        except OSError:
            return None
        data = data[:data.rfind(b"\n") + 1] or (data if len(data) == CHUNK else b"")
        if not data:
            return None
        return {"id": mark, "at": at, "data": base64.b64encode(data).decode()}

    def send(self):
        now, count = time.monotonic(), min(len(self.samples), 200)
        log = self.chunk()
        said = {"samples": [[round(now - t, 1), x] for t, x in self.samples[:count]]}
        if log:
            said["log"] = log
        answer = json.loads(self.scheduler.ask("POST", "/v1/telemetry",
                                               json.dumps(said).encode()))
        del self.samples[:count]
        if log and isinstance(answer.get("at"), int):
            with open(self.kept, "w", encoding="utf-8") as f:
                json.dump({"id": log["id"], "at": answer["at"]}, f)

    def run(self):
        due = 0
        while not self.stop.is_set():
            try:
                fights = self.fights()
                if time.monotonic() >= due:
                    self.samples.append((time.monotonic(), self.sampler.read(fights)))
                    del self.samples[:-KEPT]
                    due = time.monotonic() + (BUSY if fights else IDLE)
                    self.send()
                elif fights:
                    due = min(due, time.monotonic() + BUSY)
            except Exception:       # never a reason to fly less; the next one tries again
                pass
            self.stop.wait(5)
