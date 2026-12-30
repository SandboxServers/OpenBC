# HOST-06: Matched, but only in runs without graphics, which do not count for it; it has to be flown again with them.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Query after slot holes, rename, same names, respawn and departure

**It passes when:** Dedicated entry, human count, scores, teams and roster order agree with UI

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Three pairs (q8 to q10): two of one name (the second gets a 1), the first leaving, another taking the free seat: count, names and order the same, and Dedicated Server gone from the first player on. Respawn not flown; the answer holds no scores or teams 2026-12-29, farm (m0-checks, on 53602b3): three pairs, after a respawn: same count, names and order. Reopened 30 December: its three matching pairs (stock_host.py --scene states) flew without a drawn screen, and nothing proves that reads the same; 3 drawn pairs are missing.

**Finding:** checked

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 53602b3

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-m0a1-respawn"></a>m0a1-respawn<br><a id="run-m0a2-respawn"></a>m0a2-respawn<br><a id="run-m0a3-respawn"></a>m0a3-respawn | 2026-12-29 | after a respawn |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | same count, names and order after the second player respawned |
