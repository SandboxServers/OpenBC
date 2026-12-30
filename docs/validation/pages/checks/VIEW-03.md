# VIEW-03: A player on a modem is updated a little less often once five play: 8 times a second instead of 10. Our server does exactly what the original does.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Repeat host and client modem combinations with 1 through 5 players

**It passes when:** Compare upstream and downstream separately, thresholds 114 and 170 where applicable, crowded behavior

## Proof

Scenes view3four and view3five 1, three pairs each (fights-sweeps vm/vn/vo, build e2d19788, reference pilot): Beta's game told it is on dial-up (setup modem), Alpha not, the rest computer captains, both turning. Updates counted from the packets each game received. Four players: 10.0 a second to both. Five: modem player 8.0 (every 125 ms), wired 10.0; alike on both servers in every flight (vm used an old helper without the modem stand-in and reads 10.0: not counted). Read from PhysicsObjectClass::IsUpdateDue. Runs rows made. To do: one, two and three players (by source as four). Excluded: a dedicated host itself on dial-up

**Test or tool:** tests/test_state_authority.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-vn1-view3four"></a>vn1-view3four<br><a id="run-vo2-view3four"></a>vo2-view3four<br><a id="run-vo3-view3four"></a>vo3-view3four | 2026-12-29 | four players, one on a modem | view3four 1 3ac524ad | 81d884e1922c | e2d19788 modem b f14b919438a5 | Matched | on both: 10.0 updates a second to the modem player and the wired one |
| <a id="run-vn1-view3five"></a>vn1-view3five<br><a id="run-vo2-view3five"></a>vo2-view3five<br><a id="run-vo3-view3five"></a>vo3-view3five | 2026-12-29 | five players, one on a modem | view3five 1 c5ad47e2 | 81d884e1922c | e2d19788 modem b f14b919438a5 | Matched | on both: modem player 8.0 a second (125 ms), wired 10.0 |
| <a id="run-vm1-view3four"></a>vm1-view3four | 2026-12-29 | four players, one on a modem, old helper | view3four 1 3ac524ad | 81d884e1922c | e2d19788 modem f14b919438a5 | Inconclusive | 10.0 updates a second to both |
| <a id="run-vm1-view3five"></a>vm1-view3five | 2026-12-29 | five players, one on a modem, old helper | view3five 1 c5ad47e2 | 81d884e1922c | e2d19788 modem f14b919438a5 | Inconclusive | 10.0 updates a second to both |
