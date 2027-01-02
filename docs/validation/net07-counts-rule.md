# NET-07, what our server holds over a long run: the rule, written before the flights are read

Scene `netsoak` as in `net07-rule.md`, our server only, build caa37278 (which adds a "Held:" line to the tick report,
once a minute), 3 runs of about 100 minutes. The harness reads the process handle count once a minute.

Passes if, in every run: slots in use and ships come back to the same low count in each empty stretch; messages waiting
for an ACK come back to under 20 there; torpedoes come back to 0; the handle count in the empty stretch after wave 4 is
not more than 5 above the one after wave 1; no minute has more than 1 % of its ticks late, and the last empty stretch's
99th-percentile tick is not more than twice the first's. A handle reading that fails does not pass.
