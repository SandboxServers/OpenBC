# END-07: Rounds end at the score and kill limits as on the original. Landing exactly on the limit is not tried.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Reach finite score just below, exactly and just above threshold, repeat by kills

**It passes when:** Check real winning units, winner, script score messages and final UI including weapon kills

## Proof

**Undrawn, not proven the same as drawn:** 16 of the 20 runs listed here (scene doubleloss, fragkills, frags, 2 more) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Three pairs (k-frags): the first round passes 10000 points with the seventh kill on both servers. To do: exactly at the limit and just below it. Three pairs of frags v2 on 96867fb: rounds end and begin as on the original; points 11198 to 11208 against 11087 to 11192 (END-13) Mission5, limit of 1 kill (doubleloss 1, four pairs, read from the wire, fix/mission5-limit 06f7da5): ends on the defenders' first kill with the same reason on both.

**Note:** b143b03 score default

**Test or tool:** tests/test_networked_battle.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-life-g3-1-teamfrags"></a>life-g3-1-teamfrags<br><a id="run-life-g3-2-teamfrags"></a>life-g3-2-teamfrags<br><a id="run-life-g3-3-teamfrags"></a>life-g3-3-teamfrags | 2026-12-30 | whole team match to three kills, Mission2 | teamfrags 1 22a18cc7 | original 1.1 dedicated server 81d884e1922c | d0a7d94f | Inconclusive | Two teams of one, to three kills and into the next round: the same winner and messages; winning points within the spread of three original runs (4761 to 4848), so not judged |
| <a id="run-life-g3-1-sidesfrags"></a>life-g3-1-sidesfrags<br><a id="run-life-g3-2-sidesfrags"></a>life-g3-2-sidesfrags<br><a id="run-life-g3-3-sidesfrags"></a>life-g3-3-sidesfrags | 2026-12-30 | whole team match to three kills, Mission3 | sidesfrags 1 59171ab3 | original 1.1 dedicated server 81d884e1922c | d0a7d94f | Inconclusive | Two teams of one, to three kills and into the next round: the same winner and messages; winning points within the spread of three original runs (4761 to 4848), so not judged |
| <a id="run-life-g2-1-frags"></a>life-g2-1-frags<br><a id="run-life-g2-2-frags"></a>life-g2-2-frags<br><a id="run-life-g2-3-frags"></a>life-g2-3-frags | 2026-12-30 | whole match to the points limit | frags 3 563c61a2 | original 1.1 dedicated server 81d884e1922c | d0a7d94f | Matched | A whole match of two to the points limit (13 deaths) and into the next round: as on the original, three pairs |
| <a id="run-life-g2-1-fragkills"></a>life-g2-1-fragkills<br><a id="run-life-g2-2-fragkills"></a>life-g2-2-fragkills<br><a id="run-life-g2-3-fragkills"></a>life-g2-3-fragkills | 2026-12-30 | whole match to five kills | fragkills 1 785009ba | original 1.1 dedicated server 81d884e1922c | d0a7d94f | Matched | A whole match of two to five kills (9 deaths) and into the next round: as on the original, three pairs |
| <a id="run-m5limit1-mission5-kill-limit"></a>m5limit1-mission5-kill-limit<br><a id="run-m5limit2-mission5-kill-limit"></a>m5limit2-mission5-kill-limit<br><a id="run-m5limit3-mission5-kill-limit"></a>m5limit3-mission5-kill-limit<br><a id="run-m5limit4-mission5-kill-limit"></a>m5limit4-mission5-kill-limit | 2026-12-28 | mission5-kill-limit | doubleloss 2 bd22bd0e | 81d884e1922c | 06f7da5 mission5-limit d374a205fd75 | Inconclusive | An attacker lost to nobody reaches a limit of 1: score, team score and the end of the round (reason 2) the same |
| <a id="run-s1-frags"></a>s1-frags<br><a id="run-s2-frags"></a>s2-frags<br><a id="run-s3-frags"></a>s3-frags | 2026-12-27 | frags | frags 2 1b1021d3 | original 1.1 dedicated server 81d884e1922c | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points of the round 11198 to 11208, the original's 11087 to 11192, further apart than 35 |
| <a id="run-f-frags"></a>f-frags | 2026-12-27 | score limit 1 |  | original 1.1 dedicated server | before b143b03 | Inconclusive | The limit of 10000 points was never reached: 5960 on the original, 4221 on ours after ten minutes |
