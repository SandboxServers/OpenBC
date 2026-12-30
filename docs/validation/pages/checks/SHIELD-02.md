# SHIELD-02: Bolts into a shield until it gives way: what each shield hit lets through, and when it stops nothing, are the same on both. Area damage and adjacent facings are not tried.

[All checks](../README.md) > [Shields](../categories/shields.md) > SHIELD-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Apply less than, exact and excess remaining charge then hit again

**It passes when:** Compare absorbed amount, penetration, overload, breach events and adjacent faces

## Proof

30 December, scene shieldleft (tags VO, 3 pairs, flown undrawn): a Bird-of-Prey's 110-point bolts into a shuttle's rear shield, every damage event logged by the original's host (pilot with a scoring log, --new-pilot) and by ours. In two pairs the same bolt for bolt over the first sixteen: six held, then two let 54 through, two passed whole, two let 65 and 67. In the third the original let 19 through on four bolts from the fifth, where ours had six held and two at 54. By the source and ours alike, a hit is judged by the facing's strength as of the last recharge, so this depends on where the bolts fall against that clock. To do: exact zero, area damage, the neighbouring facings.

**Test or tool:** tests/test_combat_damage.c
