# NET-06: duel and respawn over a bad line: result (build d93e8ea4, undrawn, 2027-01-01)

Rule: `net06-rule.md`. Runs per server: 5 each at 80 ms with 1 % and 3 % loss, 5 each at 180 ms with 1 % and 3 %,
3 controls, and 5 repeats each of the two cells that were flagged. Deaths and new ships are read from the other game's
own log (first score message after the death; first listing of the new ship number).

**No difference from the original that repeats.** No player dropped, every run ended with the score 6:6 on both
servers, and no death or new ship went unseen.

Seconds from the event to the other game seeing it, new ships, outside the outage and 10 s after it (median / worst):

| Cell | Ours | Original |
|---|---|---|
| 80 ms, 1 % | 0.06 / 1.05 | 0.29 / 1.02 |
| 80 ms, 3 % | 0.08 / 1.62 | 0.35 / 1.05 |
| 180 ms, 1 % | 0.23 / 1.22 | 0.20 / 1.32 |
| 180 ms, 3 % | 0.22 / 1.62 | 0.52 / 2.96 |
| 80 ms, 3 %, repeat | 0.10 / 1.84 | 0.29 / 3.63 |
| 180 ms, 1 %, repeat | 0.31 / 1.18 | 0.18 / 1.16 |

In or just after the outage (4 or 5 events a cell, median / worst): ours was flagged at 80 ms 3 % (0.94 / 7.37 against
0.61 / 3.38) and at 180 ms 1 % (3.60 / 3.75 against 0.35 / 3.18). The repeats gave 0.67 / 5.82 against 0.38 / 5.71 and
0.85 / 3.32 against 1.83 / 6.12, so neither is reported as ours.

The wire records show the line as asked: one way 30 to 50 ms or 75 to 105 ms, loss about 1 or 3 %, one outage of 5 s.

Not measured: anything drawn, and longer or repeated outages.
