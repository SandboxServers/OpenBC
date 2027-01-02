# MOTION-04: A turning ship is hit where the original hits it, with graphics. Renewal incomplete, to be flown again.

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-04

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Fly circles, sharp turns and abrupt stops, then stop sending input

**It passes when:** Compare owner, host and observer trajectory, lag, extrapolation, settling and hit location

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 12 runs listed here (scene turnhits) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

tools/motion_gap.py over recordings, see docs/validation/world-consistency.md, MATCHED by the tool against limits from the original runs' own spread (turn_hits.py likewise for where hits land): told turning median/95% original 1.40/3.01, ours 1.25/2.68; straight 0.47/1.12, 0.31/1.06; speed change 0.83/1.45, 0.78/1.34; stopped 0.62/1.22, 0.50/0.93. Seen turning 1.65/2.86, 1.65/2.63. Silent owner: scene silentflight, alike. Hit location: scene turnhits, tools/turn_hits.py, 3 runs a server each: undrawn at 40-90 ms 4.1 s behind the turn on both (worst halt 221 ms): matched by these three pairs. The drawn pairs agree (3.9 and 4.0 s) but do not count: five of their six runs halted 575 to 909 ms, over the 500 ms a scene without a limit is allowed, and all on a PC not trusted for measuring. To fly again on a trusted one Reopened 30 December: the three pairs (scene turnhits) flew undrawn and turnhits is not proven the same undrawn; 3 drawn pairs are missing. 30 December: three drawn turnhits pairs on 32c00b3e, tools/turn_hits.py MATCHED: behind the turn, the original's three runs 4.0, 4.1 and 4.0 s, ours 4.05 s; the tool's limit, the original's spread widened by itself or 0.1 s, is 3.85 to 4.30 s (laptop-drawn). 2 January: some runs flew a pilot with no proof: 347f5f79d2a5. 2 January: the pilots c27bac03724a and 08a52318d478 are proven (pilot-proofs.md), so its runs on them count. 2 January, lost lines: two of the three drawn pairs after #496 do not count; what stands are the three clean drawn pairs of 30 December on 32c00b3e, from before #496. Renewal incomplete: lines of the record were lost; to be flown again (three drawn pairs, once the reader is mended). Its first proof holds.

**Test or tool:** tests/test_world_convergence.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-j496b-21-turnhits"></a>j496b-21-turnhits<br><a id="run-j496b-31-turnhits"></a>j496b-31-turnhits | 2027-01-01 | turnhits drawn | turnhits 2 ffe833ba | original 1.1 dedicated server 81d884e1922c | 67544883 18c19207a7d2 | Inconclusive | tools/turn_hits.py MATCHED: ours 4.11 s behind the turn, the limit from the three originals 3.39 to 4.44 s, on main with #496. |
| <a id="run-j496b-11-turnhits"></a>j496b-11-turnhits | 2027-01-01 | turnhits drawn | turnhits 2 ffe833ba | original 1.1 dedicated server 81d884e1922c | 67544883 18c19207a7d2 | Matched | tools/turn_hits.py MATCHED: ours 4.11 s behind the turn, the limit from the three originals 3.39 to 4.44 s, on main with #496. |
| <a id="run-dl-th3"></a>dl-th3 | 2026-12-30 | turnhits drawn | turnhits 1 ad381202 | original 1.1 dedicated server 81d884e1922c | 32c00b3e | Matched | A shot on the circling ship lands on its nose of 4.0 s before on the original, 4.1 s on ours (tools/turn_hits.py, phaser hits; over the three pairs ours 4.05 s, original 4.0, 4.1, 4.0 s; inside the tool's limit of 3.85 to 4.30 s) |
| <a id="run-dl-th2"></a>dl-th2 | 2026-12-30 | turnhits drawn | turnhits 1 ad381202 | original 1.1 dedicated server 81d884e1922c | 32c00b3e | Matched | A shot on the circling ship lands on its nose of 4.1 s before on the original, 4.1 s on ours (tools/turn_hits.py, phaser hits; over the three pairs ours 4.05 s, original 4.0, 4.1, 4.0 s; inside the tool's limit of 3.85 to 4.30 s) |
| <a id="run-dl-th1"></a>dl-th1 | 2026-12-30 | turnhits drawn | turnhits 1 ad381202 | original 1.1 dedicated server 81d884e1922c | 32c00b3e | Matched | A shot on the circling ship lands on its nose of 4.0 s before on the original, 4.0 s on ours (tools/turn_hits.py, phaser hits; over the three pairs ours 4.05 s, original 4.0, 4.1, 4.0 s; inside the tool's limit of 3.85 to 4.30 s) |
| <a id="run-tul3-turnhits"></a>tul3-turnhits | 2026-12-29 | turnhits slow line | turnhits 1 ad381202 | 81d884e1922c | 0caec49 c6d08f239383 | Matched | A shot on the circling ship lands on its nose of 4.1 s before on the original, 4.1 s on ours |
| <a id="run-tul2-turnhits"></a>tul2-turnhits | 2026-12-29 | turnhits slow line | turnhits 1 ad381202 | 81d884e1922c | 0caec49 c6d08f239383 | Matched | A shot on the circling ship lands on its nose of 4.2 s before on the original, 4.1 s on ours |
| <a id="run-tul1-turnhits"></a>tul1-turnhits | 2026-12-29 | turnhits slow line | turnhits 1 ad381202 | 81d884e1922c | 0caec49 c6d08f239383 | Matched | A shot on the circling ship lands on its nose of 4.1 s before on the original, 4.1 s on ours (first read as 4.0, without the way to the server on the slowed line) |
| <a id="run-th3-turnhits"></a>th3-turnhits | 2026-12-29 | turnhits drawn | turnhits 1 ad381202 | 81d884e1922c | 0caec49 c6d08f239383 | Inconclusive | A shot on the circling ship lands on its nose of 4.0 s before on the original, 4.1 s on ours. The result agrees, but the pair does not count: its games halted over 500 ms (575 to 909 across the three pairs) |
| <a id="run-th1-turnhits"></a>th1-turnhits<br><a id="run-th2-turnhits"></a>th2-turnhits | 2026-12-29 | turnhits drawn | turnhits 1 ad381202 | 81d884e1922c | 0caec49 c6d08f239383 | Inconclusive | A shot on the circling ship lands on its nose of 3.9 s before on the original, 4.0 s on ours. The result agrees, but the pair does not count: its games halted over 500 ms (575 to 909 across the three pairs) |

## What changed since

- 908c36a Phasers start at the arc's near point, a cloaking ship's shields hold a moment, bots fight at the starbase
- 7b80210 Hits end at the measured hull, a leaver's torpedo stays theirs, bots short of power
- 7a7bbd5 The review's 39 points
- 1f03eb8 Finer hulls for every ship, odd ships put out, wrong settings refused
