# TRACT-08: The death of the ship a towing beam holds goes as on the original; losing the emitters while towing is not tested yet.

[All checks](../README.md) > [Tractor beams](../categories/tractor-beams.md) > TRACT-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Switch mode, disable power, break emitter, cloak or kill either party while attached

**It passes when:** Check one release, load removal, late join and no retained influence

## Proof

towhurt versions 1 and 2 damaged nothing (the order named the emitters with spaces, which finds no system, on both games), so their runs say nothing about losing emitters; version 3 is being flown. towwreck: the ship held destroys itself, the holder flies off; same positions on both. To do: mode switch, power, cloak, late join. Beam told to the others (a fault of the original, original-defects.md; only runs alike in it are compared): towwreck 6 of 6 on each

**Finding:** checked

**Test or tool:** tools/stock_controls.py

**Issue:** 213

**Fixed or seen in:** de7846dd

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-towwreck-20261229"></a>towwreck-20261229 | 2026-12-29 |  | towwreck 2 c14aefa7 | original 1.1 dedicated server | de7846dd | Matched | 6 runs each, same distances; the wreck stays put |
| <a id="run-towhurt-20261229"></a>towhurt-20261229 | 2026-12-29 |  | towhurt 2 f67e20d3 | original 1.1 dedicated server | de7846dd | Inconclusive | The order that damages the emitters named no system, on both games: nothing was damaged. |
