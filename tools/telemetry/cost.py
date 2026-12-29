#!/usr/bin/env python3
"""What telemetry costs the server: the same bot fight with it off and on, in turns.

    python tools/telemetry/cost.py BINS OUT [--rounds 3] [--seconds 190] [--bots 8]
                                   [--sink file|http --store writer.json]

BINS holds openbc-server.exe, openbc-bot.exe and data/. Said for each run: the server's
own minute reports (ticks, mean and longest, late ones), its processor time and memory,
and with it on the rows and what was lost. Windows only, like the lab. Everything is on
loopback addresses of its own and no master is told."""

import argparse
import json
import os
import re
import signal
import subprocess
import sys
import time

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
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


def fight(args, out, on):
    os.makedirs(out, exist_ok=True)
    env = dict(os.environ)
    tel = []
    if on:
        if args.sink == "file":
            tel = ["--telemetry", "file:" + os.path.abspath(os.path.join(out, "telemetry.jsonl"))]
        else:
            with open(args.store, encoding="utf-8-sig") as f:
                store = json.load(f)
            env["OPENBC_TELEMETRY_PASSWORD"] = store["password"]
            tel = ["--telemetry", store["url"], "--telemetry-user", store["user"]]
        tel += ["--telemetry-run", os.path.basename(out), "--telemetry-scene", "cost",
                "--telemetry-personal"]
    data = os.path.join(args.bins, "data", "vanilla-1.1")
    log = os.path.join(out, "server.log")
    server = subprocess.Popen(
        [os.path.join(args.bins, "openbc-server.exe"), "--bind", "127.0.0.77", "-p", "22999",
         "--no-master", "--data", data, "--manifest",
         os.path.join(ROOT, "manifests", "vanilla-1.1.json"), "--log-file", log,
         "--tick-report", *tel],
        cwd=out, env=env, stdout=subprocess.DEVNULL, creationflags=OWN_GROUP)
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
    cpu, peak = process_cost(server)
    with open(log, encoding="utf-8", errors="replace") as f:
        text = f.read()
    minutes = [tuple(map(int, x)) for x in re.findall(
        r"Last minute: (\d+) ticks, longest (\d+) us, mean (\d+) us, (\d+) over", text)]
    said = {"telemetry": "on" if on else "off", "cpu_s": round(cpu, 2), "peak_mb": round(peak, 1),
            "ticks": sum(m[0] for m in minutes),
            "mean_us": round(sum(m[0] * m[2] for m in minutes) / max(1, sum(m[0] for m in minutes))),
            "longest_us": max((m[1] for m in minutes), default=0),
            "late": sum(m[3] for m in minutes), "long_ticks": text.count("Long tick"),
            "kills": text.count(" destroyed by ")}
    if on and args.sink == "file":
        path = os.path.join(out, "telemetry.jsonl")
        with open(path, "rb") as f:
            said["rows"] = sum(1 for _ in f)
        said["mb"] = round(os.path.getsize(path) / 1e6, 1)
    return said


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("bins")
    parser.add_argument("out")
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--seconds", type=int, default=190)
    parser.add_argument("--bots", type=int, default=8)
    parser.add_argument("--sink", choices=("file", "http"), default="file")
    parser.add_argument("--store")
    args = parser.parse_args()
    args.bins, args.out = os.path.abspath(args.bins), os.path.abspath(args.out)
    results = []
    for n in range(args.rounds):
        for on in (n % 2 == 0, n % 2 != 0):     # in turns, so that neither is always first
            said = fight(args, os.path.join(args.out, f"{n}-{'on' if on else 'off'}"), on)
            results.append(said)
            print(json.dumps(said), flush=True)
    with open(os.path.join(args.out, "cost.json"), "w", encoding="utf-8") as f:
        json.dump(results, f, indent=1)


if __name__ == "__main__":
    sys.exit(main())
