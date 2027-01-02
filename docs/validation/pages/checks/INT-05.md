# INT-05: A lethal salvo on a ship that is repairing its warp core kills it on both servers; hitting the very moment a repair finishes could not be arranged.

[All checks](../README.md) > [Interactions](../categories/interactions.md) > INT-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Finish the repair of a critical system in the moment of a lethal hit

**It passes when:** The same order of events, and the same survivor, over repeated runs

## Proof

fights-m0 TF1-2 (scene repairhit, ebd431b4), undrawn: a Galaxy with the core at 300 under repair and the hull at 2000 dies to the salvo on all four runs, credited alike (226 points, once 225). With a full hull (TB1) it lives on both. Neither the lab nor a repeat series can place the end of a repair on the instant of a hit: the scene sets a condition, not a repair's remaining time, and with a lethal hull the ship dies however far the repair is.

**Test or tool:** tools/staged_fights.py
