# HOST-03: Players find both servers by LAN search and by address. The internet server list is not tried with the original.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Discover by LAN broadcast, direct IP and isolated master list independently

**It passes when:** Compare discovery, refresh, duplicates, timeout, stale entry removal and direct join

## Proof

LAN search from the original client's menus finds each server and lists mission, ping and players (tools/stock_join.py, fights-m1-menutime, three pairs); joining by address is what every lab flight does. Ours registers with a stand-in master (HOST-04). Not tried: the original client reading a master's list, refresh, duplicates, a stale entry going away

**Test or tool:** tests/test_gamespy.c
