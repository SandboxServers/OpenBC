# NET-07: rounds, long empty stretches, everybody back at once: result (build d93e8ea4, undrawn, 2027-01-02)

Rule: `net07-rule.md`. Scene `netsoak`, about 100 minutes a run, 3 runs per server. Graded by `net07-grade.py`.

**Ours came through all four waves in 3 of 3 runs. The original's server game did so in 0 of 3.**

| | Ours (3) | Original (3) |
|---|---|---|
| Waves in which all six captains got in and later left | 4, 4, 4 | 2, 1, 2, then its server game stopped answering |
| First restart with no answer | none | 80, 55, 80 min |
| Game crash or hang report | 0 | 1 crash; hang file in 2 |
| Between waves, beside the staying ship | only left-over ships (`NAME - D1`) | the same until its server stopped; then the captains stay listed |
| Server private memory in the empty stretches after waves 1 to 4, MiB | 65 71 71 71; 64 70 70 70; 64 68 68 68 | not measured |
| Server told to stop, and stopped | 3 of 3 | not judged |

Of rule item 4 only the memory part is shown (handle counts were not recorded): wave 4 is 7.5 to 9 % above wave 1 (limit 10 %) and level from wave 2. Item 5: two runs of ours have
one error line, `bind() failed on port 6500`, the LAN query port being taken on the shared farm machine; no other.
The left-overs are the same known kind as in NET-03 and are on both servers.

Not measured: the handle count (the farm recorded 0), queue lengths, tick drift and slot growth inside the server, and
a wrap of the message numbers (see NET-02). Why the original's server stops is not looked into.
