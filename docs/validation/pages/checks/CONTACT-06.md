# CONTACT-06: Staying a minute in one nebula is the same. Going in and out, and other maps, are untried.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Enter, remain, overlap and exit nebula volumes

**It passes when:** Compare damage interval, sensors, shielding, weapon behavior and persistent effects

## Proof

Three pairs in one nebula for a minute (z-nebula): the same. To do: going in and out, overlapping nebulae, the other maps

**Finding:** checked

**Test or tool:** tests/test_collision_damage.c

**Issue:** 218

**Fixed or seen in:** 3b2e4b5

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-27 |  |  | 3b2e4b5 (bin25) | Matched | Hull and shields after every 5 s for a minute, at most 0.4 percent outside the three originals |
| 2026-12-27 |  |  | 3b2e4b5 (bin25) | Matched | Hull and shields after every 5 s for a minute, at most 0.4 percent outside the three originals |
| 2026-12-27 |  |  | 3b2e4b5 (bin25) | Matched | Hull and shields after every 5 s for a minute, at most 0.4 percent outside the three originals |
