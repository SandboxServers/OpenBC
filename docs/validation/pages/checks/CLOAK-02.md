# CLOAK-02: Toggling the cloak rapidly ends the same on both; ours may give back the target lock slightly sooner, which is not settled.

[All checks](../README.md) > [Cloaking and visibility](../categories/cloaking-and-visibility.md) > CLOAK-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Toggle during both transitions and repeat rapidly when cooldown ends

**It passes when:** Match permitted reversals, duplicate events, timer and final state

## Proof

Reversed while engaging and again straight after: every reversal taken and the final state the same on both screens, in three pairs (scene cloaks 3, cn1-cloaks to cn3-cloaks). To do: toggling during the decloak, and repeats at the moment the cooldown ends. Asked for again 1 s into the decloak, and on/off/on/off at 1 to 2 s apart (scene cloaks 4, en41 to en46, build 5ce8f37): cloak state and power settings the same at every step on both screens. In the second after the first decloak the other player's game had its lock back in 2 of 3 runs of ours and in none of the original's; from the next second on the same, and the pilot's rows are a second apart, so whether ours is earlier is not settled

**Test or tool:** tests/test_cloak_shield_delay.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | cloaks 4 | cloaks 4 f7f7f1dd | 5ce8f37 (eng) d91c43c60f5c | Inconclusive | The cloak asked for again while appearing and reversed in a row: cloak state and power settings alike at every step; the other player's lock comes back within a second of the ship appearing on both, in one step a second apart |
| 2026-12-28 | cloaks 4 | cloaks 4 f7f7f1dd | 5ce8f37 (eng) d91c43c60f5c | Inconclusive | The cloak asked for again while appearing and reversed in a row: cloak state and power settings alike at every step; the other player's lock comes back within a second of the ship appearing on both, in one step a second apart |
| 2026-12-28 | cloaks 4 | cloaks 4 f7f7f1dd | 5ce8f37 (eng) d91c43c60f5c | Inconclusive | The cloak asked for again while appearing and reversed in a row: cloak state and power settings alike at every step; the other player's lock comes back within a second of the ship appearing on both, in one step a second apart |
| 2026-12-28 | reversed while engaging and again straight after | cloaks 3 853399bb | work/combat-damage 15a6f8f (combat8) a477528773c3 | Matched | Every reversal taken and the final state the same on both screens |
| 2026-12-28 | reversed while engaging and again straight after | cloaks 3 853399bb | work/combat-damage 15a6f8f (combat8) a477528773c3 | Matched | Every reversal taken and the final state the same on both screens |
| 2026-12-28 | reversed while engaging and again straight after | cloaks 3 853399bb | work/combat-damage 15a6f8f (combat8) a477528773c3 | Matched | Every reversal taken and the final state the same on both screens |
