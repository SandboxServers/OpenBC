# END-10: Leaving and changing team during the results look alike. Rejoining works on ours only, as already decided. Drawn pairs are still to come.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-10

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Attempt join, fire, chat, change team, respawn and exit during results

**It passes when:** Compare permissions, displayed results, retry behavior and handoff

## Proof

Three pairs (results 1): nobody has a ship on the results screen on either server, so fire and the rest do nothing and nothing is passed on; chat there is as on the original (chatfoes, chatmates); joining is END-17. Not compared: leaving during the results (ours had begun the next round), changing team. Three pairs (jr4 to jr6, resultsleave 2, through the menus, undrawn, af0b9d44): changing team and leaving while the results are shown look alike to the players who stay; after the restart the original lets the leaver back 0 of 3, ours 3 of 3. That is the decided difference DIFF-04, not a new one: the original's player sees Connecting, then after 46 s Disconnected: Timed Out (one try in each run), and restarting the round does not reopen the door. Fire, chat and join during results as before (results 1, chatfoes, chatmates, END-17).

**Test or tool:** tests/test_networked_battle.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-qa-results-actions"></a>qa-results-actions<br><a id="run-qb-results-actions"></a>qb-results-actions<br><a id="run-qc-results-actions"></a>qc-results-actions | 2026-12-28 | results-actions | results 1 9ad21cac | 81d884e1922c | b3ff09c starbase-cloak c73f692363da | Inconclusive | On the results screen neither player has a ship on either server: target, fire, alert and power are refused alike and nothing is passed on. Ours then starts the next round by itself (step 8), so the later steps, leaving included, are not compared |
