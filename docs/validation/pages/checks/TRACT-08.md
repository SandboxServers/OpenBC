# TRACT-08: Losing the emitters while towing, the towed ship's death and its cloaking go as on the original.

[All checks](../README.md) > [Tractor beams](../categories/tractor-beams.md) > TRACT-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Switch mode, disable power, break emitter, cloak or kill either party while attached

**It passes when:** Check one release, load removal, late join and no retained influence

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene towcloak, towhurt, towwreck) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

towhurt 3: with the ship astern, destroying the forward emitter leaves the beam on; destroying the aft one too ends it; repairing the forward one does not start it again; matched in 6 of 6. Not tested: a new start in reach after repair (ordered from 82 to 84 units, further than the beam was seen to fire). Versions 1 and 2 damaged nothing (the order named no system) and count for nothing. towwreck: the ship held destroys itself, the holder flies off; same positions on both. To do: mode switch, power, cloak, late join. Beam told to the others (a fault of the original, original-defects.md; only runs alike in it are compared): towhurt and towwreck 6 of 6 on each The flights were handed in with --new-pilot; both records of each pair name pilot fd340aaedc77, whose proof as the reference came afterwards. fights-m0 MA1-3 (towcloak, d9c16759), undrawn: two matched, one inconclusive.

**Finding:** checked

**Test or tool:** tools/stock_controls.py

**Issue:** 213

**Fixed or seen in:** de7846dd

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-towcloak-MA1-TRACT-08"></a>towcloak-MA1-TRACT-08<br><a id="run-towcloak-MA2-TRACT-08"></a>towcloak-MA2-TRACT-08<br><a id="run-towcloak-MA3-TRACT-08"></a>towcloak-MA3-TRACT-08 | 2027-01-01 | target cloaks while towed | towcloak 1 a0beb5f1 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Inconclusive | tow, cloak, decloak, tow again: two pairs matched against all three originals, one inconclusive |
| <a id="run-towwreck-20261229"></a>towwreck-20261229 | 2026-12-29 |  | towwreck 2 c14aefa7 | original 1.1 dedicated server | de7846dd | Matched | 6 runs each, same distances; the wreck stays put |
| <a id="run-towhurt3-20261229"></a>towhurt3-20261229 | 2026-12-29 |  | towhurt 3 50467739 | original 1.1 dedicated server | 26cce1b6 | Matched | Six runs each, all matched: the beam ends when the emitter holding the ship is destroyed, and a repaired emitter does not start it again. |
| <a id="run-towhurt-20261229"></a>towhurt-20261229 | 2026-12-29 |  | towhurt 2 f67e20d3 | original 1.1 dedicated server | de7846dd | Inconclusive | The order that damages the emitters named no system, on both games: nothing was damaged. |
