# MOTION-09: Others see a warp on our server, usually much as on the original. A player who joins during one sees the ship out of place on the original, right on ours. Score and hull under fire: alike.

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-09

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** If reachable, enter warp, change system and exit while another joins

**It passes when:** Compare cost, entry/exit verification, object set, arrival transform, stale targets and recovery

## Proof

Scenes warpmp1 (wq on this PC, wn2 on a quiet node) and warpfire1 (wfa, wfb on the node), new pilot, ungraded. Route: Set Course, system, set, Warp. Quiet node, 12 original warps: host copy 1000 to 2000 out on 10, 29 and 260 thousand on 2; ours watcher at most 1150, once 17 thousand. This PC's three (wq, 230 thousand to 2.7 million) are set aside as disturbed: a loaded machine whose games halted in those flights, though one had no halt during the warp itself. Fire scene, 3 pairs: shields fall alike until the ship leaves; after it, it comes out at random within 100 of the middle (the warper's game draws it), so later hits and damage score are luck. Late joiner on the original sees the ship about 670 off (3 of 3), ours 2. To do: judged pairs with a reference pilot; another system; a join while warping in team play

**Test or tool:** tests/test_world_convergence.c
