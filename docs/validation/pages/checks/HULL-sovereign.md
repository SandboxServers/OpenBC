# HULL-sovereign: Its hull, shields and systems take damage and repair like the original in repeated flights. Some finer points are not yet compared.

[All checks](../README.md) > [Ship roster](../categories/ship-roster.md) > HULL-sovereign

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** sovereign — Establish availability and team. Spawn, maneuver, fire every group, take damage, repair, die, respawn and join late

**It passes when:** Verify species, shape, child IDs, arcs, all six faces, special abilities, HP and snapshots. Document unavailable selections

## Proof

Takes damage, dies, respawns: deaths and new ships the same, in three pairs (scene deaths 1, a1-deaths to a3-deaths, build d751882). To do: firing each group, maneuvering, repair, joining late Flown as scene roster2 2: every weapon group fired, shot on all six faces and the hull, repair, flight and turns, death and respawn, the other player joining late; original and ours, 3 or more runs each. No reading of ours (c57a110) lies outside the original's runs. To do: child IDs, arcs and special abilities are not compared reading by reading; per-run grading still finds single readings apart

**Test or tool:** data/vanilla-1.1/ships/sovereign/ship.json

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-y1-roster2-sovereign"></a>y1-roster2-sovereign<br><a id="run-y2-roster2-sovereign"></a>y2-roster2-sovereign<br><a id="run-y3-roster2-sovereign"></a>y3-roster2-sovereign | 2026-12-28 | roster scene | roster2 3 c59f4eb3 | 81d884e1922c | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | No hull, shield or system reading outside the original over more runs (tools/roster_table.py) |

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-a1-deaths"></a>a1-deaths<br><a id="run-a2-deaths"></a>a2-deaths<br><a id="run-a3-deaths"></a>a3-deaths | 2026-12-27 | takes damage, dies, respawns | deaths 1 a2e23536 | original 1.1 dedicated server | d751882 (bin26) | Matched | Deaths and new ships the same |
