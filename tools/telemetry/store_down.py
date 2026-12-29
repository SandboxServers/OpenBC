#!/usr/bin/env python3
"""A stopped or hung store must not slow the server: the same bot fight told to a store
that answers, one that is not there, and one that takes the connection and says nothing.

    python tools/telemetry/store_down.py BINS OUT [--stopped writer.json]

--stopped names a store whose container has been stopped by hand, reached as usual (through
its tunnel, say). Windows only, like cost.py, whose fight this is."""

import argparse
import json
import os
import socket
import sys
import time

import cost


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("bins")
    parser.add_argument("out")
    parser.add_argument("--stopped")
    parser.add_argument("--seconds", type=int, default=130)
    parser.add_argument("--bots", type=int, default=8)
    args = parser.parse_args()
    args.bins, args.out = os.path.abspath(args.bins), os.path.abspath(args.out)
    os.makedirs(args.out, exist_ok=True)
    args.sink = "http"

    hung = socket.socket()                      # accepted by the system, read by nobody
    hung.bind(("127.0.0.1", 0))
    hung.listen(64)
    nobody = socket.socket()                    # bound and not listening: refused
    nobody.bind(("127.0.0.1", 0))
    targets = [("off", None)]
    for name, s in (("gone", nobody), ("hung", hung)):
        path = os.path.join(args.out, name + ".json")
        with open(path, "w", encoding="utf-8") as f:
            json.dump({"url": "http://127.0.0.1:%d" % s.getsockname()[1],
                       "user": "writer", "password": "none"}, f)
        targets.append((name, path))
    if args.stopped:
        targets.append(("stopped", args.stopped))

    results, bad = [], []
    for name, path in targets:
        args.store = path
        began = time.monotonic()
        said = cost.fight(args, os.path.join(args.out, name), path is not None)
        said.update(store=name, wall_s=round(time.monotonic() - began, 1))
        with open(os.path.join(args.out, name, "server.log"), encoding="utf-8",
                  errors="replace") as f:
            said["said"] = [x.split("] ", 3)[-1].strip() for x in f if "events were lost" in x]
        results.append(said)
        print(json.dumps(said), flush=True)
    off = results[0]
    for r in results[1:]:
        if r["late"] or r["ticks"] < off["ticks"] * 0.98 or r["wall_s"] > off["wall_s"] + 6:
            bad.append(r["store"])
        if not r["said"]:
            bad.append(r["store"] + " lost rows without saying so")
    with open(os.path.join(args.out, "store_down.json"), "w", encoding="utf-8") as f:
        json.dump(results, f, indent=1)
    print("the server is not slowed" if not bad else "NOT as it should be: " + ", ".join(bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
