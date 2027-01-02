# NET-10: When the server stops, every player's game leaves at once on both, on a clean line and on a bad one.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-10

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** Stop the server in lobby, combat and results, with 0 and 30 percent loss

**It passes when:** Every client leaves at once, not after 45 s; the goodbye has the next number and is repeated every 0.5 s until acknowledged, 15 s at most

## Proof

Shown by `packets`: Build 8856b4d8 against the original 81d884e1922c, farm with --tap, 2 January 2027, rule rules/net-10.md with both additions committed before these runs; scenes netstopplay, netstopchoosing and netstopresults, three pairs each, without loss (net10-clean3) and with 30 % loss (net10-loss3). Every player's game said the server was gone on both: without loss in 0.1 to 1.1 s on the original and within 0.13 s on ours, with loss within 3.4 s and 3.1 s. The goodbye had the next number on both, its repeats came 1, 2, 3, 4, 5 s apart and ended within 15 s, and none left more than 1 s after an acknowledgement had arrived. (The goodbye is repeated at those intervals, not every 0.5 s as the check's expectation had it.) One thing the original sends and ours does not: after its goodbye it also tells each player that the other one has gone; by then both have left on the goodbye.

Build 8856b4d8 against the original 81d884e1922c, farm with --tap, 2 January 2027, rule rules/net-10.md with both additions committed before these runs; scenes netstopplay, netstopchoosing and netstopresults, three pairs each, without loss (net10-clean3) and with 30 % loss (net10-loss3). Every player's game said the server was gone on both: without loss in 0.1 to 1.1 s on the original and within 0.13 s on ours, with loss within 3.4 s and 3.1 s. The goodbye had the next number on both, its repeats came 1, 2, 3, 4, 5 s apart and ended within 15 s, and none left more than 1 s after an acknowledgement had arrived. (The goodbye is repeated at those intervals, not every 0.5 s as the check's expectation had it.) One thing the original sends and ours does not: after its goodbye it also tells each player that the other one has gone; by then both have left on the goodbye. 2 January 2027, the difference mended (eafc28c7, pull request 571) and flown drawn: three pairs of netstopplay on a clean line (net10-drawn2). Every player's game said the server was gone, within 0.11 s on ours and 0.5 s on the original; on both the second player was told that the first had left; no crash, no hang and no error after the stop. Four further tries (one ours, three original) failed while joining, before any stop, and were flown again.

**Finding:** checked

**Test or tool:** tools/stock_door.py

**Issue:** 221

**Fixed or seen in:** eafc28c7

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-d2-door-NET-10"></a>d2-door-NET-10<br><a id="run-d3-door-NET-10"></a>d3-door-NET-10<br><a id="run-d4-door-NET-10"></a>d4-door-NET-10 | 2026-12-27 | the server stops during a game |  | original 1.1 dedicated server | 91d3d1c (bin22) | Matched | both within 1 s on both servers |

## What changed since

- e138b9e The FedStarbase's data, as a ship no player may choose
- 6e85cbf Beams break what they broke on the original: tractors, nacelles, not the tubes (#219, #214)
- 3b2e4b5 Hit ships where the original hits them
- 0fb96c0 Hits, engines, bots and joining as in the original, with the runs that show it
