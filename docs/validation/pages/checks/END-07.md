# END-07: Rounds end at the score and kill limits as on the original. Landing exactly on the limit is not tried.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Reach finite score just below, exactly and just above threshold, repeat by kills

**It passes when:** Check real winning units, winner, script score messages and final UI including weapon kills

## Proof

Three pairs (k-frags): the first round passes 10000 points with the seventh kill on both servers. To do: exactly at the limit and just below it. Three pairs of frags v2 on 96867fb: rounds end and begin as on the original; points 11198 to 11208 against 11087 to 11192 (END-13) Mission5, limit of 1 kill (doubleloss 1, four pairs, read from the wire, fix/mission5-limit 06f7da5): ends on the defenders' first kill with the same reason on both.

**Note:** b143b03 score default

**Test or tool:** tests/test_networked_battle.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | mission5-kill-limit | doubleloss 2 bd22bd0e | 06f7da5 mission5-limit d374a205fd75 | Inconclusive | An attacker lost to nobody reaches a limit of 1: score, team score and the end of the round (reason 2) the same |
| 2026-12-28 | mission5-kill-limit | doubleloss 2 bd22bd0e | 06f7da5 mission5-limit d374a205fd75 | Inconclusive | An attacker lost to nobody reaches a limit of 1: score, team score and the end of the round (reason 2) the same |
| 2026-12-28 | mission5-kill-limit | doubleloss 2 bd22bd0e | 06f7da5 mission5-limit d374a205fd75 | Inconclusive | An attacker lost to nobody reaches a limit of 1: score, team score and the end of the round (reason 2) the same |
| 2026-12-28 | mission5-kill-limit | doubleloss 2 bd22bd0e | 06f7da5 mission5-limit d374a205fd75 | Inconclusive | An attacker lost to nobody reaches a limit of 1: score, team score and the end of the round (reason 2) the same |
| 2026-12-27 | frags | frags 2 1b1021d3 | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points of the round 11198 to 11208, the original's 11087 to 11192, further apart than 35 |
| 2026-12-27 | frags | frags 2 1b1021d3 | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points of the round 11198 to 11208, the original's 11087 to 11192, further apart than 35 |
| 2026-12-27 | frags | frags 2 1b1021d3 | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points of the round 11198 to 11208, the original's 11087 to 11192, further apart than 35 |
| 2026-12-27 | score limit 1 |  | before b143b03 | Inconclusive | The limit of 10000 points was never reached: 5960 on the original, 4221 on ours after ten minutes |
