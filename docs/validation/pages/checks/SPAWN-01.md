# SPAWN-01: Reads as a pass in three runs a server; needs three drawn pairs.

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Choose ship, cancel, reselect and simultaneously spawn nearby

**It passes when:** Compare start location, rotation, team, allocation, collision grace and observer visibility

## Proof

1 January, build c24bc48a, m2a (world consistency's flights; read from the recordings by evidence engineering with its own code). All undrawn and the scene is not shown to be the same undrawn, so none of it closes the check. Scene m2spawn, three of each: a waiting player is listed without a ship; at every moment every screen has each ship at the same place (0 units apart), facing (within 0.8 degrees), name, kind and number, no number twice; the third player, coming in where the first is, is placed 10 away with full hull and shields on both; two returning at once both get in and every screen ends with the same three ships; team table alike. Cancel and reselect not flown: the ship menu sends nothing before Start (MissionMenusShared.SelectSpecies, read). Seen beside it: after two return together, ours' kept death score (DIFF-01) of one returner is missing on one screen in three of three.

**Test or tool:** tests/test_ship_init_parity.c
