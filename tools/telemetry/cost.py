#!/usr/bin/env python3
"""What telemetry costs the server: the same bot fight in five states, in turns.

    python tools/telemetry/cost.py BINS OUT [--rounds 3] [--seconds 190] [--bots 8]
                                   [--store writer.json] [--build NAME]

  off        no telemetry
  file       told into a file on this machine
  shipping   sent to the store --store names (left out without it), and the results
             are put into its table openbc.cost
  gone       a store that is not there
  saturated  a store that takes the connection and says nothing: the ring fills and
             stays full

BINS holds openbc-server.exe, openbc-bot.exe and data/. Said for each run: the server's
own minute reports (ticks, mean, percentiles, longest, late ones), its processor time and
memory, and what it said it lost. It fails if a state has late ticks or loses ticks that
"off" does not. Windows only, like the lab. Everything is on loopback addresses of its own
and no master is told."""

import argparse
import json
import os
import re
import signal
import socket
import subprocess
import sys
import time
import urllib.parse
import urllib.request

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
# The lab keeps its flights whole; a server otherwise stops its telemetry file at 4 GB.
os.environ.setdefault("OPENBC_TELEMETRY_MAX_MB", "0")
QUIET, OWN_GROUP = 0x08000000, 0x200


def process_cost(process):
    """(processor seconds, peak memory in MB) of a child that may have ended."""
    import ctypes
    from ctypes import wintypes
    handle = wintypes.HANDLE(int(process._handle))

    class Memory(ctypes.Structure):
        _fields_ = [("cb", wintypes.DWORD), ("faults", wintypes.DWORD)] + \
                   [(x, ctypes.c_size_t) for x in "abcdefgh"]

    times = [ctypes.c_uint64() for _ in range(4)]
    ctypes.windll.kernel32.GetProcessTimes(handle, *[ctypes.byref(x) for x in times])
    memory = Memory(cb=ctypes.sizeof(Memory))
    ctypes.windll.psapi.GetProcessMemoryInfo(handle, ctypes.byref(memory), memory.cb)
    return (times[2].value + times[3].value) / 1e7, memory.a / 1e6


def fight(args, out, state, sink):
    """sink: None, "file", or a writer.json-like dict."""
    os.makedirs(out, exist_ok=True)
    env = dict(os.environ)
    tel = []
    if sink:
        if sink == "file":
            tel = ["--telemetry", "file:" + os.path.abspath(os.path.join(out, "telemetry.jsonl.zst"))]
        else:
            env["OPENBC_TELEMETRY_PASSWORD"] = sink["password"]
            tel = ["--telemetry", sink["url"], "--telemetry-user", sink["user"]]
        tel += ["--telemetry-run", "cost-" + os.path.basename(out), "--telemetry-scene", "cost",
                "--telemetry-build", args.build, "--telemetry-personal"]
    data = os.path.join(args.bins, "data", "vanilla-1.1")
    log = os.path.join(out, "server.log")
    server = subprocess.Popen(
        [os.path.join(args.bins, "openbc-server.exe"), "--bind", "127.0.0.77", "-p", "22999",
         "--no-master", "--data", data, "--manifest",
         os.path.join(ROOT, "manifests", "vanilla-1.1.json"), "--log-file", log,
         "--tick-report", *tel],
        cwd=out, env=env, stdout=subprocess.DEVNULL, creationflags=OWN_GROUP)
    try:
        time.sleep(1)
        ships = ["galaxy", "sovereign", "akira", "vorcha", "warbird", "ambassador", "nebula", "keldon"]
        subprocess.run(
            [os.path.join(args.bins, "openbc-bot.exe"), "--join", "127.0.0.77:22999", "--from",
             "127.0.0.78", "--count", str(args.bots), "--mind", "7", "--ship",
             ",".join(ships[:args.bots]), "--data", data, "--answers",
             os.path.join(ROOT, "manifests", "vanilla-1.1-answers.txt"), "--duration",
             str(args.seconds)],      # the bots stay quiet: what is measured is the server
            cwd=out, env=env, stdout=subprocess.DEVNULL, creationflags=QUIET, check=False)
        time.sleep(2)
        server.send_signal(signal.CTRL_BREAK_EVENT)
        server.wait(30)
    finally:
        if server.poll() is None:
            server.kill()           # an interrupted run leaves no server on the port
            server.wait(30)
    cpu, peak = process_cost(server)
    with open(log, encoding="utf-8", errors="replace") as f:
        text = f.read()
    minutes = [tuple(map(int, x)) for x in re.findall(
        r"Last minute: (\d+) ticks, longest (\d+) us, mean (\d+) us, (\d+) over", text)]
    spread = [tuple(map(int, x)) for x in re.findall(
        r"half under (\d+) us, 95% under (\d+), 99% under (\d+)", text)]
    lost = re.search(r"(\d+) events were lost", text)
    # A run too short for its reports would show no ticks, none late, and so no cost.
    if not minutes or len(minutes) < args.seconds // 60 or len(spread) != len(minutes):
        raise SystemExit("%s was not measured: %d reports of a minute in %s"
                         % (state, len(minutes), log))
    ticks = sum(m[0] for m in minutes)
    # of several minutes, the worst percentiles
    return {"state": state, "ticks": ticks,
            "mean_us": round(sum(m[0] * m[2] for m in minutes) / max(1, ticks)),
            "p50_us": max((x[0] for x in spread), default=0),
            "p95_us": max((x[1] for x in spread), default=0),
            "p99_us": max((x[2] for x in spread), default=0),
            "longest_us": max((m[1] for m in minutes), default=0),
            "late": sum(m[3] for m in minutes), "cpu_s": round(cpu, 2), "peak_mb": round(peak, 1),
            "kills": text.count(" destroyed by "), "lost": int(lost[1]) if lost else 0}


