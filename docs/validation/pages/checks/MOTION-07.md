# MOTION-07: Ships pushed into each other are moved apart as on the original. Thrust, collision and tractor together are not tried.

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Apply opposing engine thrust, collision and tractor together

**It passes when:** Compare linear and angular response with no duplicated impulse

## Proof

The host of the original pushes its own copies apart when they meet, without damage; OpenBC does so too now (tests/test_registry.c). To do: thrust, collision and tractor together

**Test or tool:** tests/test_world_convergence.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-n4-ram"></a>n4-ram | 2026-12-27 |  | ram 1 dce81ae1 | original 1.1 dedicated server | 1b76482 (bin28) | Inconclusive | 6 steps. One original run lost no hull on the rammer, so the step is unclear |
| <a id="run-n3-ram"></a>n3-ram | 2026-12-27 |  | ram 1 dce81ae1 | original 1.1 dedicated server | 1b76482 (bin28) | Inconclusive | 6 steps. The original's own runs are too far apart in one step |
| <a id="run-n1-ram"></a>n1-ram | 2026-12-27 |  | ram 1 dce81ae1 | original 1.1 dedicated server | 1b76482 (bin28) | Different | 6 steps, the first that differs is 'fly 0'. The ships' numbers after the rammer stops are not those of the original |
| <a id="run-d1-ram"></a>d1-ram<br><a id="run-d2-ram"></a>d2-ram<br><a id="run-d3-ram"></a>d3-ram | 2026-12-27 |  | ram 1 dce81ae1 | original 1.1 dedicated server | 1b76482 (bin28) | Matched | 6 steps. |
| <a id="run-c1-ram"></a>c1-ram<br><a id="run-c2-ram"></a>c2-ram<br><a id="run-c3-ram"></a>c3-ram | 2026-12-27 |  | ram 1 dce81ae1 | original 1.1 dedicated server | 884d789 (bin27) | Matched | 6 steps. Within the limit, but about 2.4 points of hull harder in every pair: the host of the original brakes its copy of the rammer before the players notice the contact |
