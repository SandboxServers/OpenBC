# MOTION-05: Our own test shows a late update no longer undoes a newer one. Not compared with the original.

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Reverse two full samples at times 3.0 and 4.1 with X 0 and 6, then duplicate

**It passes when:** Newest full position wins in both orders. Verify final X 6 and intermediate correction

## Proof

test_world_convergence: a late update no longer undoes a newer one. Not compared with the original

**Note:** Prior c483f14 replay diverged

**Test or tool:** tests/test_world_convergence.c
