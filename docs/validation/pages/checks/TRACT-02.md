# TRACT-02: Tractoring a ship at rest or flying away pulls the same. Other pairs of ships are untried.

[All checks](../README.md) > [Tractor beams](../categories/tractor-beams.md) > TRACT-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Hold stationary and moving targets of unequal mass

**It passes when:** Measure relative separation, drift, damping, rotation, source load and energy

## Proof

Marauder on a Galaxy at rest and flying off (z-tow): same pull and same top speed under the beam. The client tells of the beam only by chance, on both servers. To do: other pairs of ships

**Finding:** checked

**Test or tool:** tools/stock_controls.py

**Issue:** 213

**Fixed or seen in:** 3b2e4b5

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-27 | beam not announced |  | 3b2e4b5 (bin25) | Matched | The client kept the beam to itself, so the server does not know of it, the same as in all three originals |
| 2026-12-27 |  |  | 3b2e4b5 (bin25) | Matched | The beam pulls at 2.34 a second and holds the ship to a speed of 5.4 of 6.3, as on the original (y1, y2). The battery drains 2 percent slower than there, by its double updates |
| 2026-12-27 |  |  | 3b2e4b5 (bin25) | Matched | The beam pulls at 2.34 a second and holds the ship to a speed of 5.4 of 6.3, as on the original (y1, y2). The battery drains 2 percent slower than there, by its double updates |
