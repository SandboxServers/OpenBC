# NET-08: Dropped after 45 s on both. A client whose game stood still 60 s is told 'timed out' by both; ours left it standing 15 s first, now mended.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Silence a client for 25, 35, 44 and 46 s in a match; then let it send but never acknowledge for 60 s; also stop one before it has an ID

**It passes when:** Dropped only after 45 s without any packet; missing acknowledgements never drop a player, a message is given up after 360 s; an idle server speaks after 5 s

## Proof

**Undrawn, not proven the same as drawn:** 6 of the 15 runs listed here (scene stall) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

36 s of silence match in three pairs. 60 s with the client's game suspended (stall 3, three pairs, 2026-12-30): both servers remove it at 45 s and the other player's list loses it; the woken client leaves with 'timed out' on both and says goodbye. The original acknowledges it; ours did not, so the game resent it for 15 s and stood still. Mended (32c54ca4, three flights of the mend). 44 and 46 s with the game suspended match in three pairs each: kept at 44 s and its chat still arrives, removed at 46 s, with the same messages and player lists on both. Untried: a client that never acknowledges. Inferred, not checked: the campaign games reported as still showing connected may only have lost the pilot's line (it keeps 200; one of ours did).

**Finding:** checked

**Note:** Found by the source audit of 2026-12-27

**Test or tool:** tools/stock_door.py

**Issue:** 221

**Fixed or seen in:** 91d3d1c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-life-sn441-stall46"></a>life-sn441-stall46<br><a id="run-life-sn442-stall46"></a>life-sn442-stall46<br><a id="run-life-sn443-stall46"></a>life-sn443-stall46 | 2026-12-31 | game-stands-still-46 | stall46 1 427938df | original 1.1 dedicated server 81d884e1922c | bec37adc | Matched | Both remove the player; the other game is sent the same messages and its list loses them |
| <a id="run-life-sn441-stall44"></a>life-sn441-stall44<br><a id="run-life-sn442-stall44"></a>life-sn442-stall44<br><a id="run-life-sn443-stall44"></a>life-sn443-stall44 | 2026-12-31 | game-stands-still-44 | stall44 1 d896e8b5 | original 1.1 dedicated server 81d884e1922c | bec37adc | Matched | Both keep the player; the chat sent on waking reaches both games |
| <a id="run-life-so3-stall-mended"></a>life-so3-stall-mended | 2026-12-30 | game-stands-still-60 | stall 3 0cbfe7b4 | original 1.1 dedicated server 81d884e1922c | 039679d9 | Inconclusive | Ours with the goodbye answered: "timed out" 2.0 s after waking, as the original (0.8-2.0 s) |
| <a id="run-life-so1-stall-mended"></a>life-so1-stall-mended<br><a id="run-life-so2-stall-mended"></a>life-so2-stall-mended | 2026-12-30 | game-stands-still-60 | stall 3 0cbfe7b4 | original 1.1 dedicated server 81d884e1922c | 039679d9 | Inconclusive | Ours with the goodbye answered: "timed out" 2.1 s after waking, as the original (0.8-2.0 s) |
| <a id="run-life-sn3-stall"></a>life-sn3-stall | 2026-12-30 | game-stands-still-60 | stall 3 0cbfe7b4 | original 1.1 dedicated server 81d884e1922c | bcf8683c | Different | Client suspended 60 s. Original: told "timed out" 2.0 s after waking, its goodbye acknowledged. Ours: goodbye unanswered 14-15 s, game stands still, then the same "timed out" |
| <a id="run-life-sn2-stall"></a>life-sn2-stall | 2026-12-30 | game-stands-still-60 | stall 3 0cbfe7b4 | original 1.1 dedicated server 81d884e1922c | bcf8683c | Different | Client suspended 60 s. Original: told "timed out" 1.8 s after waking, its goodbye acknowledged. Ours: goodbye unanswered 14-15 s, game stands still, then the same "timed out" |
| <a id="run-life-sm1-stall"></a>life-sm1-stall | 2026-12-30 | game-stands-still-60 | stall 3 0cbfe7b4 | original 1.1 dedicated server 81d884e1922c | bcf8683c | Different | Client suspended 60 s. Original: told "timed out" 0.8 s after waking, its goodbye acknowledged. Ours: goodbye unanswered 14-15 s, game stands still, then the same "timed out" |
| <a id="run-d2-door-NET-08"></a>d2-door-NET-08<br><a id="run-d3-door-NET-08"></a>d3-door-NET-08<br><a id="run-d4-door-NET-08"></a>d4-door-NET-08 | 2026-12-27 | a client that sends nothing for 36 s |  | original 1.1 dedicated server | 91d3d1c (bin22) | Matched | it stays, nobody notices, and the line arrives, on both |
