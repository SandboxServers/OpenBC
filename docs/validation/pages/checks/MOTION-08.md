# MOTION-08: Reachable in multiplayer (Orbit Planet, Intercept). On map 7 ours puts the ship where the original does, in both players' views, including a stop short of the sun in the way (3 pairs). Cancellation under damage or tow, targeting and weapons during it: not tried

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Check reachability of in-system warp and cancellation under damage or tow

**It passes when:** Compare start, motion, interruption, targetability, weapons and return to impulse

## Proof

Scene warpin7 1, pairs pc1-3 (fights-sweeps, 2026-12-30, farm, undrawn, ours f3d26d97): end points within the spread of the original's own runs

**Test or tool:** tests/test_world_convergence.c
