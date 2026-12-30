# VIEW-03: A player on a modem is updated a little less often once five play: 8 times a second instead of 10. Our server does exactly what the original does.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Repeat host and client modem combinations with 1 through 5 players

**It passes when:** Compare upstream and downstream separately, thresholds 114 and 170 where applicable, crowded behavior

## Proof

Scenes view3four and view3five 1, three pairs each (fights-sweeps vm/vn/vo, build e2d19788, reference pilot): Beta's game told it is on dial-up (setup modem), Alpha not, the rest computer captains, both turning. Updates counted from the packets each game received. Four players: 10.0 a second to both. Five: modem player 8.0 (every 125 ms), wired 10.0; alike on both servers in every flight (vm used an old helper without the modem stand-in and reads 10.0: not counted). Read from PhysicsObjectClass::IsUpdateDue. To do: runs rows from these flights; one, two and three players (by source as four). Excluded: a dedicated host itself on dial-up

**Test or tool:** tests/test_state_authority.c
