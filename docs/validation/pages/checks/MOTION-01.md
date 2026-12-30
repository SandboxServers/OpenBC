# MOTION-01: Speeding up, stopping and reversing look the same on both. An emergency stop is not tried.

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Sweep stop, fractional and full forward, reverse, emergency stop and reversal

**It passes when:** Compare speed curve, acceleration, braking distance, cap and zero crossing

## Proof

Scene helm, 3 flights each (fights-world/r7b*, bin10): stop, quarter, half, full, reverse and full ahead into reverse. On the flying player's screen speed at 2, 5, 10 and 14 s of each step agrees within 0.01 on both servers (first command at 2 s: 1.31 and 1.62), top speed 7.6 and stopping distance 22.9 on both; the watching player's curves agree within 0.3. Not tried: any separate emergency stop. The speed curve is the owner's own game's; the server only passes it on

**Test or tool:** tests/test_world_convergence.c
