# MOTION-04: Matched, but only in runs without graphics, which do not count for it; it has to be flown again with them.

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Fly circles, sharp turns and abrupt stops, then stop sending input

**It passes when:** Compare owner, host and observer trajectory, lag, extrapolation, settling and hit location

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 6 runs listed here (scene turnhits) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

tools/motion_gap.py over recordings, see docs/validation/world-consistency.md, MATCHED by the tool against limits from the original runs' own spread (turn_hits.py likewise for where hits land): told turning median/95% original 1.40/3.01, ours 1.25/2.68; straight 0.47/1.12, 0.31/1.06; speed change 0.83/1.45, 0.78/1.34; stopped 0.62/1.22, 0.50/0.93. Seen turning 1.65/2.86, 1.65/2.63. Silent owner: scene silentflight, alike. Hit location: scene turnhits, tools/turn_hits.py, 3 runs a server each: undrawn at 40-90 ms 4.1 s behind the turn on both (worst halt 221 ms): matched by these three pairs. The drawn pairs agree (3.9 and 4.0 s) but do not count: five of their six runs halted 575 to 909 ms, over the 500 ms a scene without a limit is allowed, and all on a PC not trusted for measuring. To fly again on a trusted one Reopened 30 December: the three pairs (scene turnhits) flew undrawn and turnhits is not proven the same undrawn; 3 drawn pairs are missing.

**Test or tool:** tests/test_world_convergence.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-tul3-turnhits"></a>tul3-turnhits | 2026-12-29 | turnhits slow line | turnhits 1 ad381202 | 81d884e1922c | 0caec49 c6d08f239383 | Matched | A shot on the circling ship lands on its nose of 4.1 s before on the original, 4.1 s on ours |
| <a id="run-tul2-turnhits"></a>tul2-turnhits | 2026-12-29 | turnhits slow line | turnhits 1 ad381202 | 81d884e1922c | 0caec49 c6d08f239383 | Matched | A shot on the circling ship lands on its nose of 4.2 s before on the original, 4.1 s on ours |
| <a id="run-tul1-turnhits"></a>tul1-turnhits | 2026-12-29 | turnhits slow line | turnhits 1 ad381202 | 81d884e1922c | 0caec49 c6d08f239383 | Matched | A shot on the circling ship lands on its nose of 4.1 s before on the original, 4.1 s on ours (first read as 4.0, without the way to the server on the slowed line) |
| <a id="run-th3-turnhits"></a>th3-turnhits | 2026-12-29 | turnhits drawn | turnhits 1 ad381202 | 81d884e1922c | 0caec49 c6d08f239383 | Inconclusive | A shot on the circling ship lands on its nose of 4.0 s before on the original, 4.1 s on ours. The result agrees, but the pair does not count: its games halted over 500 ms (575 to 909 across the three pairs) |
| <a id="run-th1-turnhits"></a>th1-turnhits<br><a id="run-th2-turnhits"></a>th2-turnhits | 2026-12-29 | turnhits drawn | turnhits 1 ad381202 | 81d884e1922c | 0caec49 c6d08f239383 | Inconclusive | A shot on the circling ship lands on its nose of 3.9 s before on the original, 4.0 s on ours. The result agrees, but the pair does not count: its games halted over 500 ms (575 to 909 across the three pairs) |
