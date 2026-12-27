#!/usr/bin/env python3
"""Put the shape of each ship's hull, as measured on a running original, in the data.

  stock_lab.py LAB dedi --survey 2 --seconds 15 --log shapes.log
  hull_shapes.py shapes.log data/vanilla-1.1

Writes ships/*/hull.json: the box around the hull in the ship's own frame (right,
forward, up), and which cells of a grid laid over it the hull passes through. Each
text is one layer, lowest first; its cells go right, then forward, four to a digit.
"""
import json
import os
import sys

CELLS = (24, 40, 12)


def main():
    log, data = sys.argv[1:]
    boxes, layers = {}, {}
    with open(log, encoding="latin-1") as f:
        for line in f:
            f_ = line.rstrip("\n").split("\t")
            if f_[2] == "box":
                boxes[int(f_[3])] = [[float(v) for v in p.split()] for p in f_[4:6]]
            elif f_[2] == "cells":
                layers.setdefault(int(f_[3]), {})[int(f_[4])] = f_[5]
    for folder in sorted(os.listdir(os.path.join(data, "ships"))):
        path = os.path.join(data, "ships", folder)
        with open(os.path.join(path, "ship.json"), encoding="utf-8") as f:
            species = json.load(f)["species_id"]
        half = layers.get(species, {})
        if species not in boxes or len(half) != 2 * CELLS[2]:
            print(f"{folder}: not measured")
            continue
        shape = {"low": boxes[species][0], "high": boxes[species][1], "cells": CELLS,
                 "filled": [half[2 * z] + half[2 * z + 1] for z in range(CELLS[2])]}
        with open(os.path.join(path, "hull.json"), "w", encoding="utf-8", newline="\n") as f:
            json.dump(shape, f, indent=2)
            f.write("\n")


if __name__ == "__main__":
    main()
