# What happens when a player joins

A stock game joins openbc-server the way it joins the original server: it asks to connect, proves that its game files
match, gets the match settings and learns what's already going on. The player needs no mod. Being in the game still
isn't the same as having a ship that others can see.

![Sequence between your game, the server and the others: the server checks ban, password and seat, makes you wait if a round is over, gives you a number, checks your files, sends settings, then rules and the round so far once you say ready. You're in, with no ship yet.](images/a-player-joins.drawio.svg)

In order: the server checks who you are, compares your files, sends the settings, and after your game says it's ready,
sends the rules and the round so far. That puts you in the game, still without a ship. The sections below say the same
in words.

## At the door

The server first looks at who is asking. It turns the player away if:

- their address is on the ban list. The server checks both the address their game states and the address the packets
  come from.
- the server has a password and theirs doesn't match.
- every seat is taken. By default there are nine seats, one of them the server's own, so eight players fit. The host can make room for up to 16.

## Names

The server tells the newcomer who's there, and tells the others who has arrived. Two players can't have the same
name: the later one gets a number added. Nobody is told another player's real address. A player who left and comes back under the same name during the same round
gets their score back.

## File checks

The server asks the game for fingerprints of its script files and compares them with the
[manifest](file-checks-and-data.md). A player with a different game version or a changed or missing file is refused and
told which file. A server that finds no manifest doesn't start, unless it was told not to check (`--no-checksum`).

## Waiting is not a refusal

Two things can hold a newcomer up:

| Wait | What happens |
|---|---|
| The round is over and the next hasn't started | The player waits and comes in with the next round. After about 46 seconds they're told that they timed out. |
| The last ship from this seat is still burning | The server holds the settings back until the wreck is gone. |

## Getting into the game

1. The server sends the settings: the map, whether collisions do damage, the seat, the game time, and the new name if
   it changed one.
2. The game loads and says it's ready.
3. The server sends the mission rules.
4. It sends the snapshot of the round so far: the scores, every ship as it is now, the torpedoes in flight and the
   holes in the hulls.
5. It tells everyone that the newcomer is in.

## Your ship, on your screen and on theirs

When the player picks a ship, their game creates it at once and sends it to the server. So the player sees it before
anyone has agreed to it.

![Your game sends the ship; if the server accepts it, it passes it to the others, who see it and see it turn. If not, only you see it. Different figures put you out when you report a position.](images/a-ship-appears.drawio.svg)

| What the server finds | What the others see |
|---|---|
| A ship in its data that players may fly, with the systems that ship has | The ship. The server passes it on. |
| A ship that isn't in its data, may not be flown, or has other systems | Nothing. The player stays connected and flies a ship only they see. |
| Figures that differ from the server's, such as a stronger hull changed after the file check | The player is thrown out as soon as their game reports its position. |

The reliable test takes two people: one turns the ship, and the other says that it turns. If they don't see it, read
[I can fly, but my friend can't see my ship](../play/friend-cant-see-my-ship.md).

## Leaving

The server removes a player who says goodbye, or who hasn't been heard from for 45 seconds. Their ship is lost,
torpedoes they've already fired fly on, and their score is kept in case they return.

## How this compares with the original

Parts of joining have been compared in paired games with the original server and are marked as matching. Other parts
are still being checked, and a few differ on purpose: a returning player keeps the old score
([JOIN-22](../validation/pages/checks/JOIN-22.md)), and newcomers can join the next round
([END-17](../validation/pages/checks/END-17.md)). The [checklist](../validation/CHECKLIST.md) shows each one.

## Next steps

- [A round from creation to restart](a-round.md)
- [How the file checks and the data work](file-checks-and-data.md)
- [Joining an active battle](../papers/join.md), the technical paper

*Applies to the main branch. There are no releases yet.*
