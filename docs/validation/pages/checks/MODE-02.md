# MODE-02: Free for all with three players and a change of side behave alike. No match has been played to a winner.

[All checks](../README.md) > [Rules, social play and mission scripts](../categories/rules-social-play-and-mission-scripts.md) > MODE-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Mission1 free for all with three human players

**It passes when:** All allowed hulls, no team restrictions, enemy selection, individual totals, first winner and reset

## Proof

Three pairs (ffa3 4, three game clients, read from the wire): one kill with a third player present, the same messages to all three, restart alike. Not tried: a winner (the limit counts 10000 points a step, one kill is about 1500), every allowed hull, three-way fights. Change of side at the next menu (teamchange 1, four pairs, one undrawn and three drawn): the damage done before counts for the new side, the team message and ships are passed on alike. Change of side graded (teamchange 5, three pairs, all matched; the earlier rows were read from the logs, their scene could not be graded). Restart and the hold after it (ffa3 4, four pairs on f5b3823, fights f5b3823-ffa3): the same once the original's ghost ship is read past (DIFF-13); player 2's points and one shield reading still differ.

**Test or tool:** docs/planning/gamemode-system.md

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | team-change | teamchange 5 6c4d1828 | 9f82bea pr-11 2137963a9228 | Matched | Damage done before a change of side counts for the new team, and the team chats follow the side: matched in all 10 steps |
| 2026-12-28 | team-change | teamchange 5 6c4d1828 | 9f82bea pr-11 2137963a9228 | Matched | Damage done before a change of side counts for the new team, and the team chats follow the side: matched in all 10 steps |
| 2026-12-28 | team-change | teamchange 5 6c4d1828 | 9f82bea pr-11 2137963a9228 | Matched | Damage done before a change of side counts for the new team, and the team chats follow the side: matched in all 10 steps |
| 2026-12-28 | team-change | teamchange 1 746b2bf8 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | drawn: damage done before a change of side counts for the new team on both (143 to 149 points) |
| 2026-12-28 | team-change | teamchange 1 746b2bf8 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | drawn: damage done before a change of side counts for the new team on both (143 to 149 points) |
| 2026-12-28 | team-change | teamchange 1 746b2bf8 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | drawn: damage done before a change of side counts for the new team on both (143 to 149 points) |
| 2026-12-28 | team-change | teamchange 1 746b2bf8 | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | undrawn: damage done before a change of side counts for the new team on both (143 to 149 points) |
| 2026-12-28 | three-players | ffa3 4 02df34eb | 4023aa4 next2 db897f169853 | Inconclusive | Three game clients: one destroys another with the third looking on; all three get the same score message (a kill, a death, about 1400 to 1700 points on both), the new ship, and at the restart the same reset and ships |
| 2026-12-28 | three-players | ffa3 4 02df34eb | 4023aa4 next2 db897f169853 | Inconclusive | Three game clients: one destroys another with the third looking on; all three get the same score message (a kill, a death, about 1400 to 1700 points on both), the new ship, and at the restart the same reset and ships |
| 2026-12-28 | three-players | ffa3 4 02df34eb | 4023aa4 next2 db897f169853 | Inconclusive | Three game clients: one destroys another with the third looking on; all three get the same score message (a kill, a death, about 1400 to 1700 points on both), the new ship, and at the restart the same reset and ships |
