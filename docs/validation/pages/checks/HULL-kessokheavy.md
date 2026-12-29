# HULL-kessokheavy: Flies like the original except that two torpedo and phaser hits land slightly differently. A fix is being written.

[All checks](../README.md) > [Ship roster](../categories/ship-roster.md) > HULL-kessokheavy

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** kessokheavy — Establish availability and team. Spawn, maneuver, fire every group, take damage, repair, die, respawn and join late

**It passes when:** Verify species, shape, child IDs, arcs, all six faces, special abilities, HP and snapshots. Document unavailable selections

## Proof

Flown as scene roster4 2: every weapon group fired, shot on all six faces and the hull, repair, flight and turns, death and respawn, the other player joining late; original and ours, 3 or more runs each. Ours (c57a110) takes a little more hull from the first phaser volley in some runs (combat: the original's damage falls every 0.507 s at its frame rate, ours every 0.5) and one torpedo's damage a step early. To do: species, shape, child IDs and arcs are not compared reading by reading

**Test or tool:** data/vanilla-1.1/ships/kessokheavy/ship.json

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | roster scene | roster4 2 8e3c2486 | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | The first volley takes a little more hull than the original in some runs, and a torpedo lands a step early |
| 2026-12-28 | roster scene | roster4 2 8e3c2486 | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | The first volley takes a little more hull than the original in some runs, and a torpedo lands a step early |
| 2026-12-28 | roster scene | roster4 2 8e3c2486 | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | The first volley takes a little more hull than the original in some runs, and a torpedo lands a step early |
