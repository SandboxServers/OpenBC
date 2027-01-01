# HOST-09: The server list is alike until a round ends. Kept on purpose (the owner, 2026-12-31): ours reopens after a reset, and a newcomer at a full server during the results is told why.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-09

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Poll before ready, playing, full, debrief, resetting and empty

**It passes when:** Compare advertised state, connectability and recovery time for each transition

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 6 runs listed here flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

tools/stock_host.py --scene states, three pairs (states2 to states4, ours with --restart-after 0): empty, choosing a ship, flying, full (a newcomer is refused alike) and round over give the same answers (maximum players aside: the lab's seat limit does not reach the original's list). After the host restarts, the original still says debriefing and admits nobody; ours says open playing and admits (DIFF-04) 2026-12-29, farm (m0-checks, on 53602b3): at the results, after one of two players has gone (both still list two), a newcomer is told Too many players by ours; the original shows Connecting... and says nothing more in 30 s. Three of three; earlier flights (states2 to states4) varied. With a free seat (JOIN-09, stays and restart, three pairs each) the original's newcomer is told nothing and gives up after 45 s as Timed Out, also when the host restarts; on the full server it was watched for 30 s only. Whether ours keeps its text is put to the owner, recommended: keep. 31 December: proposed as a deviation (DIFF-04, DIFF-41), awaiting the owner.

**Finding:** seen

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 53602b3

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-m0a1-results-newcomer"></a>m0a1-results-newcomer<br><a id="run-m0a2-results-newcomer"></a>m0a2-results-newcomer<br><a id="run-m0a3-results-newcomer"></a>m0a3-results-newcomer | 2026-12-29 | a newcomer at the results of a full server |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Different | ours says Too many players; the original shows Connecting... and says no more in 30 s; neither admits |
| <a id="run-states2"></a>states2<br><a id="run-states3"></a>states3<br><a id="run-states4"></a>states4 | 2026-12-28 | the browser and a newcomer at each stage |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 880e766 | Different | alike until the round ends; then as DIFF-04 |

## What changed since

- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- 1f03eb8 Finer hulls for every ship, odd ships put out, wrong settings refused
- e33fe30 Review: modules of the older interface refused, 96 banks past the shields, settings' lines, farm limits, pyc15
- 995634e The review's 22 points: settings files that can't be opened, beams of a player put out, and tools
