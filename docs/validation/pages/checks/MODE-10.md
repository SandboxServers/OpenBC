# MODE-10: Team chat reaches the same players with allies, opponents and dead players. Players without a team and free for all are not tried.

[All checks](../README.md) > [Rules, social play and mission scripts](../categories/rules-social-play-and-mission-scripts.md) > MODE-10

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Team chat with allies, opponents, unassigned, dead, FFA and newly switched players

**It passes when:** Record exact receiver set including sender for each state

## Proof

Allies and opponents, dead and after a round, Mission2: same recipients on three pairs each, except after a round where the original strays (original-defects.md). Not tried: unassigned, free for all, newly switched.

**Test or tool:** docs/planning/gamemode-system.md

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-pc-chatmates"></a>pc-chatmates | 2026-12-28 | chatmates | chatmates 1 71e0b1d7 | 81d884e1922c | 40e3619 starbase-cloak c73f692363da | Inconclusive | Chat and team chat, alive, dead and after the round: each line to the same players as the original; team chat after the round: the original gave it to the other player only (its script) |
| <a id="run-pa-chatfoes"></a>pa-chatfoes<br><a id="run-pc-chatfoes"></a>pc-chatfoes | 2026-12-28 | chatfoes | chatfoes 1 99231cb4 | 81d884e1922c | 40e3619 starbase-cloak c73f692363da | Inconclusive | Chat and team chat, alive, dead and after the round: each line to the same players as the original |
| <a id="run-pa-chatmates"></a>pa-chatmates<br><a id="run-pb-chatmates"></a>pb-chatmates | 2026-12-28 | chatmates | chatmates 1 71e0b1d7 | 81d884e1922c | 40e3619 starbase-cloak c73f692363da | Inconclusive | Chat and team chat, alive, dead and after the round: each line to the same players as the original |
| <a id="run-pb-chatfoes"></a>pb-chatfoes | 2026-12-28 | chatfoes | chatfoes 1 99231cb4 | 81d884e1922c | 40e3619 starbase-cloak c73f692363da | Inconclusive | Chat and team chat, alive, dead and after the round: each line to the same players as the original; team chat after the round: the original gave it to the other player only (its script) |
