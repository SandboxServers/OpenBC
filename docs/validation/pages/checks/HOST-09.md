# HOST-09: The server list shows the same until a round ends. After that ours opens the next round and the original stays shut (on purpose).

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-09

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Poll before ready, playing, full, debrief, resetting and empty

**It passes when:** Compare advertised state, connectability and recovery time for each transition

## Proof

tools/stock_host.py --scene states, three pairs (states2 to states4, ours with --restart-after 0): empty, choosing a ship, flying, full (a newcomer is refused alike) and round over give the same answers (maximum players aside: the lab's seat limit does not reach the original's list). After the host restarts, the original still says debriefing and admits nobody; ours says open playing and admits (DIFF-04)

**Finding:** seen

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 880e766

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-states2"></a>states2<br><a id="run-states3"></a>states3<br><a id="run-states4"></a>states4 | 2026-12-28 | the browser and a newcomer at each stage |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 880e766 | Different | alike until the round ends; then as DIFF-04 |

## What changed since

- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- 1f03eb8 Finer hulls for every ship, odd ships put out, wrong settings refused
- e33fe30 Review: modules of the older interface refused, 96 banks past the shields, settings' lines, farm limits, pyc15
- 995634e The review's 22 points: settings files that can't be opened, beams of a player put out, and tools
