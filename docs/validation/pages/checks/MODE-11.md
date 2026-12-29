# MODE-11: Leaving and returning gives the same scoreboards, except that ours keeps the returning player's score on purpose.

[All checks](../README.md) > [Rules, social play and mission scripts](../categories/rules-social-play-and-mission-scripts.md) > MODE-11

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Leave after scoring, return with same or changed name and reuse seat with another name

**It passes when:** Match restoration rules and scoreboard. Check earlier shots never transfer by accident

## Proof

Three pairs (rejoinscores 2, read from the wire): scoreboards as on the original except that ours keeps a returning player's score (JOIN-22); nothing passes to another name in the same seat. Seen on the way (rejoinscores 1, three times): about 13 s after a leave the original refused the same player again, ours let them in. Not tried: a changed name from the same machine, kills and points (only deaths scored), shots still flying at the leave.

**Test or tool:** docs/planning/gamemode-system.md

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | leave-return | rejoinscores 2 b48cf2ef | a70dfdd next2 db897f169853 | Inconclusive | Dies, leaves, returns under the same name, leaves, another takes the seat: ours gives the returning player the old two deaths back (the known deviation, JOIN-22), the original starts at zero; the newcomer gets nothing from them on either |
| 2026-12-28 | leave-return | rejoinscores 2 b48cf2ef | a70dfdd next2 db897f169853 | Inconclusive | Dies, leaves, returns under the same name, leaves, another takes the seat: ours gives the returning player the old two deaths back (the known deviation, JOIN-22), the original starts at zero; the newcomer gets nothing from them on either |
| 2026-12-28 | leave-return | rejoinscores 2 b48cf2ef | a70dfdd next2 db897f169853 | Inconclusive | Dies, leaves, returns under the same name, leaves, another takes the seat: ours gives the returning player the old two deaths back (the known deviation, JOIN-22), the original starts at zero; the newcomer gets nothing from them on either |
