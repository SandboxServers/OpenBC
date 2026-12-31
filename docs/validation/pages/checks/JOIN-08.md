# JOIN-08: The score order and the modem record are mended on a branch. Still open: a player who has not yet said ready is not sent a newcomer's ship by ours, which awaits the owner's word (DIFF-19).

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-08

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Delay ready while others join, then send it and repeat once

**It passes when:** Check sync completion order, one membership, one initial world and client modem record

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 18 runs listed here (scene movejoin) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Two replayed clients (not game windows: openbc-replay saying what original clients said, tools/stock_ready.py), whole messages and how they came. The first holds back "ready", the second joins and makes a ship, then the first says ready, and again 15 s later. Three pairs on 17b53c6 (fights-m1-ready7/jr1 to jr3) and three with collisions off (col1 to col3): alike before and at the first ready, and at the second ready ours now sends the whole state again as the original does (at most every 5 s, a limit of ours; the original has none). Two things differ at the second ready: the two score messages come in the other order (each is one player's own record; effect on a client not tested), and the original sends the new-player notice (0x17) to the one who said ready twice. Read from its source: its host adds a ready player to the lists NoMe and Forward each time without looking, so after a second ready that player is listed twice (MultiplayerGame.cpp#ReceiveClientReadyMessage, TGNetGroup::AddPlayerToGroup). From the source, not flown: that player alone is affected from then on. What others send is relayed to them twice (shots and events handled twice on their screen), and their own relayed messages come back to them, because a relay takes the sender off the list once; others see nothing of it. Not copied (DIFF-16). The sources say a stock client says ready once. Beside it: with two replayed players the original's browser answer also lists "Dedicated Server", ours does not (HOST-06) 30 December: the owner approved sending the notice once (DIFF-16). Not closed by it: the two score messages at the second ready still come in the other order, which that approval does not name and whose effect on a client is not tested, and the client modem record the check asks for has not been read. The order of the two score messages, read in the stock scripts of missions 1, 2, 3 and 5, not flown: each message sets only the kills, deaths and score of the one player it names and builds the list anew from all of them, so the two in either order leave the same scores and the same list. Flown again 30 December on fix/join08-ready 41e3e0d1 (ready8, ours three times against the originals of ready7, which were not flown again): the two score messages now come in the original's order, and engineering's five-player test holds the modem flag at every ready. What still differs: before First says ready, the original sends it the newcomer's ship and ours does not (DIFF-19, on main since that round, not yet decided by the owner); ours' 'mission started' after a new ship (DIFF-17); the notice once (DIFF-16); the browser's 'Dedicated Server' entry (HOST-06). Seen beside it, no finding: in a starbase game the original's score messages can carry a row for player number 0, a death its script counts when a ship of no player explodes (Mission5 ObjectKilledHandler, read); no player sees it, since the score window lists connected players only.

**Finding:** seen

**Test or tool:** tests/test_join_flow.c

**Fixed or seen in:** 17b53c6

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-mj3"></a>mj3 | 2026-12-31 | a join beside a ship at full impulse | movejoin 1 3873e64e | original 1.1 dedicated server 81d884e1922c | 84131e96 | Inconclusive | A newcomer's game has the moving ship ahead of where it is for some three seconds on both servers; units off at the first reading and 1 and 2 s later: original 87/32/11, ours 84/30/11 (the first readings fall at different moments) |
| <a id="run-mj2"></a>mj2 | 2026-12-31 | a join beside a ship at full impulse | movejoin 1 3873e64e | original 1.1 dedicated server 81d884e1922c | 84131e96 | Inconclusive | A newcomer's game has the moving ship ahead of where it is for some three seconds on both servers; units off at the first reading and 1 and 2 s later: original 131/47/17, ours 226/102/36 (the first readings fall at different moments) |
| <a id="run-mj1"></a>mj1 | 2026-12-31 | a join beside a ship at full impulse | movejoin 1 3873e64e | original 1.1 dedicated server 81d884e1922c | 84131e96 | Inconclusive | A newcomer's game has the moving ship ahead of where it is for some three seconds on both servers; units off at the first reading and 1 and 2 s later: original 124/45/16, ours 245/118/43 (the first readings fall at different moments) |
| <a id="run-ready8-jr1"></a>ready8-jr1<br><a id="run-ready8-jr2"></a>ready8-jr2<br><a id="run-ready8-jr3"></a>ready8-jr3 | 2026-12-30 | ready held back, then said twice |  | original 1.1 dedicated server 81d884e1922c | 41e3e0d1 | Different | score messages in the original's order; still: before its ready, First is sent the newcomer's ship by the original and not by ours (DIFF-19); ours adds 'mission started' (DIFF-17); one new-player notice (DIFF-16); browser lists no 'Dedicated Server' |
| <a id="run-ready7-jr1"></a>ready7-jr1<br><a id="run-ready7-jr2"></a>ready7-jr2<br><a id="run-ready7-jr3"></a>ready7-jr3 | 2026-12-28 | ready held back, then said twice |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 17b53c6 | Different | alike but at the second ready: score messages in the other order, the original sends the new-player notice twice |
| <a id="run-ready5-jr1"></a>ready5-jr1<br><a id="run-ready5-jr2"></a>ready5-jr2<br><a id="run-ready5-jr3"></a>ready5-jr3<br><a id="run-ready5-os1"></a>ready5-os1<br><a id="run-ready5-os2"></a>ready5-os2<br><a id="run-ready5-os3"></a>ready5-os3 | 2026-12-28 | ready held back, then said twice |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 532724e | Different | alike before and at the first ready; at the second ready ours sends the mission start and player list only |
| <a id="run-ready-jr1"></a>ready-jr1<br><a id="run-ready-jr2"></a>ready-jr2<br><a id="run-ready-jr3"></a>ready-jr3 | 2026-12-28 | ready held back, then said twice |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 028740e | Different | at the first ready the other ship's main battery is lower on ours; before it and at the second ready ours sends less |

## What changed since

- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- 1f03eb8 Finer hulls for every ship, odd ships put out, wrong settings refused
- 9d1766b A newcomer is not started in a seat whose wreck still burns
- e33fe30 Review: modules of the older interface refused, 96 banks past the shields, settings' lines, farm limits, pyc15
