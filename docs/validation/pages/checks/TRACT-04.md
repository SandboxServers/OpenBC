# TRACT-04: A ship that flies out of the towing beam's reach is let go as on the original.

[All checks](../README.md) > [Tractor beams](../categories/tractor-beams.md) > TRACT-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Pull across shortest and longest legal range

**It passes when:** Measure closing rate, force cap and near-contact behavior

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene towfar) flew without a drawn screen, where that is not shown to read the same as a drawn one. It says nothing yet about players who see the game.

Reachable by a player (tow): towfar, beam firing at 78 units, not firing by 231 when read, same on both, 6 headless runs each. Pull mode is reachable only by a mod or a lab order and is not flown. To do: the exact distance the tow breaks at, the shortest range. Beam told to the others (a fault of the original, original-defects.md; only runs alike in it are compared): towfar 6 of 6 on each

**Finding:** checked

**Test or tool:** tools/stock_controls.py

**Issue:** 213

**Fixed or seen in:** de7846dd

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-towfar-20261229"></a>towfar-20261229 | 2026-12-29 |  | towfar 1 326c9fdd | original 1.1 dedicated server | de7846dd | Matched | 6 runs each, firing at 78 units and off by 231, same distances |
