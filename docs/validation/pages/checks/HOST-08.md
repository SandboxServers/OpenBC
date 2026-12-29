# HOST-08: The score and kill limits are told to clients exactly as by the original. That rounds end at them is checked elsewhere.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Run limit 2 in score and kill modes, repeat both unlimited

**It passes when:** Expected browser field 20000, 2, −2, −1 respectively. Confirm client labels and actual end conditions

## Proof

All four values byte for byte in three pairs each (s, k, u and q8 to q10): 20000, 2, -2 and -1, so the client is given the same to label. That the round ends at these limits is for the END checks. Mission5 with a limit of 7 kills and 10 minutes: all 102 browser answers the same, both say fraglimit 7 and timelimit 10, three pairs (fights-m1-mission5, q1 to q3)

**Note:** Score units changed. Check browser separately

**Test or tool:** tests/test_gamespy.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-u1-rules"></a>u1-rules<br><a id="run-u2-rules"></a>u2-rules<br><a id="run-u3-rules"></a>u3-rules | 2026-12-28 | kill-limit field: kills, unlimited |  | original 1.1 dedicated server 81d884e1922c | 2b93227 | Matched | fraglimit -1 from both; all 17 answers the same |
| <a id="run-s1-rules"></a>s1-rules<br><a id="run-s2-rules"></a>s2-rules<br><a id="run-s3-rules"></a>s3-rules | 2026-12-28 | kill-limit field: points, limit 2 |  | original 1.1 dedicated server 81d884e1922c | 2b93227 | Matched | fraglimit 20000 from both; all 17 answers the same |
| <a id="run-q10-rules"></a>q10-rules<br><a id="run-q8-rules"></a>q8-rules<br><a id="run-q9-rules"></a>q9-rules | 2026-12-28 | kill-limit field: points, unlimited |  | original 1.1 dedicated server 81d884e1922c | 2b93227 | Matched | fraglimit -2 from both |
| <a id="run-mission5-q1"></a>mission5-q1<br><a id="run-mission5-q2"></a>mission5-q2<br><a id="run-mission5-q3"></a>mission5-q3 | 2026-12-28 | Mission5 with a kill and a time limit |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 3e06e8f | Matched | all 102 answers the same |
| <a id="run-k1-rules"></a>k1-rules<br><a id="run-k2-rules"></a>k2-rules<br><a id="run-k3-rules"></a>k3-rules | 2026-12-28 | kill-limit field: kills, limit 2 |  | original 1.1 dedicated server 81d884e1922c | 2b93227 | Matched | fraglimit 2 from both; all 17 answers the same |