def record(store, rows):
    query = urllib.parse.urlencode({"query": "INSERT INTO openbc.cost FORMAT JSONEachRow",
                                    "input_format_skip_unknown_fields": 1})
    request = urllib.request.Request(
        store["url"] + "/?" + query, "\n".join(map(json.dumps, rows)).encode(),
        {"X-ClickHouse-User": store["user"], "X-ClickHouse-Key": store["password"]})
    with urllib.request.urlopen(request, timeout=30) as reply:
        reply.read()


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("bins")
    parser.add_argument("out")
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--seconds", type=int, default=190)
    parser.add_argument("--bots", type=int, default=8)
    parser.add_argument("--store")
    parser.add_argument("--build", default="unnamed")
    parser.add_argument("--machine", default="lab")
    args = parser.parse_args()
    args.bins, args.out = os.path.abspath(args.bins), os.path.abspath(args.out)

    hung = socket.socket()          # accepted by the system, read by nobody
    hung.bind(("127.0.0.1", 0))
    hung.listen(64)
    nobody = socket.socket()        # bound and not listening: refused
    nobody.bind(("127.0.0.1", 0))

    def at(s):
        return {"url": "http://127.0.0.1:%d" % s.getsockname()[1], "user": "writer",
                "password": "none"}

    states = [("off", None), ("file", "file"), ("gone", at(nobody)), ("saturated", at(hung))]
    store = None
    if args.store:
        with open(args.store, encoding="utf-8-sig") as f:
            store = json.load(f)
        states.insert(2, ("shipping", store))
    results = []
    for n in range(args.rounds):
        turn = n % len(states)      # in turns, so that none is always first
        for state, sink in states[turn:] + states[:turn]:
            said = fight(args, os.path.join(args.out, f"{n}-{state}"), state, sink)
            said.update(build=args.build, machine=args.machine)
            results.append(said)
            print(json.dumps(said), flush=True)
    with open(os.path.join(args.out, "cost.json"), "w", encoding="utf-8") as f:
        json.dump(results, f, indent=1)
    if store:
        record(store, results)
    off = [r for r in results if r["state"] == "off"]
    bad = sorted({r["state"] for r in results
                  if r["late"] > max(x["late"] for x in off)
                  or r["ticks"] < min(x["ticks"] for x in off) * 0.98})
    print("no state costs ticks" if not bad else "ticks are lost or late: " + ", ".join(bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
