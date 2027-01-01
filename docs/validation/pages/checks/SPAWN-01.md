# SPAWN-01: Places, teams and numbers alike in drawn flights; the ships never overlapped, so collision grace is not shown.

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Choose ship, cancel, reselect and simultaneously spawn nearby

**It passes when:** Compare start location, rotation, team, allocation, collision grace and observer visibility

## Proof

1 January, build c24bc48a (read from the recordings by evidence engineering with its own code), scene m2spawn: three drawn flights of each server (m2-drawn), all steps done; three undrawn before them read the same. A waiting player is listed without a ship. At every moment every screen has each ship at the same place (0 units apart), facing (within 0.8 degrees), name, kind and number, no number twice; player numbers agree; the team column ends the same on all screens and on both servers (the original's screens differ for one second on the way). Hull and shields full. Two returning at once both get in and every screen ends with the same three ships. Not shown: collision grace. The third ship was ordered to the first's spot and the lab's own pilot moved it 10 units back, on both servers in all flights ('moved over' in its log); the radii are 3.24 and 3.93. Needs a scene in which the pilot leaves it there. Cancel and reselect not flown: the ship menu sends nothing before Start (MissionMenusShared.SelectSpecies, read).

**Test or tool:** tests/test_ship_init_parity.c
