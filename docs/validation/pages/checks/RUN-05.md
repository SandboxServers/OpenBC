# RUN-05: Each mode and both ways a game ends were alike in undrawn runs. The original server game crashed in some starbase rounds; ours did not. Still to be flown with graphics.

[All checks](../README.md) > [Full match acceptance](../categories/full-match-acceptance.md) > RUN-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Run every reachable mode through a time finish and a second independent win condition if available, reverse join order

**It passes when:** Complete results, no stale state, correct menu, new round playable. Preserve one run per configuration

## Proof

Headless testing, branch headless/run05 (c5068b10), d93e8ea4, undrawn: ours as the original in all 16 mode, end and join-order setups, rule written first. Undrawn scenes not proven, so the row waits for drawn runs.

**Test or tool:** docs/guides/staged-fights.md
