# HULL-kessokheavy: 1 January 2027, longer watch: the ship scene's main differences are gone. The closing rule is agreed (hull-rule.md); its flights are not flown.

[All checks](../README.md) > [Ship roster](../categories/ship-roster.md) > HULL-kessokheavy

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** kessokheavy — Establish availability and team. Spawn, maneuver, fire every group, take damage, repair, die, respawn and join late

**It passes when:** Verify species, shape, child IDs, arcs, all six faces, special abilities, HP and snapshots. Document unavailable selections

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 9 runs listed here (scene roster4) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Flown as scene roster4 2: every weapon group fired, shot on all six faces and the hull, repair, flight and turns, death and respawn, the other player joining late; original and ours, 3 or more runs each. Ours (c57a110) takes a little more hull from the first phaser volley in some runs (combat: the original's damage falls every 0.507 s at its frame rate, ours every 0.5) and one torpedo's damage a step early. To do: species, shape, child IDs and arcs are not compared reading by reading 1 January: the rule under which this row closes is agreed (hull-rule.md); no flight under it yet.

**Test or tool:** data/vanilla-1.1/ships/kessokheavy/ship.json

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-w8-1-roster4-kessokheavy"></a>w8-1-roster4-kessokheavy<br><a id="run-w8-2-roster4-kessokheavy"></a>w8-2-roster4-kessokheavy<br><a id="run-w8-3-roster4-kessokheavy"></a>w8-3-roster4-kessokheavy | 2027-01-01 | 124a3331 roster4 longer watch | roster4 5 a4b79461 | 81d884e1922c | 124a3331 3d65a9068905 | Inconclusive | Per ship over 3 pairs (tools/roster_table.py): no reading of all three of ours beyond the original's. The scene's own grade still finds small differences |
| <a id="run-inv1-roster4-kessokheavy"></a>inv1-roster4-kessokheavy<br><a id="run-inv2-roster4-kessokheavy"></a>inv2-roster4-kessokheavy<br><a id="run-inv3-roster4-kessokheavy"></a>inv3-roster4-kessokheavy | 2027-01-01 | 124a3331 roster4 | roster4 4 29578097 | 81d884e1922c | 124a3331 3d65a9068905 | Inconclusive | Scene differs; confirmed 39 of 112: shuttle faces 2 and 3, Kessok heavy face 3 |
| <a id="run-y1-roster4-kessokheavy"></a>y1-roster4-kessokheavy<br><a id="run-y2-roster4-kessokheavy"></a>y2-roster4-kessokheavy<br><a id="run-y3-roster4-kessokheavy"></a>y3-roster4-kessokheavy | 2026-12-28 | roster scene | roster4 2 8e3c2486 | 81d884e1922c | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | The first volley takes a little more hull than the original in some runs, and a torpedo lands a step early |
