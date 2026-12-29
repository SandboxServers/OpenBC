# MOTION-07: Ships pushed into each other are moved apart as on the original. Thrust, collision and tractor together are not tried.

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Apply opposing engine thrust, collision and tractor together

**It passes when:** Compare linear and angular response with no duplicated impulse

## Proof

The host of the original pushes its own copies apart when they meet, without damage; OpenBC does so too now (tests/test_registry.c). To do: thrust, collision and tractor together

**Test or tool:** tests/test_world_convergence.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-27 |  | ram 1 dce81ae1 | 1b76482 (bin28) | Inconclusive | 6 steps. One original run lost no hull on the rammer, so the step is unclear |
| 2026-12-27 |  | ram 1 dce81ae1 | 1b76482 (bin28) | Inconclusive | 6 steps. The original's own runs are too far apart in one step |
| 2026-12-27 |  | ram 1 dce81ae1 | 1b76482 (bin28) | Different | 6 steps, the first that differs is 'fly 0'. The ships' numbers after the rammer stops are not those of the original |
| 2026-12-27 |  | ram 1 dce81ae1 | 1b76482 (bin28) | Matched | 6 steps. |
| 2026-12-27 |  | ram 1 dce81ae1 | 1b76482 (bin28) | Matched | 6 steps. |
| 2026-12-27 |  | ram 1 dce81ae1 | 1b76482 (bin28) | Matched | 6 steps. |
| 2026-12-27 |  | ram 1 dce81ae1 | 884d789 (bin27) | Matched | 6 steps. Within the limit, but about 2.4 points of hull harder in every pair: the host of the original brakes its copy of the rammer before the players notice the contact |
| 2026-12-27 |  | ram 1 dce81ae1 | 884d789 (bin27) | Matched | 6 steps. Within the limit, but about 2.4 points of hull harder in every pair: the host of the original brakes its copy of the rammer before the players notice the contact |
| 2026-12-27 |  | ram 1 dce81ae1 | 884d789 (bin27) | Matched | 6 steps. Within the limit, but about 2.4 points of hull harder in every pair: the host of the original brakes its copy of the rammer before the players notice the contact |
