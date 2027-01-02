# JOIN-11: Leaving looks alike for those who stay. Reopened: shots passed through a leaver's burning wreck on ours, not on the original; mended, but not yet flown with beams or a newcomer in the seat.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-11

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Leave at connect, verification, ready, selection, alive, dying and results

**It passes when:** Check both remaining clients, all related objects, scores, announced departure and reusable seat

## Proof

Reopened 2 January: no pair of 31 December fired at a leaver's wreck. Found since: the original's wreck stops shots (torpedojoin v3, three pairs), ours let them through until #460. Closes again when that mend is flown on both with beams and with the seat taken. Three clients, the third leaves (tools/stock_leave.py, a lab copy of its own for every third client; fights-m1-leave6 and -leave7), three pairs of each. The same for those who stay: leaving at ship selection (menu, program ended), while files are checked and just as the client says it is in the game (program ended): player messages, reliable game messages, browser answers 5 and 75 s after, the return and the new player number. Flying, blowing up and at the results screen: player messages, score messages and the score tables of the two who stay are the same. Before the repair-list fixes (engineering) ours listed fewer systems of the wreck (0x06). Re-flown with them (ad75c2c, fights-m1-leave9): flying, blowing up and results screen, three pairs of each, against the original runs of leave6 and leave7: 14 of 15 the same, and three new pairs of the one that was not (client ended while blowing up, dk4 to dk6) the same. The odd one: that original run listed 3 systems, the other five of the case 2, as ours did in all six. Fixed on the way and checked (4b2a0b3): who leaves with a ship after the round is over has one death more. Not tried: at the connect itself (JOIN-02 has it). Pair ck1 is not counted: on ours the client was already flying when it was ended (ck4 instead). The pairs flown before 2026-12-28 noon in fights-m1-leave to -leave5 are withdrawn (two games in one folder) Leaver's wreck, scene leaveralive 3 (fights-life la4* and la5*, new pilot, 2 January, re-read from the recordings): of the torpedo volleys fired after the leave, stopped 7 of 10 on the original, 0 of 4 on main 51ad2cdd, 6 of 8 with the mend (fd84ddd6, now #460). Stopped means the ship behind lost no shield. The wreck stayed 5 to 15 s on both. Not flown: the seat taken while the wreck is there, beams.

**Test or tool:** tests/test_join_flow.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-leave-sq1"></a>leave-sq1<br><a id="run-leave-sq2"></a>leave-sq2<br><a id="run-leave-sq3"></a>leave-sq3 | 2026-12-28 | leaves at ship selection by the menu |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| <a id="run-leave-sk1"></a>leave-sk1<br><a id="run-leave-sk2"></a>leave-sk2<br><a id="run-leave-sk3"></a>leave-sk3 | 2026-12-28 | client ended at ship selection |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| <a id="run-leave-rq1-again"></a>leave-rq1-again<br><a id="run-leave-rq2-again"></a>leave-rq2-again<br><a id="run-leave-rq3-again"></a>leave-rq3-again | 2026-12-28 | leaves by the menu from the results screen |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, ad75c2c | Matched | the same but for times |
| <a id="run-leave-rq1"></a>leave-rq1<br><a id="run-leave-rq2"></a>leave-rq2<br><a id="run-leave-rq3"></a>leave-rq3 | 2026-12-28 | leaves by the menu from the results screen |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 4b2a0b3 | Different | score tables, one more death for the leaver, player and score messages the same; fewer repair-list events on ours |
| <a id="run-leave-rd1"></a>leave-rd1<br><a id="run-leave-rd2"></a>leave-rd2<br><a id="run-leave-rd3"></a>leave-rd3 | 2026-12-28 | client ended as it says it is in the game |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| <a id="run-leave-dq1-again"></a>leave-dq1-again<br><a id="run-leave-dq2-again"></a>leave-dq2-again<br><a id="run-leave-dq3-again"></a>leave-dq3-again | 2026-12-28 | leaves by the menu while its ship blows up |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, ad75c2c | Matched | the same but for times |
| <a id="run-leave-dq1"></a>leave-dq1<br><a id="run-leave-dq2"></a>leave-dq2<br><a id="run-leave-dq3"></a>leave-dq3 | 2026-12-28 | leaves by the menu while its ship blows up |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, a3e0e1a | Different | player and removal messages the same; no late repair-list events on ours |
| <a id="run-leave-dk1-again"></a>leave-dk1-again<br><a id="run-leave-dk2-again"></a>leave-dk2-again<br><a id="run-leave-dk4-again"></a>leave-dk4-again<br><a id="run-leave-dk5-again"></a>leave-dk5-again<br><a id="run-leave-dk6-again"></a>leave-dk6-again | 2026-12-28 | client ended while its ship blows up |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, ad75c2c | Matched | the same but for times |
| <a id="run-leave-dk3-again"></a>leave-dk3-again | 2026-12-28 | client ended while its ship blows up |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, ad75c2c | Different | the original listed 3 systems for repair, ours 2 |
| <a id="run-leave-dk1"></a>leave-dk1<br><a id="run-leave-dk2"></a>leave-dk2<br><a id="run-leave-dk3"></a>leave-dk3 | 2026-12-28 | client ended while its ship blows up |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, a3e0e1a | Different | player message the same; no late repair-list events on ours |
| <a id="run-leave-ck4"></a>leave-ck4 | 2026-12-28 | client ended while its files are checked |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 4b2a0b3 | Matched | messages to both who stay, browser answers, return and player number the same |
| <a id="run-leave-ck2"></a>leave-ck2<br><a id="run-leave-ck3"></a>leave-ck3 | 2026-12-28 | client ended while its files are checked |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| <a id="run-leave-aq1-again"></a>leave-aq1-again<br><a id="run-leave-aq2-again"></a>leave-aq2-again<br><a id="run-leave-aq3-again"></a>leave-aq3-again | 2026-12-28 | leaves by the menu while flying |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, ad75c2c | Matched | the same but for times |
| <a id="run-leave-aq1"></a>leave-aq1<br><a id="run-leave-aq2"></a>leave-aq2<br><a id="run-leave-aq3"></a>leave-aq3 | 2026-12-28 | leaves by the menu while flying |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, a3e0e1a | Different | score tables, player messages and score message the same; fewer repair-list events on ours |
| <a id="run-leave-ak1-again"></a>leave-ak1-again<br><a id="run-leave-ak2-again"></a>leave-ak2-again<br><a id="run-leave-ak3-again"></a>leave-ak3-again | 2026-12-28 | client ended while flying |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, ad75c2c | Matched | the same but for times |
| <a id="run-leave-ak1"></a>leave-ak1<br><a id="run-leave-ak2"></a>leave-ak2<br><a id="run-leave-ak3"></a>leave-ak3 | 2026-12-28 | client ended while flying |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, a3e0e1a | Different | score tables, player messages and score message the same; fewer repair-list events on ours |
