# CONTACT-06, going in and out of a damaging nebula: the rule, written before the judged flights

Scene `nebulainout`, version 4: on Multi6 a shuttle with neither shield generator nor repair goes out
of the nebula and in again (30 s in, 25 s out). Mission 5's starbase, also without repair ordered,
stands where that mission puts it. Three pairs, build `d9db7bc3`, undrawn. The probes do not count.

| Reading | Pass |
|---|---|
| Shuttle's hull at the end of every step, ours against the median of the original's three | at most 0.4 percent apart (one step of the wire's 255) |
| Loss while outside, both servers | at most 0.4 percent in any one stay |
| The starbase's hull over the run | reported, not judged: our server leaves the starbase out of environment damage (`bc_world_step`), which this is to measure |
