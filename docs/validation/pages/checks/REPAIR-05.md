# REPAIR-05: Destroyed systems are rebuilt on neither server, also when destroyed in the repair queue; the crews turn to the same others at the same times. Parts beyond repair are not flown.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Destroy queued part and attempt rebuild, repeat with irreparable or critical part

**It passes when:** Match rebuilt state, caps, cannot-complete events, removal and later damage

## Proof

30 December, scene repairdead (tags VG, 3 pairs, flown undrawn, reference pilot): a tube, a tractor beam and a phaser bank of a Sovereign set to 0, three others damaged, then 60 s without fire. On both the three destroyed ones stayed at 0, and the others were repaired in the same order to the same health (within 0.4 percent, one reading step). Then the tube was set back to 500, and 30 s later it still read 22 percent on both while the others went on being repaired. Scene repairkill (tags VH, 3 pairs): five damaged systems, then one the crews were working on and one more destroyed. On both, the two stayed at 0, and the other three were repaired to the same health (65.9, 63.9, 44.3 percent) beginning within one second of each other, counted from each system's own damage. Both scenes graded again on 30 December by version 2, which reads the systems' health (version 1 did not read it after the change): all 6 pairs MATCHED. To do: a system that cannot be repaired, hitting a destroyed one again.

**Test or tool:** tests/test_repair_completion_events.c
