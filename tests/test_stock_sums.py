#!/usr/bin/env python3
"""tools/stock_sums.py: what it reads from the logs, and what keeps a fight from
counting."""
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_sums import faults, flew, heard, moves               # noqa: E402

done = []


def check(what, good):
    done.append(bool(good))
    print(("ok   " if good else "FAIL ") + what)


with tempfile.TemporaryDirectory() as folder:
    log = os.path.join(folder, "server.log")
    with open(log, "w") as f:
        f.write("slot=1 ship data checksum 0x1111, species 5\n"
                "slot=1 ship data checksum 0x2222, species 5\n"
                "slot=2 ship data checksum 0x3333, species 7\n")
    check("every value heard is kept", heard(log) == ({5: ["0x1111", "0x2222"],
                                                       7: ["0x3333"]}, 0))
    pilot = os.path.join(folder, "Alpha.log")
    rows = [("state", "ship 5 chosen"), ("state", "flying"), ("ship", "Alpha", "77"),
            ("parts", "77", "1", "*|*"), ("parts", "77", "1", "*|40"),
            ("parts", "88", "1", "10"), ("state", "dead"), ("state", "ship 5 chosen")]
    with open(pilot, "w") as f:
        f.write("".join(f"{i}\t{100 + 10 * i}\t" + "\t".join(r) + "\n"
                        for i, r in enumerate(rows)))
    check("seconds flying, ships and damage of its own ship", flew(pilot, "Alpha") == (50, 2, 1))
<<<<<<< HEAD
=======
    with open(pilot, "w") as f:
        f.write("0\t100\tstate\tflying\n1\t160\tship\tAlpha\t77\n")
    check("a log that ends in flight counts to its end", flew(pilot, "Alpha")[0] == 60)
>>>>>>> origin/main

side = {"values": ["0x1111"], "seconds flown": 100, "ships": 3, "reports with damage": 5}
good = {"thrown out": 0, "Alpha": dict(side), "Beta": dict(side)}
check("a fight with one value each counts", faults(good) == [])
for key, bad in (("values", []), ("values", ["0x1", "0x2"]), ("seconds flown", 0),
                 ("ships", 1), ("reports with damage", 0)):
    both = {**good, "Alpha": {**side, key: bad}, "Beta": {**side, key: bad}}
    check(f"not with {key} {bad} on both", faults(both))
check("nor with somebody put out", faults({**good, "thrown out": 1}))
check("a ship with one torpedo type is not asked for another",
      not any(m.startswith("ammo") for m in moves(6)) and "ammo 1" in moves(5))
print(f"{sum(done)}/{len(done)} passed")
sys.exit(0 if all(done) else 1)
