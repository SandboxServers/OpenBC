# MOTION-02: Turning looks the same on both. Rolling and banking could not be measured.

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Pitch, yaw and roll both ways, diagonal turn, bank through 180 degrees

**It passes when:** Compare basis, rates, acceleration, overshoot and turn radius while stopped and moving

## Proof

Scene turns, 3 flights each (fights-world/r7c*, bin10): pitch and yaw both ways, roll both ways and all three at once, standing and at full ahead. How far the nose has turned after 2, 4 and 7 s agrees on the flying player's screen with a median difference of 0 degrees and at most 4 (first command); on the watching player's screen median 0, at most 9, in steps under way. Not measured: roll and banking through 180 degrees, because the pilot records only where the nose points

**Test or tool:** tests/test_world_convergence.c
