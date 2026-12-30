# TRACT-03: Towing ahead, round a turn and braking moves the towed ship as on the original, which is very little.

[All checks](../README.md) > [Tractor beams](../categories/tractor-beams.md) > TRACT-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Tow while accelerating, braking and banking

**It passes when:** Measure trailing position, both trajectories and emitter engine penalty

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene towpath) flew without a drawn screen, where that is not shown to read the same as a drawn one. It says nothing yet about players who see the game.

towpath: both ships end within 1 unit of where they do on the original, 6 headless runs each. The towed Galaxy comes along only about 9 units while the tower flies 63, on both. Not measured: banking, the engine penalty of the emitters. Beam told to the others (a fault of the original, original-defects.md; only runs alike in it are compared): towpath 5 of 6 on each, and the one untold run of each came out the same

**Finding:** checked

**Test or tool:** tools/stock_controls.py

**Issue:** 213

**Fixed or seen in:** de7846dd

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-towpath-20261229"></a>towpath-20261229 | 2026-12-29 |  | towpath 2 7c32143f | original 1.1 dedicated server | de7846dd | Matched | 6 runs each, both ships where the original has them |
