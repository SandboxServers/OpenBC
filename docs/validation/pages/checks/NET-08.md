# NET-08: A silent client of 36 seconds is treated alike. Longer silences and a client that never confirms are untried.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Silence a client for 25, 35, 44 and 46 s in a match; then let it send but never acknowledge for 60 s; also stop one before it has an ID

**It passes when:** Dropped only after 45 s without any packet; missing acknowledgements never drop a player, a message is given up after 360 s; an idle server speaks after 5 s

## Proof

36 s of silence match in three pairs. 44 and 46 s, and a client that never acknowledges, are still to do

**Finding:** checked

**Note:** Found by the source audit of 2026-12-27

**Test or tool:** tools/stock_door.py

**Issue:** 221

**Fixed or seen in:** 91d3d1c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-d2-door-NET-08"></a>d2-door-NET-08<br><a id="run-d3-door-NET-08"></a>d3-door-NET-08<br><a id="run-d4-door-NET-08"></a>d4-door-NET-08 | 2026-12-27 | a client that sends nothing for 36 s |  | original 1.1 dedicated server | 91d3d1c (bin22) | Matched | it stays, nobody notices, and the line arrives, on both |
