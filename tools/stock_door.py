#!/usr/bin/env python3
"""How a server turns players away, bears with a bad line, and says goodbye.

    python tools/stock_door.py LAB THIRD --launcher openbc-play.exe --bin build-win \\
        --server ours|stock --out DIR [--port PORT]

A server with two seats and two original clients. A third client is turned away. Then
Beta stands still, as on a dead line, for a while that both servers have to bear, and at
last the server stops. What each client says of its connection, and when, goes to
steps.json and to the screen. THIRD is another lab, for the third client's copy.
"""

import argparse
import ctypes
import os
import signal
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stock_lab                                            # noqa: E402
from stock_world import SOVEREIGN, VORCHA, Table           # noqa: E402


def family(root, kernel=None):
    """The process root and everything it started, from the system's own list: a farm's
    machine may have no window to find a game by."""
    from ctypes import wintypes as w

    class Entry(ctypes.Structure):      # PROCESSENTRY32W
        _fields_ = [("size", w.DWORD), ("usage", w.DWORD), ("pid", w.DWORD),
                    ("heap", ctypes.c_size_t), ("module", w.DWORD), ("threads", w.DWORD),
                    ("parent", w.DWORD), ("priority", w.LONG), ("flags", w.DWORD),
                    ("name", w.WCHAR * 260)]
    if kernel is None:
        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel.CreateToolhelp32Snapshot.restype = w.HANDLE
        kernel.Process32FirstW.argtypes = kernel.Process32NextW.argtypes = [
            w.HANDLE, ctypes.POINTER(Entry)]
        kernel.CloseHandle.argtypes = [w.HANDLE]
    shot = kernel.CreateToolhelp32Snapshot(2, 0)
    entry, parents = Entry(size=ctypes.sizeof(Entry)), {}
    if shot in (None, w.HANDLE(-1).value):
        raise SystemExit("cannot list the processes")
    more = kernel.Process32FirstW(shot, ctypes.byref(entry))
    if not more:        # there is always one: ourselves
        kernel.CloseHandle(shot)
        raise SystemExit("cannot list the processes")
    while more:
        parents[entry.pid] = entry.parent
        more = kernel.Process32NextW(shot, ctypes.byref(entry))
    kernel.CloseHandle(shot)
    found = [root]
    for pid in found:       # grows as it goes
        found += [p for p, parent in parents.items() if parent == pid and p not in found]
    return found


def stoppers():
    """How a process is opened, stopped, let go on and closed: each False or None when
    the system refuses."""
    from ctypes import wintypes as w
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.OpenProcess.restype = w.HANDLE
    kernel.OpenProcess.argtypes = [w.DWORD, w.BOOL, w.DWORD]
    kernel.CloseHandle.argtypes = [w.HANDLE]
    nt = ctypes.WinDLL("ntdll")
    nt.NtSuspendProcess.argtypes = nt.NtResumeProcess.argtypes = [w.HANDLE]
    return (lambda pid: kernel.OpenProcess(0x0800, False, pid),     # suspend and resume
            lambda h: nt.NtSuspendProcess(h) >= 0,                  # an NTSTATUS
            nt.NtResumeProcess, kernel.CloseHandle)


def freeze(game, seconds, wait=time.sleep, api=None):
    """Stop a copy of the game for a while, and with it everything it sends. All of it
    or none: a run whose game went on sending must not count as stopped."""
    opened, stop, go_on, close = api or stoppers()
    held, stopped = [], []
    try:
        for pid in family(game.process.pid):
            process = opened(pid)
            if not process:
                raise SystemExit(f"cannot stop the game: process {pid} does not open")
            held.append(process)
            if not stop(process):
                raise SystemExit(f"cannot stop the game: process {pid} goes on")
            stopped.append(process)
        if not stopped:
            raise SystemExit("cannot stop the game: it has no process")
        wait(seconds)       # a runner goes on reading what the others say
    finally:
        for process in stopped:
            go_on(process)
        for process in held:
            close(process)


def news(game, since):
    """What it said of its connection and its state, with the seconds since."""
    return [[round(float(f[1]) - since, 1), f[2], f[3]] for f in game.lines
            if f[2] in ("network", "state", "told") and float(f[1]) >= since]


def scene(table, a):
    found = table.found
    alpha = table.player("Alpha", VORCHA, "0 0 0")
    beta = table.player("Beta", SOVEREIGN, "0 15 0", "client2", "127.0.0.2")

    began = time.time()
    gamma = table.start(stock_lab.client(
        a.third, table.path("gamma.log"), a.launcher, "127.0.0.1", "Gamma",
        ship=VORCHA, at="0 -15 0", do="hold", team=0), "127.0.0.3")
    gamma.wait(lambda f: f[2] == "state" and f[3] in ("no game", "flying"), 40)
    table.watch(4)
    found["the third"] = news(gamma, began)
    gamma.__exit__()
    table.games.remove(gamma)

    before = time.time()
    freeze(beta, a.quiet)
    table.watch(8)
    found["alpha while beta was quiet"] = news(alpha, before)
    found["beta afterwards"] = news(beta, before)
    beta.act("chat still here")
    table.watch(5)              # it goes out with the next packet, not at once
    found["alpha hears beta again"] = any(f[2] == "message" and "still here" in f[4]
                                          for f in alpha.lines if len(f) > 4)

    before = time.time()
    if table.server:
        table.server.send_signal(signal.CTRL_BREAK_EVENT)
    else:
        table.dedi.act("quit", 2)
    table.watch(12)
    found["alpha at the end"] = news(alpha, before)
    found["beta at the end"] = news(beta, before)
    found["crashes"] = sum(g.crashes() for g in table.games)
    if table.server:
        found["server gone by itself"] = table.server.poll() is not None


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("lab")
    ap.add_argument("third", nargs="?")
    ap.add_argument("--third", dest="named", help="the same, as a farm's worker says it")
    ap.add_argument("--launcher", required=True)
    ap.add_argument("--bin", default="build-win")
    ap.add_argument("--server", choices=("ours", "stock"), required=True)
    ap.add_argument("--port", type=int, default=22101)
    ap.add_argument("--lane", type=int, default=0)
    ap.add_argument("--quiet", type=float, default=36, help="seconds Beta stands still")
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    a.third = a.third or a.named
    if not a.third:
        ap.error("a run needs THIRD, the lab of the third client")
    with Table(a, 3, seats=2) as table:
        scene(table, a)


if __name__ == "__main__":
    main()
