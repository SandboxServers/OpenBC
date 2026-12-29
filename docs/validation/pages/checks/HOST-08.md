# HOST-08: The score and kill limits are told to clients exactly as by the original. That rounds end at them is checked elsewhere.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Run limit 2 in score and kill modes, repeat both unlimited

**It passes when:** Expected browser field 20000, 2, −2, −1 respectively. Confirm client labels and actual end conditions

## Proof

All four values byte for byte in three pairs each (s, k, u and q8 to q10): 20000, 2, -2 and -1, so the client is given the same to label. That the round ends at these limits is for the END checks. Mission5 with a limit of 7 kills and 10 minutes: all 102 browser answers the same, both say fraglimit 7 and timelimit 10, three pairs (fights-m1-mission5, q1 to q3)

**Note:** Score units changed. Check browser separately

**Test or tool:** tests/test_gamespy.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | kill-limit field: kills, unlimited |  | 2b93227 | Matched | fraglimit -1 from both; all 17 answers the same |
| 2026-12-28 | kill-limit field: kills, unlimited |  | 2b93227 | Matched | fraglimit -1 from both; all 17 answers the same |
| 2026-12-28 | kill-limit field: kills, unlimited |  | 2b93227 | Matched | fraglimit -1 from both; all 17 answers the same |
| 2026-12-28 | kill-limit field: points, limit 2 |  | 2b93227 | Matched | fraglimit 20000 from both; all 17 answers the same |
| 2026-12-28 | kill-limit field: points, limit 2 |  | 2b93227 | Matched | fraglimit 20000 from both; all 17 answers the same |
| 2026-12-28 | kill-limit field: points, limit 2 |  | 2b93227 | Matched | fraglimit 20000 from both; all 17 answers the same |
| 2026-12-28 | kill-limit field: points, unlimited |  | 2b93227 | Matched | fraglimit -2 from both |
| 2026-12-28 | kill-limit field: points, unlimited |  | 2b93227 | Matched | fraglimit -2 from both |
| 2026-12-28 | kill-limit field: points, unlimited |  | 2b93227 | Matched | fraglimit -2 from both |
| 2026-12-28 | Mission5 with a kill and a time limit |  | work/m1-host, 3e06e8f | Matched | all 102 answers the same |
| 2026-12-28 | Mission5 with a kill and a time limit |  | work/m1-host, 3e06e8f | Matched | all 102 answers the same |
| 2026-12-28 | Mission5 with a kill and a time limit |  | work/m1-host, 3e06e8f | Matched | all 102 answers the same |
| 2026-12-28 | kill-limit field: kills, limit 2 |  | 2b93227 | Matched | fraglimit 2 from both; all 17 answers the same |
| 2026-12-28 | kill-limit field: kills, limit 2 |  | 2b93227 | Matched | fraglimit 2 from both; all 17 answers the same |
| 2026-12-28 | kill-limit field: kills, limit 2 |  | 2b93227 | Matched | fraglimit 2 from both; all 17 answers the same |
