"""RUN-03: python docs/validation/run03-grade.py FOLDER"""
import glob
import json
import math
import os
import sys

for d in sorted(glob.glob(os.path.join(sys.argv[1], "*-client"))):
    steps = json.load(open(os.path.join(d, "steps.json")))
    order = next(s for s in steps if s["what"].startswith("repair "))["began"]
    logs, moved, ids = {}, {}, {}
    for g in ("alpha", "beta"):
        rows = [line.rstrip("\n").split("\t") for line in
                open(os.path.join(d, g + ".log"), errors="replace")]
        logs[g] = [r for r in rows if len(r) > 3]
        ship = [r for r in logs[g] if r[2] == "ship" and r[3] == "Alpha"]
        ids[g] = ship[-1][4] if ship else None
        moved[g] = next((round(float(r[1]) - order, 1) for r in ship
                         if float(r[1]) > order and math.hypot(*map(float, r[9:12])) > 0.05), None)
    parts = {}
    for g, rows in logs.items():
        last, whole = {}, []
        for r in rows:
            if r[2] == "parts" and r[3] == ids[g]:
                whole += [x for x in r[5].split("|") if x]
                if r[4] == "1":
                    last, whole = whole, []
        parts[g] = [v for group in last for v in group.split(",")]
    worst = None
    if len(parts["alpha"]) == len(parts["beta"]) and parts["alpha"]:
        worst = max((abs(float(a) - float(b)) for a, b in zip(parts["alpha"], parts["beta"])
                     if a != "*" and b != "*"), default=0.0)
    battery = [s["answer"] for s in steps if s["what"] == "battery"]
    print(os.path.basename(d), "moves again after", moved, "Beta's view of Alpha differs at most", worst,
          "| battery", battery)
