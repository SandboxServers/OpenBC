#!/usr/bin/env python3
"""Put the shape of each ship's hull, as measured on a running original, in the data.

  stock_lab.py LAB dedi --survey 2 --cells "48 80 96" --rays 160 --points --seconds 300 --log shapes.log
  hull_shapes.py shapes.log data/vanilla-1.1 48 80 96

The three numbers are the cells across, along and up, the same for both. A single copy
takes minutes for all ships; several can share them, each from another ship on (the
order "ship" of the pilot), and their logs be put one after the other. The starbase is
measured only when asked for, with --ship 30 and a grid of its own: 40 48 96.

Writes ships/*/hull.json: the box around the hull in the ship's own frame (right,
forward, up), and which cells of a grid laid over it the hull passes through. "runs"
has one text a layer, lowest first; its cells go right, then forward (see packed).
With the points, on grids under 96 cells across, "surface" has for each filled cell of a layer three digits more: where
in the cell a point of the hull is, in sixteenths.
The boxes of the shield bubbles are measured apart (shield_box.py); those a file
already has are kept.

The data holds a 96 160 192 grid: on a 48 80 96 one a shot could pass the hull by
half a cell or more and still count as a hit.
"""
import base64
import json
import os
import sys

DIGITS = 120        # of a layer in one line


def packed(layer, cells):
    """A layer's hex digits as base64 of the lengths of its runs, empty and filled in
    turn from an empty one, seven bits to a byte, low ones first."""
    bits = bin(int(layer, 16))[2:].zfill(cells)
    out, filled, at = bytearray(), "0", 0
    while at < cells:
        end = bits.find("1" if filled == "0" else "0", at)
        end = cells if end < 0 else end
        run = end - at
        while run >= 128:
            out.append(run & 127 | 128)
            run >>= 7
        out.append(run)
        filled, at = "1" if filled == "0" else "0", end
    return base64.b64encode(bytes(out)).decode().rstrip("=")


def main():
    log, data = sys.argv[1:3]
    cells = [int(n) for n in sys.argv[3:]] or [24, 40, 12]
    parts = cells[0] * cells[1] // 4 // DIGITS
    boxes, layers, points = {}, {}, {}
    with open(log, encoding="latin-1") as f:
        for line in f:
            f_ = line.rstrip("\n").split("\t")
            if f_[2] == "box":
                boxes[int(f_[3])] = [[float(v) for v in p.split()] for p in f_[4:6]]
            elif f_[2] == "cells":
                layers.setdefault(int(f_[3]), {})[int(f_[4])] = f_[5]
            elif f_[2] == "points":
                at = points.setdefault((int(f_[3]), int(f_[4])), {})
                at[int(f_[5])] = f_[6]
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
        # From 96 cells across the middle of a cell does as well as a point in it
        if cells[0] < 96 and any(key[0] == species for key in points):
            surface = []
            for z in range(cells[2]):
                text = ""
                for n in range(parts):
                    chunks = points.get((species, parts * z + n), {})
                    text += "".join(chunks[k] for k in sorted(chunks))
                filled = sum(bin(int(d, 16)).count("1") for d in shape["filled"][z])
                if len(text) != 3 * filled:
                    sys.exit(f"{folder}: layer {z} has {len(text) // 3} points, not {filled}")
                surface.append(text)
            shape["surface"] = surface
        shape["runs"] = [packed(layer, cells[0] * cells[1]) for layer in shape.pop("filled")]
        was = os.path.join(path, "hull.json")
        if os.path.exists(was):         # the shield bubble's box is measured apart
            with open(was, encoding="utf-8") as f:
                old = json.load(f)
            shape.update((k, old[k]) for k in ("shield_low", "shield_high") if k in old)
        with open(was, "w", encoding="utf-8", newline="\n") as f:
            json.dump(shape, f, indent=2)
            f.write("\n")


if __name__ == "__main__":
    main()
