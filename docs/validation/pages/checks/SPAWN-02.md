# SPAWN-02: Passes its scene's rule; joining onto a moving ship is still to fly (scene m2moving).

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Compare creation from owner, host and observer for healthy and damaged objects

**It passes when:** Match species, name, set, vectors, subsystems, children, power, ammunition, cloak and stream consumption

## Proof

1 January, build c24bc48a, m2a (world consistency's flights; read from the recordings by evidence engineering with its own code). All undrawn and the scene is not shown to be the same undrawn, so none of it closes the check. Scene m2damaged, three pairs: the late joiner's copy against the owner's has the same kind, number, place, facing, cloak, parts, hull and shields (within 0.4 points) on ours; its torpedo count is full (200) where the owner has fired one (199), on both servers alike. The only damage was to shields, so 'damaged' hull and systems are not shown: needs a flight with them. 1 January, version 2 of the scene, three drawn flights of each server, all steps done (m2-drawn-world, world consistency's; read again by evidence engineering with its own code). Damaged hull (52.55 then 54.12) and two systems: the late joiner's copy against the owner's has species, name, ship number, place, facing, cloak, power and map alike, and hull, shields and all systems within 0.4 points on ours and on the original; torpedoes read 200 for the joiner where the owner has 199, on both alike. The original's dedicated host, which keeps a view of its own, is within 0.6; ours keeps no such view to read. Not shown: vectors of a ship under way (it was held still). Healthy objects: read in SPAWN-01's drawn flights. The orchestrator's decision, 1 January: the host's view of ours' server counts as met by design, a dedicated server draws no ship. What stands for it: ours' log that it passed the owner's ship on to the joiner (openbc-server.exe.out, 'forwarding spawn', three of three) and the tapped packets; that log does not record the ship's state, and the original's dedicated host does keep a state that can be read (above).

**Test or tool:** tests/test_ship_init_parity.c
