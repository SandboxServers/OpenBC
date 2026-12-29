# HOST-09: The server list shows the same until a round ends. After that ours opens the next round and the original stays shut (on purpose).

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-09

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Poll before ready, playing, full, debrief, resetting and empty

**It passes when:** Compare advertised state, connectability and recovery time for each transition

## Proof

tools/stock_host.py --scene states, three pairs (states2 to states4, ours with --restart-after 0): empty, choosing a ship, flying, full (a newcomer is refused alike) and round over give the same answers (maximum players aside: the lab's seat limit does not reach the original's list). After the host restarts, the original still says debriefing and admits nobody; ours says open playing and admits (DIFF-04)

**Finding:** seen

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 880e766

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | the browser and a newcomer at each stage |  | work/m1-host, 880e766 | Different | alike until the round ends; then as DIFF-04 |
| 2026-12-28 | the browser and a newcomer at each stage |  | work/m1-host, 880e766 | Different | alike until the round ends; then as DIFF-04 |
| 2026-12-28 | the browser and a newcomer at each stage |  | work/m1-host, 880e766 | Different | alike until the round ends; then as DIFF-04 |

## What changed since

- b0de579 server.toml is held to the command line's ranges, and a wrong file starts nothing
- 2c001f8 Host removal: the order "boot NAME" on both hosts, and the scene hostboot (HOST-12)
- fd9d7f9 Console: answers go through the log's queue at every level
- no control characters in any log line
- 4e4a12f Server: a player who is put out holds no beams any more
- flown seconds count to the log's end
