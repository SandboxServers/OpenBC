# SPAWN-02: A late joiner sees an untouched-hull ship as the owner does; a damaged hull or system is not flown.

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Compare creation from owner, host and observer for healthy and damaged objects

**It passes when:** Match species, name, set, vectors, subsystems, children, power, ammunition, cloak and stream consumption

## Proof

1 January, build c24bc48a, m2a (world consistency's flights; read from the recordings by evidence engineering with its own code). All undrawn and the scene is not shown to be the same undrawn, so none of it closes the check. Scene m2damaged, three pairs: the late joiner's copy against the owner's has the same kind, number, place, facing, cloak, parts, hull and shields (within 0.4 points) on ours; its torpedo count is full (200) where the owner has fired one (199), on both servers alike. The only damage was to shields, so 'damaged' hull and systems are not shown: needs a flight with them.

**Test or tool:** tests/test_ship_init_parity.c
