# JOIN-24: Two players coming back at once both get in on ours every time; on the original some tries fail. Whether to copy that waits for the owner.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-24

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Two players who left come back at the same moment

**It passes when:** Both are let in and listed once on every screen, as often as on the original

## Proof

Two players who left come back at the same moment. Scenes twoback 1/2 and twobackapart 1 (fights-life tb*, tm*, ta*; 1-2 January, undrawn, --new-pilot, counts of attempts, not graded). Original: both let in and listed once in 10 of 12 attempts with fresh connect keys (return through the menus) and 5 of 7 with the same keys; 2 s apart, 8 of 8. Ours (ff2d2cbf and earlier): both in, listed once on all three screens, 6 of 6; no score doubled or lost. Ours keeps the returners' deaths, the original starts them at 0 (JOIN-22). Difference in how often both get in: DIFF-52, proposed, waits for the owner. Not tested: why the original's attempts fail, and three or more at once.

**Note:** Found by session lifecycle, 1 January
