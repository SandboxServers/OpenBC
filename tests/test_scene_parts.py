#!/usr/bin/env python3
"""A scene names ships' parts as text, and the lab only says "no such system" when one is
wrong. Every part a scene sets or switches must be on that ship: the repair system is
"Engineering" on a Galaxy, "Repair" on a Sovereign and "Repair System" on a Vor'cha."""
import glob
import json
import os
import re
import unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
STEP = re.compile(r"(host condition (\w+) \S+|(beta )?switch) (\S+)")


def load(*path):
    with open(os.path.join(*path), encoding="utf-8") as f:
        return json.load(f)


def parts(found, names):
    if isinstance(found, dict):
        if "name" in found:
            names.add(found["name"].replace(" ", "_"))
        found = list(found.values())
    if isinstance(found, list):
        for one in found:
            parts(one, names)
    return names


class SceneParts(unittest.TestCase):
    def test_every_part_a_scene_names_is_on_that_ship(self):
        ships = {}
        for path in glob.glob(os.path.join(ROOT, "data", "vanilla-1.1", "ships", "*")):
            ships[load(path, "ship.json")["species_id"]] = parts(
                load(path, "subsystems.json"), set())
        wrong = []
        for path in glob.glob(os.path.join(ROOT, "docs", "validation", "scenes", "*.json")):
            for scene in load(path):
                for step in scene.get("steps", []):
                    m = STEP.match(step["do"])
                    if not m:
                        continue
                    who = m[2] or ("Beta" if m[3] else "Alpha")
                    ship = scene.get("setup", {}).get(who, {}).get("ship")
                    if ship in ships and m[4] not in ships[ship]:
                        wrong.append(f"{os.path.basename(path)}: '{step['do']}'")
        self.assertEqual(wrong, [])


if __name__ == "__main__":
    run = unittest.main(exit=False).result
    bad = len(run.failures) + len(run.errors)
    print(f"{run.testsRun - bad}/{run.testsRun} passed")
    raise SystemExit(1 if bad else 0)
