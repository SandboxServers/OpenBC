# NET-04: A paused player gets the same messages and catches up alike. A kill by beam is credited 1 to 3 points lower on ours; kept for now, waiting for the owner.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-04

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Pause one receiver while newer unreliable samples and reliable actions accumulate

**It passes when:** Compare coalescing, retained critical events, backpressure and recovery

## Proof

1 January: scene netbacklog (world consistency, net04-rule.md): the frozen player gets the same reliable messages and catches up within 0.1 s. Kill credit (combat damage, net04-credit.md, third set ne1, repair off, undrawn, d93e8ea4): ours 69.0 against 71.3, lower in 6 of 6 hull values (DIFF-59). The bigger last hit can decide who gets a kill, rarely: when the hull left is between our 75 and the original's hit (up to 2.6), ours kills half a second later, in which another shooter or repair can get in; a ship is not saved by it otherwise, as the rest is dealt when the beam stops (read from combat.c, not flown).

**Finding:** seen

**Test or tool:** tests/test_client_transport.c

**Fixed or seen in:** d93e8ea4
