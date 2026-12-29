# POWER-04: Power sliders at four settings are reported the same. The extremes, reordering and their effect on the ship are untried.

[All checks](../README.md) > [Engineering and resource accounting](../categories/engineering-and-resource-accounting.md) > POWER-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Sweep each available slider through zero, minimum, 50, 100, 125 and UI maximum then reorder updates

**It passes when:** Compare requested percentage, timestamp, clamping, actual effect and displayed values

## Proof

Sliders 0, 50, 100 and 125: the settings are reported the same, in three pairs (scene controls 2, z1-controls to z3-controls, build 3b2e4b5). To do: minimum and UI maximum, reordered updates, what each does to the ship

**Test or tool:** tests/test_power_replication.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-z1-controls"></a>z1-controls<br><a id="run-z2-controls"></a>z2-controls<br><a id="run-z3-controls"></a>z3-controls | 2026-12-27 | sliders 0, 50, 100 and 125 | controls 2 d438f5d5 | original 1.1 dedicated server | 3b2e4b5 (bin25) | Matched | The settings are reported the same |
