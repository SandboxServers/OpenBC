# VIEW-03: With one or two players on a modem both servers update alike: 10 a second, 8 to a modem player with five playing. Flown without a drawn screen, so not yet counted as closed.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Repeat host and client modem combinations with 1 through 5 players

**It passes when:** Compare upstream and downstream separately, thresholds 114 and 170 where applicable, crowded behavior

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene view3five, view3fiveboth, view3four, 3 more) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Scenes view3four and view3five 1, three pairs each (fights-sweeps vm/vn/vo, build e2d19788, reference pilot): Beta's game told it is on dial-up (setup modem), Alpha not, the rest computer captains, both turning. Updates counted from the packets each game received. Four players: 10.0 a second to both. Five: modem player 8.0 (every 125 ms), wired 10.0; alike on both servers in every flight (vm used an old helper without the modem stand-in and reads 10.0: not counted). Read from PhysicsObjectClass::IsUpdateDue. Runs rows made. view3two and view3three 1 (vp1 to vp3): two and three players 10.0 a second both ways. Upstream is 10.0 a second from both games in every flight, also the modem player's at five, where the source reads as if it were 8 (client behaviour, same on both, not explained). One player alone has nothing to receive. Distance thresholds 114 and 170 apply only with a dial-up host; the 343 tier shows as a second stream at a fifth of the rate. Both on modems (scenes view3twoboth and view3fiveboth, build 48482009, pilot c27, tapped, undrawn, 3 pairs each): own ship 100 ms with two playing and 125 ms with five, the other ship 500 and 625 ms, alike on both. To do: drawn runs or a proof of these scenes undrawn; three and four players with two modems. Excluded: a dedicated host itself on dial-up

**Test or tool:** tests/test_state_authority.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-n41-view3twoboth"></a>n41-view3twoboth<br><a id="run-n42-view3twoboth"></a>n42-view3twoboth<br><a id="run-n43-view3twoboth"></a>n43-view3twoboth | 2026-12-30 | two players, both on a modem | view3twoboth 1 fc98ccde | 81d884e1922c | 48482009 100d281796d5 | Matched | on both: own ship every 100 ms, the other (228 to 343 away) every 500 ms |
| <a id="run-n41-view3fiveboth"></a>n41-view3fiveboth<br><a id="run-n42-view3fiveboth"></a>n42-view3fiveboth<br><a id="run-n43-view3fiveboth"></a>n43-view3fiveboth | 2026-12-30 | five players, two on a modem | view3fiveboth 1 a2fa4a42 | 81d884e1922c | 48482009 100d281796d5 | Matched | on both: own ship every 125 ms, the other (228 to 343 away) every 625 ms |
| <a id="run-vp1-view3two"></a>vp1-view3two<br><a id="run-vp2-view3two"></a>vp2-view3two<br><a id="run-vp3-view3two"></a>vp3-view3two | 2026-12-29 | two players, one on a modem | view3two 1 5ec11305 | 81d884e1922c | e2d19788 modem 2 and 3 f14b919438a5 | Matched | on both: 10.0 updates a second to and from the modem player and the wired one |
| <a id="run-vp1-view3three"></a>vp1-view3three<br><a id="run-vp2-view3three"></a>vp2-view3three<br><a id="run-vp3-view3three"></a>vp3-view3three | 2026-12-29 | three players, one on a modem | view3three 1 1d1ead49 | 81d884e1922c | e2d19788 modem 2 and 3 f14b919438a5 | Matched | on both: 10.0 updates a second to and from the modem player and the wired one |
| <a id="run-vn1-view3four"></a>vn1-view3four<br><a id="run-vo2-view3four"></a>vo2-view3four<br><a id="run-vo3-view3four"></a>vo3-view3four | 2026-12-29 | four players, one on a modem | view3four 1 3ac524ad | 81d884e1922c | e2d19788 modem b f14b919438a5 | Matched | on both: 10.0 updates a second to the modem player and the wired one |
| <a id="run-vn1-view3five"></a>vn1-view3five<br><a id="run-vo2-view3five"></a>vo2-view3five<br><a id="run-vo3-view3five"></a>vo3-view3five | 2026-12-29 | five players, one on a modem | view3five 1 c5ad47e2 | 81d884e1922c | e2d19788 modem b f14b919438a5 | Matched | on both: modem player 8.0 a second (125 ms), wired 10.0 |
| <a id="run-vm1-view3four"></a>vm1-view3four | 2026-12-29 | four players, one on a modem, old helper | view3four 1 3ac524ad | 81d884e1922c | e2d19788 modem f14b919438a5 | Inconclusive | 10.0 updates a second to both |
| <a id="run-vm1-view3five"></a>vm1-view3five | 2026-12-29 | five players, one on a modem, old helper | view3five 1 c5ad47e2 | 81d884e1922c | e2d19788 modem f14b919438a5 | Inconclusive | 10.0 updates a second to both |
