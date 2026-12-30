# TRACT-02: Towing and being tugged at behave as on the original; holding, which only a mod can switch on, does too.

[All checks](../README.md) > [Tractor beams](../categories/tractor-beams.md) > TRACT-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Hold stationary and moving targets of unequal mass

**It passes when:** Measure relative separation, drift, damping, rotation, source load and energy

## Proof

**Undrawn, not proven the same as drawn:** 1 of the 4 runs listed here (scene towhold) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Reachable by a player (tow): Marauder on a Galaxy at rest and flying off (z-tow), same pull and top speed under the beam. By lab order (hold mode, for mods): towhold, a Vor'cha holds a Galaxy flying at 60 percent; distance at each step within 1 unit, 6 headless runs each. To do: rotation, energy, other pairs of ships. Beam told to the others (a fault of the original, original-defects.md; only runs alike in it are compared): towhold 6 of 6 on the original, 6 of 6 on ours

**Finding:** checked

**Test or tool:** tools/stock_controls.py

**Issue:** 213

**Fixed or seen in:** de7846dd

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-towhold-20261229"></a>towhold-20261229 | 2026-12-29 |  | towhold 1 b49f2c85 | original 1.1 dedicated server | de7846dd | Matched | 6 runs each, distance at every step within 1 unit |
| <a id="run-z3-tow"></a>z3-tow | 2026-12-27 | beam not announced |  | original 1.1 dedicated server | 3b2e4b5 (bin25) | Matched | The client kept the beam to itself, so the server does not know of it, the same as in all three originals |
| <a id="run-z1-tow"></a>z1-tow<br><a id="run-z2-tow"></a>z2-tow | 2026-12-27 |  |  | original 1.1 dedicated server | 3b2e4b5 (bin25) | Matched | The beam pulls at 2.34 a second and holds the ship to a speed of 5.4 of 6.3, as on the original (y1, y2). The battery drains 2 percent slower than there, by its double updates |
