# NET-02: duplicates and reordering on the reliable layer: result (build d93e8ea4, undrawn, 2027-01-02)

Rule: `net02-rule.md`. 5 runs per server on the bad line, 2 per server without, all run to the end. Graded by
`net02-grade.py`.

**Ours passes the rule.** The line was as asked: one way 25 / 103 / 187 ms (1st percentile, median, 99th), about 4 %
lost, 4.6 to 4.9 % sent twice.

| Bad line | Ours | Original |
|---|---|---|
| Deaths, deaths or new ships unseen | 60, 0 | 60, 0 |
| Final score 6 kills and 6 deaths each, both games | 5 of 5 | 5 of 5 |
| Death to the other game, s, median / worst | -0.07 / 0.11 | -0.06 / 0.91 |
| New ship to the other game, s, median / worst | 0.40 / 2.58 | 0.36 / 1.91 |
| New ship in or just after the outage, s (3 and 5 events) | 0.91 / 5.77 | 2.37 / 6.49 |
| Drop, hang, crash | 0 | 0 |
| Retry cadence, first to second sending, s, median (reported) | 0.50 | 0.52 |

A death can reach the other game before the victim's own game notes it, hence the negative times. The grader first
looked only 5 s before the victim's note and called one death unseen whose news had come 6 s early, across the outage;
it now looks 10 s, and the scores agree.

Retry cadence is taken as a repeat of the same reliable bytes to the same game within 10 s, which can include a message
that was meant twice. Sequence wrap is not reached by this scene and was not tested.
