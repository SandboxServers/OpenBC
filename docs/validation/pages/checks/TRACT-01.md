# TRACT-01: The towing beam fires at the same places as on the original: at those tried, straight ahead and astern close by and at no other.

[All checks](../README.md) > [Tractor beams](../categories/tractor-beams.md) > TRACT-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Try no target, each arc edge, increasing distance and a blocked line

**It passes when:** Compare attempt versus actual contact, projector, origin, contact events and rejection

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene towedge) flew without a drawn screen, where that is not shown to read the same as a drawn one. It says nothing yet about players who see the game.

towedge: target at twelve places; on both servers the beam fires only at 20 units ahead and astern, not at 45 degrees, abeam, above, below, or from 100 units off; with no target it does not fire. 10 runs each. The pull moved the target about 2 units in every run where the beam was told to the others and in none where it was not, to the same place on both. towfar: fires at 78. To do: the arc edges and the longest distance exactly; a blocked line is in TRACT-07. Beam told to the others (a fault of the original, original-defects.md; only runs alike in it are compared): towedge 9 of 10 on the original, 7 of 10 on ours. Judged by the tool: paths and whether each holder's beam is on. Where it fired and what it hit were also read by hand

**Finding:** checked

**Test or tool:** tools/stock_controls.py

**Issue:** 213

**Fixed or seen in:** de7846dd

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-towedge-20261229"></a>towedge-20261229 | 2026-12-29 |  | towedge 1 e20c2fa1 | original 1.1 dedicated server | de7846dd | Matched | 10 runs each: fires ahead and astern at 20 only, same places |
