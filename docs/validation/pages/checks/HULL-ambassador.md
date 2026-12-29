# HULL-ambassador: Its hull, shields and systems take damage and repair like the original in repeated flights. Some finer points are not yet compared.

[All checks](../README.md) > [Ship roster](../categories/ship-roster.md) > HULL-ambassador

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** ambassador — Establish availability and team. Spawn, maneuver, fire every group, take damage, repair, die, respawn and join late

**It passes when:** Verify species, shape, child IDs, arcs, all six faces, special abilities, HP and snapshots. Document unavailable selections

## Proof

Flown as scene roster1 2: every weapon group fired, shot on all six faces and the hull, repair, flight and turns, death and respawn, the other player joining late; original and ours, 3 or more runs each. No reading of ours (c57a110) lies outside the original's runs. To do: child IDs, arcs and special abilities are not compared reading by reading; per-run grading still finds single readings apart

**Test or tool:** data/vanilla-1.1/ships/ambassador/ship.json

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | roster scene | roster1 4 2db717dd | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | No hull, shield or system reading outside the original over more runs (tools/roster_table.py) |
| 2026-12-28 | roster scene | roster1 4 2db717dd | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | No hull, shield or system reading outside the original over more runs (tools/roster_table.py) |
| 2026-12-28 | roster scene | roster1 4 2db717dd | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | No hull, shield or system reading outside the original over more runs (tools/roster_table.py) |
