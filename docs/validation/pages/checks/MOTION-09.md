# MOTION-09: Warp between places matches, late join and captains too. Open: a map change mid-warp froze the warper (mend untested); after a warp to an earlier map the server has them on the current one.

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-09

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** If reachable, enter warp, change system and exit while another joins

**It passes when:** Compare cost, entry/exit verification, object set, arrival transform, stale targets and recovery

## Proof

Earlier (system warp): Others see a warp on our server, usually much as on the original. A player who joins during one sees the ship out of place on the original, right on ours. Score and hull under fire: alike.. Scenes warpmp1 (wq on this PC, wn2 on a quiet node) and warpfire1 (wfa, wfb on the node), new pilot, ungraded. Route: Set Course, system, set, Warp. Quiet node, 12 original warps: host copy 1000 to 2000 out on 10, 29 and 260 thousand on 2; ours watcher at most 1150, once 17 thousand. This PC's three (wq, 230 thousand to 2.7 million) are set aside as disturbed: a loaded machine whose games halted in those flights, though one had no halt during the warp itself. Fire scene, 3 pairs: shields fall alike until the ship leaves; after it, it comes out at random within 100 of the middle (the warper's game draws it), so later hits and damage score are luck. Late joiner on the original sees the ship about 670 off (3 of 3), ours 2. To do: judged pairs with a reference pilot; another system; a join while warping in team play. Places 2026-12-30, farm, undrawn, two clients, fights-sweeps: places8 pa1-3 (fcb644bf, ours killed the ship on its way home) and pm1-3 (mend f3d26d97, home alive 3 of 3); places2, placespos pc1-3, placesdeath 2 pd1-3, placesjoin pc1-3; placestorp/placesbeam pb1-3 (torpedo hit a ship gone 3 of 3, original 0) and pe1-3 on dd2e02fb (0 of 3). Not tried: a map change or a disconnect during the trip, captains, team modes, a drawn original pair. 1e410aae: placesjoin, placesjoinback, places8 pg1-3 alike; placesrotate pg1-3 froze 3/3, controls 0/6; margin ph1-2 rotatem: froze up to 3.2 s after arrival, not from 3.4; placesback pg1-3. Captains on 629a3e69 ph1-3, maps 8 and 9: none at a departed player

**Test or tool:** tests/test_world_convergence.c
