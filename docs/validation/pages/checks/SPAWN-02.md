# SPAWN-02: A late joiner sees a hurt ship as its owner does, moving or not, and is sent the same fields as on the original; one place reading misses its first rule, and new flights are to be judged by a rule at set times.

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Compare creation from owner, host and observer for healthy and damaged objects

**It passes when:** Match species, name, set, vectors, subsystems, children, power, ammunition, cloak and stream consumption

## Proof

1 January, build c24bc48a, m2a (world consistency's flights; read from the recordings by evidence engineering with its own code). All undrawn and the scene is not shown to be the same undrawn, so none of it closes the check. Scene m2damaged, three pairs: the late joiner's copy against the owner's has the same kind, number, place, facing, cloak, parts, hull and shields (within 0.4 points) on ours; its torpedo count is full (200) where the owner has fired one (199), on both servers alike. The only damage was to shields, so 'damaged' hull and systems are not shown: needs a flight with them. 1 January, version 2 of the scene, three drawn flights of each server, all steps done (m2-drawn-world, world consistency's; read again by evidence engineering with its own code). Damaged hull (52.55 then 54.12) and two systems: the late joiner's copy against the owner's has species, name, ship number, place, facing, cloak, power and map alike, and hull, shields and all systems within 0.4 points on ours and on the original; torpedoes read 200 for the joiner where the owner has 199, on both alike. The original's dedicated host, which keeps a view of its own, is within 0.6; ours keeps no such view to read. Not shown: vectors of a ship under way (it was held still). Healthy objects: read in SPAWN-01's drawn flights. The orchestrator's decision, 1 January: the host's view of ours' server counts as met by design, a dedicated server draws no ship. What stands for it: ours' log that it passed the owner's ship on to the joiner (openbc-server.exe.out, 'forwarding spawn', three of three) and the tapped packets; that log does not record the ship's state, and the original's dedicated host does keep a state that can be read (above). 1 January, scene m2moving version 2, three drawn pairs with the link tapped, all steps done (read by evidence engineering): species, ship number, cloak alike; hull within 0.4, shields 0, systems 0.79, on both. Place: both servers put the ship about 235 units ahead at the joiner's first row, 31 at 2 s, 4 at 4 s, 2 at 8 s and within 1 unit from 10 s. By the rule as written it misses: the largest gap under way is 233.3 to 236.4 on the original and 236.9 to 239.8 on ours, 2.4 past the original's largest plus the margin of 1. The largest gap is that first row, whose size depends on the moment it is taken; a rule reading at set times after the join would have to be set before new flights. Velocity (2.81 against 2.77) and facing (28.7 against 28.4 degrees) are inside their margins. Also missing: the orchestrator's ruling lets the tapped packets stand for our server's own view only if compared field by field with the original host's readable state; that comparison is not made (no reader for the ship-creation message). 1 January, the packets compared field by field (the orchestrator's ruling), from the three pairs above: the creation message to the joiner is 106 bytes with one layout on both; class, ship number, species, team, slot, name, set, orientation and speed alike; place 0.31 to 0.46 units from the owner's at the moment of sending on both; 45 of the 46 state bytes the same in all six runs, and the one that varies is the system under repair, within 0.4 points of the owner's on each server; the hull byte is the owner's hull. The original host's readable state agrees with its own message (hull within 0.4). Neither message carries shields. No difference found.

**Test or tool:** tests/test_ship_init_parity.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-mv1-m2moving"></a>mv1-m2moving<br><a id="run-mv2-m2moving"></a>mv2-m2moving<br><a id="run-mv3-m2moving"></a>mv3-m2moving | 2027-01-01 | joining onto a ship under way | m2moving 2 824e24a5 | original 1.1 dedicated server 81d884e1922c | c24bc48a ea4a502b98d9 | Inconclusive | Same behaviour on both; the joiner's first row is up to 239.8 units off on ours and 236.4 on the original. |
