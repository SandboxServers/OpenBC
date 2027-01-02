# HOST-05: A server answers the server browser as the original does, but for two added fields and staying open after a round, both on purpose.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-05

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Query basic, info, rules, players and combined status on each lobby transition

**It passes when:** Compare fields, delimiters, identifiers, response parts, version, names and query completion

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 6 runs listed here flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Every question, with keys alone and together, in three pairs (q8 to q10) of the lobby empty, joining and leaving: the same answers. Before the fix ours sent the whole status to anything, numbered every answer 1.1, never split, and listed Dedicated Server always. The states ready, debrief and reset are not flown (HOST-09) 2026-12-29, farm (m0-checks, on 53602b3): stock_host.py --scene states, three pairs: all 17 questions answered alike at the results and after a reset (but for DIFF-04 and the most players). While choosing a ship only status was asked. 2 January: farm/host05 h051 to h053 (scene states, c7ef6054): all questions asked while a player chooses a ship and in every other state. Read again by evidence engineering field by field, all three pairs: the answers differ only in gametype and maptitle (DIFF-29), and, after a round has ended and a restart, in gamemode and in whether a newcomer gets in (DIFF-04; a newcomer at a full server during the results is told "Too many players" on ours and stays at "Connecting..." on the original). Order and numbering of the parts alike. Joining, leaving, several keys and echo: q8 to q10 above.

**Finding:** checked

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 53602b3

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-m0a1-questions"></a>m0a1-questions<br><a id="run-m0a2-questions"></a>m0a2-questions<br><a id="run-m0a3-questions"></a>m0a3-questions | 2026-12-29 | every question at the results and after a reset |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | all 17 questions answered the same |
| <a id="run-q10-status"></a>q10-status<br><a id="run-q8-status"></a>q8-status<br><a id="run-q9-status"></a>q9-status | 2026-12-28 | lobby empty, joining and leaving; names short |  | original 1.1 dedicated server 81d884e1922c | 2b93227 | Matched | All questions of the empty lobby, one client, two of one name, the first gone and all gone answered the same. The long-name state differs: HOST-10 |

## What changed since

- e138b9e The FedStarbase's data, as a ship no player may choose
- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- fd123d7 A ban list of any length is read whole
- LAB-10 is proven on Windows and Linux
