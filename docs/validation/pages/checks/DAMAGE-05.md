# DAMAGE-05: A second torpedo on the same spot took more from three systems on ours than on the original. To be flown again with the corrected hull; holes and what passes through them are untried.

[All checks](../README.md) > [Hit resolution and destructive geometry](../categories/hit-resolution-and-destructive-geometry.md) > DAMAGE-05

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Hit same location repeatedly, open a hole, separate a section, shoot through it

**It passes when:** Compare changed collision surface, remaining parts, damage volumes, observer and late join

## Proof

Seen 1 January, scene repairtold, three drawn pairs on c24bc48a (repair08-drawn): the first torpedo lowers the same eight systems by alike amounts; the second lowers parts 6, 7 and 8 by 51.8 on ours and about 37 on the original (part 9 by 54 and 46), 3 of 3 each. Cause not shown; combat damage is changing where a line meets the hull (#496). Flown again on that mend.

**Finding:** seen

**Test or tool:** tests/test_combat_damage.c

**Fixed or seen in:** c24bc48a
