# NET-10: Stopping the server during a game looks alike. In the lobby, at the results and with packet loss it is untried.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-10

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Stop the server in lobby, combat and results, with 0 and 30 percent loss

**It passes when:** Every client leaves at once, not after 45 s; the goodbye has the next number and is repeated every 0.5 s until acknowledged, 15 s at most

## Proof

Stopping during a game matches in three pairs, without loss on the line. Lobby, results and loss are still to do

**Finding:** checked

**Note:** Found by the source audit of 2026-12-27

**Test or tool:** tools/stock_door.py

**Issue:** 221

**Fixed or seen in:** 91d3d1c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-d2-door-NET-10"></a>d2-door-NET-10<br><a id="run-d3-door-NET-10"></a>d3-door-NET-10<br><a id="run-d4-door-NET-10"></a>d4-door-NET-10 | 2026-12-27 | the server stops during a game |  | original 1.1 dedicated server | 91d3d1c (bin22) | Matched | both within 1 s on both servers |
