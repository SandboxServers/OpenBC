# TRACT-01: The towing beam takes a ship straight ahead or astern and no other, as on the original.

[All checks](../README.md) > [Tractor beams](../categories/tractor-beams.md) > TRACT-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Try no target, each arc edge, increasing distance and a blocked line

**It passes when:** Compare attempt versus actual contact, projector, origin, contact events and rejection

## Proof

towedge: target at twelve places; on both servers the beam fires only at 20 units ahead and astern, not at 45 degrees, abeam, above, below, or from 100 units off; with no target it does not fire. 10 runs each. The pull moved the target about 2 units in 9 of 10 runs of the original and 7 of 10 of ours, to the same place. towfar: fires at 78. To do: the arc edges and the longest distance exactly; a blocked line is in TRACT-07

**Finding:** checked

**Test or tool:** tools/stock_controls.py

**Issue:** 213

**Fixed or seen in:** de7846dd

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-towedge-20261229"></a>towedge-20261229 | 2026-12-29 |  | towedge 1 e20c2fa1 | original 1.1 dedicated server | de7846dd | Matched | 10 runs each: fires ahead and astern at 20 only, same places |
