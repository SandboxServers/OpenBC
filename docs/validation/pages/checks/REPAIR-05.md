# REPAIR-05: Destroyed systems are not rebuilt on either server, and damaged ones beside them are repaired the same. Destroying a part while it is being repaired is not flown.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Destroy queued part and attempt rebuild, repeat with irreparable or critical part

**It passes when:** Match rebuilt state, caps, cannot-complete events, removal and later damage

## Proof

30 December, scene repairdead (tags VG, 3 pairs, flown undrawn, reference pilot): a tube, a tractor beam and a phaser bank of a Sovereign set to 0, two others damaged, two more damaged, then about 100 s without fire. On both the destroyed ones stayed at 0, and the others were repaired in the same order to the same health (within 0.4 percent, one reading step). To do: destroy a part that is in the queue or being worked on, hit a destroyed part again, a part that cannot be repaired.

**Test or tool:** tests/test_repair_completion_events.c
