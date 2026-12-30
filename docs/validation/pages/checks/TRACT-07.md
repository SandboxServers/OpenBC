# TRACT-07: A ship lying between, and two ships holding one, go as on the original.

[All checks](../README.md) > [Tractor beams](../categories/tractor-beams.md) > TRACT-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Cross a third ship through beam and apply two tractors to one target

**It passes when:** Compare actual hit, combined forces, release order and reassignment

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene towcross, towthird) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

towthird: Alpha's beam does not fire at first with a third ship in the line (60 units off), and does later; two beams on one target move it from 60 to 52 units astern on both, 3 runs each. The third ship's place is not compared. towcross: a ship moved into the line stops the beam hitting the target and it hits neither until the ship is gone; no copy of either game ever recorded the holder's beam on the third ship (hit records read by hand; 10 runs of the original, 2 of ours). To do: release order with both firing, reassignment. Beam told to the others (a fault of the original, original-defects.md; only runs alike in it are compared): towthird, the first ship's in no run and the second ship's in 2 of 3 on each, so what the first ship's beam does is seen on its own screen only. Judged by the tool: paths and whether each holder's beam is on; towcross matched against 3 runs of the original, towthird has too few alike runs to be judged The towcross runs above were flown with a pilot not proven as the reference and do not count; flown again (tag UG, pilot fd340aaedc77 in both records of each pair) towcross matched 3 of 3.

**Finding:** checked

**Test or tool:** tools/stock_controls.py

**Issue:** 213

**Fixed or seen in:** de7846dd

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-UG1-towcross"></a>UG1-towcross<br><a id="run-UG2-towcross"></a>UG2-towcross<br><a id="run-UG3-towcross"></a>UG3-towcross | 2026-12-30 | two holders cross on one ship | towcross 1 c5745dac | original 1.1 dedicated server 81d884e1922c | 0bf80ace (towcross) 55508a5d4a9a | Matched | Matched in all 11 steps. |
| <a id="run-towthird-20261229"></a>towthird-20261229 | 2026-12-29 |  | towthird 1 e67901d5 | original 1.1 dedicated server | de7846dd | Matched | 3 runs each: same firing and positions |
