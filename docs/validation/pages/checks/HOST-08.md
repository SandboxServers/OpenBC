# HOST-08: The limits are told to clients and worded in the server list as by the original, and rounds end at a limit of 2, by kills and by points, as on the original.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-08

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Run limit 2 in score and kill modes, repeat both unlimited

**It passes when:** Expected browser field 20000, 2, −2, −1 respectively. Confirm client labels and actual end conditions

## Proof

All four values byte for byte in three pairs each (s, k, u and q8 to q10): 20000, 2, -2 and -1, so the client is given the same to label. That the round ends at these limits is for the END checks. Mission5 with a limit of 7 kills and 10 minutes: all 102 browser answers the same, both say fraglimit 7 and timelimit 10, three pairs (fights-m1-mission5, q1 to q3) 2027-01-01 (dr1x to dr5x, drawn): the client's own wording read from the panel of the selected game, limit 2 in score mode (Score Limit: 20000, with Time Limit: 5) and in kill mode (Frag Limit: 2), and both unlimited (Score Limit: None, Frag Limit: None): the same whole text on both, three pairs each. That rounds end at these limits is END-07's. Still open: no run has ended a round at a limit of 2, by score or by kills. 1 January, second reading by evidence engineering: the labels hold (drawn panel text read again, identical); the grade's actual end conditions do not: no run ends a round at a limit of 2 (END-07's runs used a limit of 1, and END-07 is open). To close: three drawn pairs each of a round ending at 2, score and kills, or an owner's word that a limit of 1 stands for it. 1 January, rounds at a limit of 2 (flight forensics, rule written before flying; scenes kills2 and points2, three drawn pairs each, rounds, ours e7671717, a commit just before #477): all twelve flights end by themselves, kills2 with the leader at exactly 2 kills, points2 with the leader at 20717 to 20871 points on both servers. Read again by evidence engineering from both games' logs: holds. 2 January: some runs flew a pilot with no proof: 2b8adb; it stands by its runs of the host tools, which have no pilot.

**Finding:** checked

**Note:** Score units changed. Check browser separately

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** a3d4f663

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-rr1-points2"></a>rr1-points2<br><a id="run-rr2-points2"></a>rr2-points2<br><a id="run-rr3-points2"></a>rr3-points2 | 2027-01-01 | round ends at a limit of 2 score points (20000) | points2 1 c57b6492 | original 1.1 dedicated server 81d884e1922c | e7671717 ef61ed054d7f | Matched | Both servers end the round by themselves; the leader has at least 20000 and under 22500 points (ours 20769, 20841, 20717; original 20743, 20844, 20871), the other 0. |
| <a id="run-rr1-kills2"></a>rr1-kills2<br><a id="run-rr2-kills2"></a>rr2-kills2<br><a id="run-rr3-kills2"></a>rr3-kills2 | 2027-01-01 | round ends at a limit of 2 kills | kills2 1 8d26e341 | original 1.1 dedicated server 81d884e1922c | e7671717 ef61ed054d7f | Matched | Both servers end the round by themselves; the leader has exactly 2 kills, the other 0, the same kills and deaths on both screens; the next round starts on restart. |
| <a id="run-dr51"></a>dr51<br><a id="run-dr52"></a>dr52<br><a id="run-dr53"></a>dr53 | 2027-01-01 | the panel of the selected game on the LAN list, kill mode, unlimited |  | original 1.1 dedicated server 81d884e1922c | a3d4f663 | Matched | the same text (Time Limit: None, Frag Limit: None, System: Space, the mode description); joined |
| <a id="run-dr31"></a>dr31<br><a id="run-dr32"></a>dr32<br><a id="run-dr33"></a>dr33 | 2027-01-01 | the panel of the selected game on the LAN list, kill limit 2, no time limit |  | original 1.1 dedicated server 81d884e1922c | a3d4f663 | Matched | the same text (Time Limit: None, Frag Limit: 2, System: Space, the mode description); joined |
| <a id="run-dr21"></a>dr21<br><a id="run-dr22"></a>dr22<br><a id="run-dr23"></a>dr23 | 2027-01-01 | the panel of the selected game on the LAN list, time 5 minutes, score limit 2 |  | original 1.1 dedicated server 81d884e1922c | a3d4f663 | Matched | the same text (Time Limit: 5, Score Limit: 20000, System: Space, the mode description); joined |
| <a id="run-dr11"></a>dr11<br><a id="run-dr12"></a>dr12<br><a id="run-dr13"></a>dr13 | 2027-01-01 | the panel of the selected game on the LAN list, score mode, unlimited |  | original 1.1 dedicated server 81d884e1922c | a3d4f663 | Matched | the same text (Time Limit: None, Score Limit: None, System: Space, the mode description); joined |
| <a id="run-u1-rules"></a>u1-rules<br><a id="run-u2-rules"></a>u2-rules<br><a id="run-u3-rules"></a>u3-rules | 2026-12-28 | kill-limit field: kills, unlimited |  | original 1.1 dedicated server 81d884e1922c | 2b93227 | Matched | fraglimit -1 from both; all 17 answers the same |
| <a id="run-s1-rules"></a>s1-rules<br><a id="run-s2-rules"></a>s2-rules<br><a id="run-s3-rules"></a>s3-rules | 2026-12-28 | kill-limit field: points, limit 2 |  | original 1.1 dedicated server 81d884e1922c | 2b93227 | Matched | fraglimit 20000 from both; all 17 answers the same |
| <a id="run-q10-rules"></a>q10-rules<br><a id="run-q8-rules"></a>q8-rules<br><a id="run-q9-rules"></a>q9-rules | 2026-12-28 | kill-limit field: points, unlimited |  | original 1.1 dedicated server 81d884e1922c | 2b93227 | Matched | fraglimit -2 from both |
| <a id="run-mission5-q1"></a>mission5-q1<br><a id="run-mission5-q2"></a>mission5-q2<br><a id="run-mission5-q3"></a>mission5-q3 | 2026-12-28 | Mission5 with a kill and a time limit |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 3e06e8f | Matched | all 102 answers the same |
| <a id="run-k1-rules"></a>k1-rules<br><a id="run-k2-rules"></a>k2-rules<br><a id="run-k3-rules"></a>k3-rules | 2026-12-28 | kill-limit field: kills, limit 2 |  | original 1.1 dedicated server 81d884e1922c | 2b93227 | Matched | fraglimit 2 from both; all 17 answers the same |
