# NET-07, what our server holds over a long run: result (build caa37278, undrawn, 2027-01-02)

Rule: `net07-counts-rule.md`. Scene `netsoak`, 101 minutes a run, our server only, 3 runs. Graded by
`net07-counts-grade.py`.

**Passes in 3 of 3: after each of the four waves the server holds what it held after the first.**

| In the empty stretches after waves 1 to 4 | Run 1 | Run 2 | Run 3 |
|---|---|---|---|
| Slots in use (the server and the one player who stays) / ships | 2 / 1 in all four | 2 / 1 | 2 / 1 |
| Messages waiting for an ACK | 0 | 0 | 0 |
| Torpedoes flying | 0 | 0 | 0 |
| Process handles | 99, 99, 99, 99 | 98, 98, 98, 98 | 105, 105, 105, 105 |
| Private memory, MiB | 88.4 level | 88.4 level | 88.1 level |
| Middle minute's 99th-percentile tick, us | 182, 191, 176, 173 | 198, 199, 200, 195 | 245, 241, 245, 312 |

In the whole run: 0 ticks over 33 ms; worst minute's 99th percentile 3212, 5008 and 1747 us; most messages waiting at
any report 14, 12 and 7; no handle reading failed; no game crash; each server stopped when told. Each run has one error
line, `bind() failed on port 6500`, the LAN query port being taken on the shared farm machine.

Limits: the counts are read once a minute, so a short peak between two readings is not seen; 101 minutes; no wrap of
the message numbers (see NET-02); the original server is not measured this way.
