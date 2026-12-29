# END-05: Hitting or ramming a teammate counts as on the original. Splash and intercepted shots are untried.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Same-team direct hit, interception, ram, accidental splash and team kill

**It passes when:** Compare allowed targeting, actual damage, warning, penalties and team totals independently

## Proof

A teammate's direct hits and the team kill are as on the original (mates 3), and so is a ram between teammates (matesram 1, three pairs, read from the logs; the team totals go out in the other order, no effect). Not tried: interception, splash.

**Test or tool:** tests/test_networked_battle.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | matesram | matesram 1 b1a824b5 | 52952ba starbase-cloak c73f692363da | Inconclusive | A teammate is rammed: both die, neither has a kill, the same score messages; ours sends the two team totals in the other order |
| 2026-12-28 | matesram | matesram 1 b1a824b5 | 52952ba starbase-cloak c73f692363da | Inconclusive | A teammate is rammed: both die, neither has a kill, the same score messages; ours sends the two team totals in the other order |
| 2026-12-28 | matesram | matesram 1 b1a824b5 | 52952ba starbase-cloak c73f692363da | Inconclusive | A teammate is rammed: both die, neither has a kill, the same score messages; ours sends the two team totals in the other order |
