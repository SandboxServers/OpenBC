# HOST-06: The server browser lists players as the original does, with graphics.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-06

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Query after slot holes, rename, same names, respawn and departure

**It passes when:** Dedicated entry, human count, scores, teams and roster order agree with UI

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 6 runs listed here flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Three pairs (q8 to q10): two of one name (the second gets a 1), the first leaving, another taking the free seat: count, names and order the same, and Dedicated Server gone from the first player on. Respawn not flown; the answer holds no scores or teams 2026-12-29, farm (m0-checks, on 53602b3): three pairs, after a respawn: same count, names and order. Reopened 30 December: its three matching pairs (stock_host.py --scene states) flew without a drawn screen, and nothing proves that reads the same; 3 drawn pairs are missing. 30 December: three drawn pairs on 32c00b3e, the same up to the round end (laptop-drawn); what differs after a restart is HOST-09.

**Finding:** checked

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 32c00b3e

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-dl-host1"></a>dl-host1<br><a id="run-dl-host2"></a>dl-host2<br><a id="run-dl-host3"></a>dl-host3 | 2026-12-30 | after a respawn |  | original 1.1 dedicated server 81d884e1922c | 32c00b3e | Matched | same count, names and order up to the round end, after a respawn too; what differs after the restart is HOST-09 |
| <a id="run-m0a1-respawn"></a>m0a1-respawn<br><a id="run-m0a2-respawn"></a>m0a2-respawn<br><a id="run-m0a3-respawn"></a>m0a3-respawn | 2026-12-29 | after a respawn |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | same count, names and order after the second player respawned |

## What changed since

- e138b9e The FedStarbase's data, as a ship no player may choose
- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- fd123d7 A ban list of any length is read whole
- LAB-10 is proven on Windows and Linux
