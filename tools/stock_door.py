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


def freeze(game, seconds):
    """Stop a copy of the game for a while, and with it everything it sends."""
    api = game.window.api
    pid = api.w.DWORD()
    api.user.GetWindowThreadProcessId(game.window.handle, ctypes.byref(pid))
    api.kernel.OpenProcess.restype = api.w.HANDLE
    process = api.kernel.OpenProcess(0x0800, False, pid.value)      # suspend and resume
    if not process:
        raise SystemExit("cannot stop Beta's game")
    nt = ctypes.WinDLL("ntdll")
    nt.NtSuspendProcess.argtypes = nt.NtResumeProcess.argtypes = [api.w.HANDLE]
    nt.NtSuspendProcess(process)
    try:
        time.sleep(seconds)
    finally:
        nt.NtResumeProcess(process)
        api.kernel.CloseHandle(process)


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
    ap.add_argument("third")
    ap.add_argument("--launcher", required=True)
    ap.add_argument("--bin", default="build-win")
    ap.add_argument("--server", choices=("ours", "stock"), required=True)
    ap.add_argument("--port", type=int, default=22101)
    ap.add_argument("--lane", type=int, default=0)
    ap.add_argument("--quiet", type=float, default=36, help="seconds Beta stands still")
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    with Table(a, 3, seats=2) as table:
        scene(table, a)


if __name__ == "__main__":
    main()
