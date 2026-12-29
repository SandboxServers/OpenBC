# JOIN-11: Leaving at any stage looks alike to the others on both servers.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-11

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Leave at connect, verification, ready, selection, alive, dying and results

**It passes when:** Check both remaining clients, all related objects, scores, announced departure and reusable seat

## Proof

Three clients, the third leaves (tools/stock_leave.py, a lab copy of its own for every third client; fights-m1-leave6 and -leave7), three pairs of each. The same for those who stay: leaving at ship selection (menu, program ended), while files are checked and just as the client says it is in the game (program ended): player messages, reliable game messages, browser answers 5 and 75 s after, the return and the new player number. Flying, blowing up and at the results screen: player messages, score messages and the score tables of the two who stay are the same. Before the repair-list fixes (engineering) ours listed fewer systems of the wreck (0x06). Re-flown with them (ad75c2c, fights-m1-leave9): flying, blowing up and results screen, three pairs of each, against the original runs of leave6 and leave7: 14 of 15 the same, and three new pairs of the one that was not (client ended while blowing up, dk4 to dk6) the same. The odd one: that original run listed 3 systems, the other five of the case 2, as ours did in all six. Fixed on the way and checked (4b2a0b3): who leaves with a ship after the round is over has one death more. Not tried: at the connect itself (JOIN-02 has it). Pair ck1 is not counted: on ours the client was already flying when it was ended (ck4 instead). The pairs flown before 2026-12-28 noon in fights-m1-leave to -leave5 are withdrawn (two games in one folder)

**Test or tool:** tests/test_join_flow.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | leaves at ship selection by the menu |  | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| 2026-12-28 | leaves at ship selection by the menu |  | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| 2026-12-28 | leaves at ship selection by the menu |  | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| 2026-12-28 | client ended at ship selection |  | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| 2026-12-28 | client ended at ship selection |  | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| 2026-12-28 | client ended at ship selection |  | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| 2026-12-28 | leaves by the menu from the results screen |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | leaves by the menu from the results screen |  | work/m1-host, 4b2a0b3 | Different | score tables, one more death for the leaver, player and score messages the same; fewer repair-list events on ours |
| 2026-12-28 | leaves by the menu from the results screen |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | leaves by the menu from the results screen |  | work/m1-host, 4b2a0b3 | Different | score tables, one more death for the leaver, player and score messages the same; fewer repair-list events on ours |
| 2026-12-28 | leaves by the menu from the results screen |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | leaves by the menu from the results screen |  | work/m1-host, 4b2a0b3 | Different | score tables, one more death for the leaver, player and score messages the same; fewer repair-list events on ours |
| 2026-12-28 | client ended as it says it is in the game |  | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| 2026-12-28 | client ended as it says it is in the game |  | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| 2026-12-28 | client ended as it says it is in the game |  | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| 2026-12-28 | leaves by the menu while its ship blows up |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | leaves by the menu while its ship blows up |  | work/m1-host, a3e0e1a | Different | player and removal messages the same; no late repair-list events on ours |
| 2026-12-28 | leaves by the menu while its ship blows up |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | leaves by the menu while its ship blows up |  | work/m1-host, a3e0e1a | Different | player and removal messages the same; no late repair-list events on ours |
| 2026-12-28 | leaves by the menu while its ship blows up |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | leaves by the menu while its ship blows up |  | work/m1-host, a3e0e1a | Different | player and removal messages the same; no late repair-list events on ours |
| 2026-12-28 | client ended while its ship blows up |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | client ended while its ship blows up |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | client ended while its ship blows up |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | client ended while its ship blows up |  | work/m1-host, ad75c2c | Different | the original listed 3 systems for repair, ours 2 |
| 2026-12-28 | client ended while its ship blows up |  | work/m1-host, a3e0e1a | Different | player message the same; no late repair-list events on ours |
| 2026-12-28 | client ended while its ship blows up |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | client ended while its ship blows up |  | work/m1-host, a3e0e1a | Different | player message the same; no late repair-list events on ours |
| 2026-12-28 | client ended while its ship blows up |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | client ended while its ship blows up |  | work/m1-host, a3e0e1a | Different | player message the same; no late repair-list events on ours |
| 2026-12-28 | client ended while its files are checked |  | work/m1-host, 4b2a0b3 | Matched | messages to both who stay, browser answers, return and player number the same |
| 2026-12-28 | client ended while its files are checked |  | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| 2026-12-28 | client ended while its files are checked |  | work/m1-host, a3e0e1a | Matched | messages to both who stay, browser answers, return and player number the same |
| 2026-12-28 | leaves by the menu while flying |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | leaves by the menu while flying |  | work/m1-host, a3e0e1a | Different | score tables, player messages and score message the same; fewer repair-list events on ours |
| 2026-12-28 | leaves by the menu while flying |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | leaves by the menu while flying |  | work/m1-host, a3e0e1a | Different | score tables, player messages and score message the same; fewer repair-list events on ours |
| 2026-12-28 | leaves by the menu while flying |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | leaves by the menu while flying |  | work/m1-host, a3e0e1a | Different | score tables, player messages and score message the same; fewer repair-list events on ours |
| 2026-12-28 | client ended while flying |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | client ended while flying |  | work/m1-host, a3e0e1a | Different | score tables, player messages and score message the same; fewer repair-list events on ours |
| 2026-12-28 | client ended while flying |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | client ended while flying |  | work/m1-host, a3e0e1a | Different | score tables, player messages and score message the same; fewer repair-list events on ours |
| 2026-12-28 | client ended while flying |  | work/m1-host, ad75c2c | Matched | the same but for times |
| 2026-12-28 | client ended while flying |  | work/m1-host, a3e0e1a | Different | score tables, player messages and score message the same; fewer repair-list events on ours |

## What changed since

- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- e0e4c86 Who did damage and then left is still credited when the ship dies
- b0de579 server.toml is held to the command line's ranges, and a wrong file starts nothing
- 9d1766b A newcomer is not started in a seat whose wreck still burns
