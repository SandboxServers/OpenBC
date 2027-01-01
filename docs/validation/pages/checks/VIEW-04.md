# VIEW-04: A distant ship's path looks the same on both, and what is sent for it is laid out, renewed and counted from the same way. The original repeats unchanged headings and speeds more often.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Hold still then turn one axis, alter speed and move far enough to renew base

**It passes when:** Decode flags, payload order, compression error, idle refresh and per-recipient baselines

## Proof

Scene farflight, 3 flights each (fights-world/r7d*, bin10): still, turning one axis, then out to 615 units from the watcher at full ahead, a turn and a stop there. The watcher's picture against the owner's path, ours and original alike: within 0.1 units up to 343 units (median at most 0.12 beyond, most 3.4 and 3.5), nose 99th percentile 38 and 39 degrees beyond 343 (the turn made there) and at most 2 closer. In the packets (farflight tapped, u41 to u43, build 846a6f8e, both servers, what Beta was told about Alpha): every update decodes with the same parts in the same order, no byte left over; a whole position every 1.09 s near and 2.0 s far on both; offsets in 84% of updates in flight on both; position against Alpha's own reports, median 0.00 to 0.52 units on the original and 0.00 to 0.51 on ours, at most 1.29 and 1.19. Between the once-a-second refreshes the original sends more: standing still, its copy's heading flips between two packed values, so the forward axis goes in 53% of updates (ours 19%), and it compares speed as a number where ours compares the packed bytes (84 of 178 speed parts between whole positions repeat what was last sent); the extra sends are a one-step flicker or a repeat of the same value. Per-player baselines (view3fiveboth tapped, 3 runs each): two watchers of one ship with different baselines, each decoded by its own, agree to 0.08 (ours) and 0.17 (original) units median, by the other's to 2.1 and 2.2

**Test or tool:** tests/test_state_authority.c
