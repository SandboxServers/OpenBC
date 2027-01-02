# HOST-03: Players find both servers by LAN search, refresh and see a stopped one go alike. The internet server list is not tried with the original.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Discover by LAN broadcast, direct IP and isolated master list independently

**It passes when:** Compare discovery, refresh, duplicates, timeout, stale entry removal and direct join

## Proof

LAN search from the original client's menus finds each server and lists mission, ping and players (tools/stock_join.py, fights-m1-menutime, three pairs); joining by address is what every lab flight does. Ours registers with a stand-in master (HOST-04). Not tried: the original client reading a master's list, refresh, duplicates, a stale entry going away 2 January, flight forensics, three drawn pairs on af0b9d44 (host03d5): two refreshes with the server up list it again, the third, after the server was stopped, stays empty, on both.

**Test or tool:** tests/test_gamespy.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-h03f1"></a>h03f1<br><a id="run-h03f2"></a>h03f2<br><a id="run-h03f3"></a>h03f3 | 2027-01-02 | lan-refresh-gone | host browse (test-only host scene and pilot order, not in the repo) | original 1.1 dedicated server | af0b9d44 | Match | refresh 1 and 2: list empties, then 1 entry about 3 s later; refresh 3 (server gone): list stays empty; same on both |
