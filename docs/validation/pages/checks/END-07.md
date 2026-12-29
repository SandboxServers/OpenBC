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

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-m5limit1-mission5-kill-limit"></a>m5limit1-mission5-kill-limit<br><a id="run-m5limit2-mission5-kill-limit"></a>m5limit2-mission5-kill-limit<br><a id="run-m5limit3-mission5-kill-limit"></a>m5limit3-mission5-kill-limit<br><a id="run-m5limit4-mission5-kill-limit"></a>m5limit4-mission5-kill-limit | 2026-12-28 | mission5-kill-limit | doubleloss 2 bd22bd0e | 81d884e1922c | 06f7da5 mission5-limit d374a205fd75 | Inconclusive | An attacker lost to nobody reaches a limit of 1: score, team score and the end of the round (reason 2) the same |

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-s1-frags"></a>s1-frags<br><a id="run-s2-frags"></a>s2-frags<br><a id="run-s3-frags"></a>s3-frags | 2026-12-27 | frags | frags 2 1b1021d3 | original 1.1 dedicated server 81d884e1922c | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points of the round 11198 to 11208, the original's 11087 to 11192, further apart than 35 |
| <a id="run-f-frags"></a>f-frags | 2026-12-27 | score limit 1 |  | original 1.1 dedicated server | before b143b03 | Inconclusive | The limit of 10000 points was never reached: 5960 on the original, 4221 on ours after ten minutes |
