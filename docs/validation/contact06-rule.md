# CONTACT-06, going in and out of a damaging nebula: the rule, written before the judged flights

Scene `nebulainout`, version 4: on Multi6 a shuttle with neither shield generator nor repair goes out
of the nebula and in again (30 s in, 25 s out). Mission 5's starbase, also without repair ordered,
stands where that mission puts it. Three pairs, build `d9db7bc3`, undrawn. The probes do not count.

| Reading | Pass |
|---|---|
| Shuttle's hull at the end of every step, ours against the median of the original's three | at most 0.4 percent apart (one step of the wire's 255) |
| Loss while outside, both servers | at most 0.4 percent in any one stay |
| The starbase's hull over the run | reported, not judged: our server leaves the starbase out of environment damage (`bc_world_step`), which this is to measure |

## Result: in and out passes; the station is left out on ours (1 January 2027)

`B:/openbc/farm/contact06`, 6 runs, none crashed.

- Shuttle's hull at the end of each of the 12 steps: ours, all three runs, equals the original's
  median (100, 99.61, ... 92.16). Loss outside: at most 0.39 on both. **Pass.**
- Starbase (220,000 hull, no shields, one step of the wire is about 860 points): the original's reads
  99.61 through most of each run and returns to 100 at times; ours reads 100 throughout. Ours does not
  harm it (`bc_world_step` says so). Not mended.
- Two overlapping nebulae: the only damaging nebula a multiplayer map has is Multi6's one, so there is
  no damage to overlap. What an overlap does to sensors (Multi5) is not tested: one probe could not
  show it, as a watcher that has seen a ship keeps it.

Corrected after the flights (2 January 2027): version 4 of `nebulainout` expected "done" of one
`wait` step, which answers "waited". All six judged runs, ours and the original's, answered
"waited"; they were judged by the hull per step, so the result stands. Only that expected answer
was changed, so the runs' recorded scene hash (0ebe6d56) is of the text before.

Version 1 of the scene, a probe that no result cites, was taken out of the file: the lab check
grades a file's first version, and it put Beta in ship 29, which that check cannot imitate
(git history has it, 872564fe).
