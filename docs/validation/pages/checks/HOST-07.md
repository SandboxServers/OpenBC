# HOST-07: The server browser shows the same map, mission, time limit and password state for every choice tried.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Advertise every system, game type, password state and finite or unlimited time

**It passes when:** Compare underlying keys and rendered labels, select listing and join the advertised match

## Proof

All nine maps, and missions 1, 2, 3 and 5, empty lobby (y and z runs, fights-m1-query): the same answers, after missions 3 and 5 were named UVN and DEF as by the original. Time limit 5 and none. Password waits for HOST-11; selecting and joining from the list was done for Mission1 only. Password state: hostname *name and password 1, the same as the original (p5 to p7)

**Finding:** checked

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** ccdd4f8
