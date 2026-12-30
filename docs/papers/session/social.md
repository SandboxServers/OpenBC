# Chat, teams and audience

The server, not the sender's game, decides who receives a chat line.

*For a player: chat to all reaches everybody who has finished joining. Team chat reaches teammates who have a ship.
Before you pick a ship, team chat doesn't reach you.*

## Claim and scope

Chat routing, names and team choice in OpenBC at `b1a00877`. Team rules and friendly fire belong to
[teams](../matches/teams.md).
Numbers and order checked against ed287389.

## Vocabulary and state

| State | Owner | Reset |
|---|---|---|
| Name | Server roster, unique without regard to capitals | When the player leaves |
| Team (0 or 1) | Server, per seat | Round restart; restored with a returning name in the same round |
| In game | Has sent "ready" after loading | When removed |

## Control

| Message | Sender | Server checks and changes | Receivers |
|---|---|---|---|
| Chat (`0x2C`) | A game | Rewrites a wrong sender number | Every player in game, sender included |
| Team chat (`0x2D`) | A game | Rewrites a wrong sender number | See below |
| Team choice (`0x41`) | A game | Only for the sender's own number; records team 0 or 1 | Every player in game, sender included |

The code is the chat and team cases of [`do_game_message`](../../../src/server/server_dispatch.c) and
[`send_team_chat`](../../../src/server/server_dispatch.c).

## Order and mechanism

A message is taken only from a player who has at least been sent the settings. It's forwarded only to players in game,
so somebody still loading misses it, and nothing is replayed to them later.

Team chat goes to each player in game who has a ship, flying or still burning. In a team mission, if the sender also
has a ship, only those on the sender's team get it, the sender included. Without teams, or from a sender without a
ship, everybody with a ship gets it.

Names are told between games when the server learns them, before anybody is "in game": the newcomer hears of those
there, then of itself, and the others hear of the newcomer. A renamed player is announced first under the name asked
for and then under the new one.

The server can also send chat itself, for example friendly-fire warnings, under player number 1.

## Quantitative contract

Nothing to compute. The handler sets no rate limit of its own.

## Why

| Behaviour | Kind of reason |
|---|---|
| Echo to the sender | Compatibility |
| Team chat only to those with a ship | Compatibility: follows the original |
| Sender number rewritten | Ours, against forged names |
| The name order at join | Compatibility |

## Evidence

| Claim | Evidence |
|---|---|
| Chat to all, including long and accented text, alive, dead and after a round | [MODE-09](../../validation/pages/checks/MODE-09.md), In progress. Chat from the lobby isn't tried. |
| Chat and team chat messages as on the original | [TX-0x2C](../../validation/pages/checks/TX-0x2C.md), [TX-0x2D](../../validation/pages/checks/TX-0x2D.md), Proven, to renew |
| Names and numbers at join | [JOIN-17](../../validation/pages/checks/JOIN-17.md), Matched, to renew |
| Renamed players | [JOIN-04](../../validation/pages/checks/JOIN-04.md), Matched, to renew |
| Ours | [`tests/test_join_flow.c`](../../../tests/test_join_flow.c). Read, not run for this paper. |

The team-chat audience for players without a ship is stated from the code. No record read here tries it.

## Interactions

- Late joiners in a team mission get each player's team with the scores.
- A team choice with a team above 1, or of any length but six bytes, is dropped and not forwarded
  ([`bc_message_is_whole`](../../../src/shared/protocol/game_events.c)).
- A banned or refused player receives nothing.

## Reproduction and limits

Three stock games, two on one team, one without a ship: send team chat from each and note who sees it. Untried: the
game's own maximum line length, chat during a restart.

## Maintenance

Affected pages: [game modes and scoring](../../reference/game-modes-and-scoring.md). Reopen on a change to the chat,
team or introduction code.
