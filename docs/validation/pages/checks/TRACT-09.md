# TRACT-09: A tractor beam held with every system at full runs out after the same time as on the original and cannot be started again.

[All checks](../README.md) > [Tractor beams](../categories/tractor-beams.md) > TRACT-09

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Start a tractor beam at 6 and at 4 percent of the main battery, then hold one while the battery falls through 1 percent with the backup full

**It passes when:** Start refused under 5 percent, beam ends under 1 percent, backup does not count, same moment on host and observers

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene towbattery) flew without a drawn screen, where that is not shown to read the same as a drawn one. It says nothing yet about players who see the game.

towbattery: the beam ends after 99.4 to 99.8 s on both and a new start is refused, 3 runs each. To do: the 5 and 1 percent limits one by one, the backup battery, what an observer sees. Beam told to the others (a fault of the original, original-defects.md; only runs alike in it are compared): towbattery 3 of 3 on each. Judged by the tool: paths and whether the beam is on, towbattery matched in 3 of 3

**Finding:** checked

**Note:** Found by the source audit of 2026-12-27

**Issue:** 213

**Fixed or seen in:** de7846dd

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-towbattery-20261229"></a>towbattery-20261229 | 2026-12-29 |  | towbattery 1 5e8047c9 | original 1.1 dedicated server | de7846dd | Matched | 3 runs each: beam ends after 99.4 to 99.8 s, restart refused |
