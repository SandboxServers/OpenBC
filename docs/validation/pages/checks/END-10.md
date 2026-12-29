# END-10: On the results screen nobody can fire and chat works alike. Leaving or changing team there is not compared.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-10

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Attempt join, fire, chat, change team, respawn and exit during results

**It passes when:** Compare permissions, displayed results, retry behavior and handoff

## Proof

Three pairs (results 1): nobody has a ship on the results screen on either server, so fire and the rest do nothing and nothing is passed on; chat there is as on the original (chatfoes, chatmates); joining is END-17. Not compared: leaving during the results (ours had begun the next round), changing team.

**Test or tool:** tests/test_networked_battle.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | results-actions | results 1 9ad21cac | b3ff09c starbase-cloak c73f692363da | Inconclusive | On the results screen neither player has a ship on either server: target, fire, alert and power are refused alike and nothing is passed on. Ours then starts the next round by itself (step 8), so the later steps, leaving included, are not compared |
| 2026-12-28 | results-actions | results 1 9ad21cac | b3ff09c starbase-cloak c73f692363da | Inconclusive | On the results screen neither player has a ship on either server: target, fire, alert and power are refused alike and nothing is passed on. Ours then starts the next round by itself (step 8), so the later steps, leaving included, are not compared |
| 2026-12-28 | results-actions | results 1 9ad21cac | b3ff09c starbase-cloak c73f692363da | Inconclusive | On the results screen neither player has a ship on either server: target, fire, alert and power are refused alike and nothing is passed on. Ours then starts the next round by itself (step 8), so the later steps, leaving included, are not compared |
