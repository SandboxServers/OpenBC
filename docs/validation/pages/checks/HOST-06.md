# HOST-06: The server browser shows the same players, names and order after joins, leaves and respawns, as on the original.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-06

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Query after slot holes, rename, same names, respawn and departure

**It passes when:** Dedicated entry, human count, scores, teams and roster order agree with UI

## Proof

Three pairs (q8 to q10): two of one name (the second gets a 1), the first leaving, another taking the free seat: count, names and order the same, and Dedicated Server gone from the first player on. Respawn not flown; the answer holds no scores or teams 2026-12-29, farm (m0-checks, on 53602b3): three pairs, after a respawn: same count, names and order.

**Finding:** checked

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 53602b3

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-m0a1-respawn"></a>m0a1-respawn<br><a id="run-m0a2-respawn"></a>m0a2-respawn<br><a id="run-m0a3-respawn"></a>m0a3-respawn | 2026-12-29 | after a respawn |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | same count, names and order after the second player respawned |

## What changed since

- e138b9e The FedStarbase's data, as a ship no player may choose
- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- fd123d7 A ban list of any length is read whole
- LAB-10 is proven on Windows and Linux
