# RUN-06, the worst failure again: result (build d93e8ea4, undrawn, 2027-01-02)

Rule: `run06-rule.md`. Scene `run06`, 12 runs per server, same games and bot script on both.

**Shown: the original's server stopped in 4 of 12 runs, ours in none of 12.**

| | Ours (12) | Original (12) |
|---|---|---|
| Alpha's new ship given the new starbase's number | 0 | 4 |
| Server stopped at the next fight | 0 | 4 (the same four) |
| Next kill scored | 12 | 8 |

Together with RUN-05's starbase runs: the original stopped 7 times in 22, each time with the numbers clashing and never
without. Reproducer: `python tools/farm/farm.py ... 1:run06:stock:client`, about one run in three shows it. The cause is
the numbering fault in `original-defects.md` (Mission5); ours gives a new starbase a number block of its own
(`test_late_join.c`). Both stages of the row, stock games on the original and the same games on ours, are these runs;
there is no separate run with another script.
