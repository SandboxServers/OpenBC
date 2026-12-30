# REPAIR-06: A newcomer sees the same repairs, and wrecks now list the same systems; on later lives ours lists a few fewer, with no known effect.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Join mid-repair, take another hit at completion then die and respawn

**It passes when:** One completion per actual repair, correct viewer state and no work on retired objects

## Proof

Die: the original puts a wreck's Warp Core and Shield Generator on the repair list when its explosion ends, unless they are listed (stock recordings, three ship types: of 432 deaths with neither listed, 417 got both at the explosion's end; all others are accounted for in the recordings: the pair came 0.4 to 1.7 s off the announced end, the round restarted before it (ours drops them then too), or the client whose traffic was read had left). Ours does so since bba6274 (test_self_destruct fails without it; one real-client run, eng1-deaths). Still differs on later lives in scene deaths: at the moment of death the original also clears listed systems that ours keeps (repair completed three, cannot repair one), so ours then adds only one or neither at the end. Wreck only; no effect on play known. Join mid-repair (scene repairs 3, en21 to en26, the other player rejoins at the end): the rejoiner's screen shows the same hull as the owner's at each step on both servers, still rising in four of the six runs. By the sources neither server sends a late joiner the repair list, only later events; no packets compared. Not tried: a hit at completion, respawn

**Test or tool:** tests/test_repair_completion_events.c
