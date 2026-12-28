#!/usr/bin/env python3
"""Put the shape of each ship's hull, as measured on a running original, in the data.

  stock_lab.py LAB dedi --survey 2 --cells "48 80 96" --rays 160 --seconds 300 --log shapes.log
  hull_shapes.py shapes.log data/vanilla-1.1 48 80 96

The three numbers are the cells across, along and up, the same for both. A single copy
takes minutes for all ships; several can share them, each from another ship on (the
order "ship" of the pilot), and their logs be put one after the other.

Writes ships/*/hull.json: the box around the hull in the ship's own frame (right,
forward, up), and which cells of a grid laid over it the hull passes through. Each
text is one layer, lowest first; its cells go right, then forward, four to a digit.
The boxes of the shield bubbles are measured apart: run shield_box.py --write again
after this.
"""
import json
import os
import sys

DIGITS = 120        # of a layer in one line


def main():
    log, data = sys.argv[1:3]
    cells = [int(n) for n in sys.argv[3:]] or [24, 40, 12]
    parts = cells[0] * cells[1] // 4 // DIGITS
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
        found = layers.get(species, {})
        if species not in boxes or len(found) != parts * cells[2]:
            print(f"{folder}: not measured")
            continue
        shape = {"low": boxes[species][0], "high": boxes[species][1], "cells": cells,
                 "filled": ["".join(found[parts * z + n] for n in range(parts))
                            for z in range(cells[2])]}
        with open(os.path.join(path, "hull.json"), "w", encoding="utf-8", newline="\n") as f:
            json.dump(shape, f, indent=2)
            f.write("\n")


if __name__ == "__main__":
    main()
