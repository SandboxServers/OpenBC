# HULL-ambassador: 1 January 2027, longer watch: small shield or part differences remain. The closing rule is agreed (hull-rule.md); its flights are not flown.

[All checks](../README.md) > [Ship roster](../categories/ship-roster.md) > HULL-ambassador

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** ambassador — Establish availability and team. Spawn, maneuver, fire every group, take damage, repair, die, respawn and join late

**It passes when:** Verify species, shape, child IDs, arcs, all six faces, special abilities, HP and snapshots. Document unavailable selections

## Proof

Flown as scene roster1 2: every weapon group fired, shot on all six faces and the hull, repair, flight and turns, death and respawn, the other player joining late; original and ours, 3 or more runs each. No reading of ours (c57a110) lies outside the original's runs. To do: child IDs, arcs and special abilities are not compared reading by reading; per-run grading still finds single readings apart 1 January: the rule under which this row closes is agreed (hull-rule.md); no flight under it yet.

**Test or tool:** data/vanilla-1.1/ships/ambassador/ship.json

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-w8-1-roster1-ambassador"></a>w8-1-roster1-ambassador<br><a id="run-w8-2-roster1-ambassador"></a>w8-2-roster1-ambassador<br><a id="run-w8-3-roster1-ambassador"></a>w8-3-roster1-ambassador | 2027-01-01 | 124a3331 roster1 longer watch | roster1 6 668da9ad | 81d884e1922c | 124a3331 3d65a9068905 | Inconclusive | Per ship over 3 pairs (tools/roster_table.py): 1 reading: a part about 1.5 points lower. The scene's own grade still finds small differences |
| <a id="run-inv1-roster1-ambassador"></a>inv1-roster1-ambassador<br><a id="run-inv2-roster1-ambassador"></a>inv2-roster1-ambassador<br><a id="run-inv3-roster1-ambassador"></a>inv3-roster1-ambassador | 2027-01-01 | 124a3331 roster1 | roster1 5 7eb9c589 | 81d884e1922c | 124a3331 3d65a9068905 | Inconclusive | No confirmed difference while this ship was the target; the scene differs on others |
| <a id="run-y1-roster1-ambassador"></a>y1-roster1-ambassador<br><a id="run-y2-roster1-ambassador"></a>y2-roster1-ambassador<br><a id="run-y3-roster1-ambassador"></a>y3-roster1-ambassador | 2026-12-28 | roster scene | roster1 4 2db717dd | 81d884e1922c | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | No hull, shield or system reading outside the original over more runs (tools/roster_table.py) |
