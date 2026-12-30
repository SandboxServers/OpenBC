# MOTION-09: Warp between places matches for those in the same place. A quitter's ship leaves with them; a new round waits for warpers. A player elsewhere holds the warper far off on the original only.

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-09

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** If reachable, enter warp, change system and exit while another joins

**It passes when:** Compare cost, entry/exit verification, object set, arrival transform, stale targets and recovery

## Proof

Earlier (system warp): Others see a warp on our server, usually much as on the original. A player who joins during one sees the ship out of place on the original, right on ours. Score and hull under fire: alike.. Scenes warpmp1 (wq on this PC, wn2 on a quiet node) and warpfire1 (wfa, wfb on the node), new pilot, ungraded. Route: Set Course, system, set, Warp. Quiet node, 12 original warps: host copy 1000 to 2000 out on 10, 29 and 260 thousand on 2; ours watcher at most 1150, once 17 thousand. This PC's three (wq, 230 thousand to 2.7 million) are set aside as disturbed: a loaded machine whose games halted in those flights, though one had no halt during the warp itself. Fire scene, 3 pairs: shields fall alike until the ship leaves; after it, it comes out at random within 100 of the middle (the warper's game draws it), so later hits and damage score are luck. Late joiner on the original sees the ship about 670 off (3 of 3), ours 2. To do: judged pairs with a reference pilot; another system; a join while warping in team play. Places 2026-12-30, farm, undrawn, two clients, fights-sweeps: places8 pa1-3 (fcb644bf, ours killed the ship on its way home) and pm1-3 (mend f3d26d97, home alive 3 of 3); places2, placespos pc1-3, placesdeath 2 pd1-3, placesjoin pc1-3; placestorp/placesbeam pb1-3 (torpedo hit a ship gone 3 of 3, original 0) and pe1-3 on dd2e02fb (0 of 3). Since (recordings by ship sweeps, farm, undrawn, two stock clients, fights-sweeps; read and checked against them by evidence engineering): Late join while a ship is away: mended (1e410aae), placesjoin, placesjoinback, places8 pg1-3 alike. Judged by tools/places_compare.py (place and position of each ship as each player has it, at each step's end): places8 pa1-3, pg1-3 and the drawn dl-wp1-3 all differ alike, in 27 readings: while one warps away (steps 7 to 13) or home (21, 22) and the other stays, the one who stays has the warper 14 to 44 thousand units out in the warper's new place on the original, near the middle on ours. Neither sees it, being in different places: kept as ours (DIFF-31). Disconnect: placesleave pf1-3 (dd2e02fb), a quit while away leaves the ship flying on the original's server and ours removes it (DIFF-27); a dropped line removes it on both. Captains (ours only, the original has none): placescaptains and placescaptains9 ph1-3 on 629a3e69, maps 8 and 9, none fired at a departed player. Change of map in mid-warp: on 1e410aae the warper's game stopped (placesrotate pg 3 of 3, controls 0 of 6). The new round now waits (DIFF-28). On 32aa2a33, the server code of main d68e70d0, ours: admin restart, time limit, kill limit and fresh-round warps in mid-warp ran with no game stopped (pm placeswaitadmin, placesfreshafter, placesfreshwarp, placeslimittime; pm, pn placeslimitkill; po own-place warps, 9 of 9). The original's game stops at a time limit or restart in mid-warp (pk placeslimittime, pj placesrestartmid, 3 of 3 each). A second Warp with the controls off, which only the pilot can press, stops both (pn placesfreshsame, 3 of 3). Warps to an earlier map: ship sweeps reports the server's place mended; not judged here. Not tried: team modes; damage or a tow during the trip. Drawn: three places8 pairs on main d68e70d0 (laptop-drawn, same machine, no halt over 36 ms in the steps); no screenshots were saved, so nobody has looked at the warp on screen

**Test or tool:** tests/test_world_convergence.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-dl-wp1"></a>dl-wp1<br><a id="run-dl-wp2"></a>dl-wp2<br><a id="run-dl-wp3"></a>dl-wp3 | 2026-12-30 | warp out and back between places, watched, drawn | places8 1 7ef87b9b | original 1.1 dedicated server 81d884e1922c | d68e70d0 | Different | Places, events and numbers alike; while one warps away or home and the other stays, the one who stays has the warper 14,000 to 41,000 out in the warper's new place on the original, near the middle on ours (tools/places_compare.py, 27 readings over the three pairs) |
