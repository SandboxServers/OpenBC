#!/usr/bin/env python3
"""Put where shots hurt each system, as a running original tells it, in the data.

  stock_lab.py LAB dedi --survey 1 --seconds 35 --log points.log
  damage_points.py points.log data/vanilla-1.1

Writes "damage_point" in ships/*/subsystems.json and in the pods and nacelles of
ships/*/serialization.json. For most it is their position. A system outside the hull has
it on the hull.
"""
import json
import math
import os
import sys


def measured(log):
    """{ship number: {name of the system: (its position, its point)}}"""
    ships = {}
    with open(log, encoding="latin-1") as f:
        for line in f:
            f_ = line.rstrip("\n").split("\t")
            if f_[2] != "point":
                continue
            ships.setdefault(int(f_[3]), {})[f_[5]] = [
                [float(v) for v in p.split()] for p in f_[6:8]]
    return ships


def point_of(item, points):
    """By its name; a few have another one in the data, and only their place tells."""
    if item["name"] in points:
        return points[item["name"]][1]
    return next((hurt for at, hurt in points.values()
                 if math.dist(at, item["position"]) < 1e-3), None)


def put(items, points):
    """Give the systems their points, and say how many have one."""
    count = 0
    for item in items:
        if "position" in item:
            item.pop("damage_point", None)
            point = point_of(item, points)
            if point:
                item["damage_point"] = point
                count += 1
        count += put(item.get("children", []), points)
    return count


def main():
    log, data = sys.argv[1:3]
    ships = measured(log)
    for folder in sorted(os.listdir(os.path.join(data, "ships"))):
        path = os.path.join(data, "ships", folder)
        with open(os.path.join(path, "ship.json"), encoding="utf-8") as f:
            points = ships.get(json.load(f)["species_id"])
        if points is None:
            print(f"{folder}: not measured")
            continue
        count = 0
        for name in ("subsystems.json", "serialization.json"):
            with open(os.path.join(path, name), encoding="utf-8", newline="") as f:
                text = f.read()
            items = json.loads(text)
            count += put(items, points)
            new = json.dumps(items, indent=2, ensure_ascii=False) + "\n"
            with open(os.path.join(path, name), "w", encoding="utf-8",
                      newline="\r\n" if "\r\n" in text else "\n") as f:
                f.write(new)
        print(f"{folder}: {count} points, {len(points)} measured")


if __name__ == "__main__":
    main()
