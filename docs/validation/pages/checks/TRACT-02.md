# TRACT-02: Tractoring a ship at rest or flying away pulls the same. Other pairs of ships are untried.

[All checks](../README.md) > [Tractor beams](../categories/tractor-beams.md) > TRACT-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Hold stationary and moving targets of unequal mass

**It passes when:** Measure relative separation, drift, damping, rotation, source load and energy

## Proof

Marauder on a Galaxy at rest and flying off (z-tow): same pull and same top speed under the beam. The client tells of the beam only by chance, on both servers. To do: other pairs of ships

**Finding:** checked

**Test or tool:** tools/stock_controls.py

**Issue:** 213

**Fixed or seen in:** 3b2e4b5

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-z3-tow"></a>z3-tow | 2026-12-27 | beam not announced |  | original 1.1 dedicated server | 3b2e4b5 (bin25) | Matched | The client kept the beam to itself, so the server does not know of it, the same as in all three originals |
| <a id="run-z1-tow"></a>z1-tow<br><a id="run-z2-tow"></a>z2-tow | 2026-12-27 |  |  | original 1.1 dedicated server | 3b2e4b5 (bin25) | Matched | The beam pulls at 2.34 a second and holds the ship to a speed of 5.4 of 6.3, as on the original (y1, y2). The battery drains 2 percent slower than there, by its double updates |
