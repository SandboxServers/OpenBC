# MOTION-06: Our own test covers reordered heading and position. Speed and a lost full position are not covered.

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Reorder separate speed, direction, up, offset and whole samples, lose baseline then recover

**It passes when:** Compare field freshness, temporary base, quantization, next full correction and reset on new life

## Proof

test_world_convergence: heading and position are timed apart. Speed, up and a lost whole position are not covered

**Test or tool:** tests/test_world_convergence.c
