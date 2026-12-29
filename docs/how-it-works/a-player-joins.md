# What happens when a player joins

A stock game joins openbc-server the way it joins the original server: it asks to connect, proves that its game
files match, gets the match settings, and then learns what's already going on. The player needs no mod.

![Steps between the player's game, the server and the other players, from connecting to the new ship.](images/a-player-joins.drawio.svg)

## At the door

The server first looks at who is asking. It turns the player away if:

- their address is on the ban list. The server checks both the address their game states and the address the packets
  come from.
- the server has a password and theirs doesn't match.
- every seat is taken. By default there are nine seats, one of them the server's own, so eight players fit.

If the round is over and the next one hasn't started, the newcomer waits. If it takes too long, they're told that
they timed out.

## Names

The server tells the newcomer who's there, and tells the others who has arrived. Two players can't have the same
name: the later one gets a number added.

A player who left and comes back under the same name during the same round gets their score back.

## File checks

The server asks the game for fingerprints of its script files and compares them with the
[manifest](file-checks-and-data.md). A player with a different game version or a changed or missing file is told
which, and doesn't get in. Without a manifest, the server lets every game in and warns you when it starts.

## Getting into the game

1. If the last ship from this seat is still burning, the server waits for it to go.
2. It sends the settings: the map, whether collisions do damage, the seat, the game time, and the new name if it
   changed one.
3. The game loads and says it's ready.
4. The server sends the mission rules, the scores, every ship as it is now, the torpedoes in flight and the holes
   in the hulls.
5. It tells everyone that the newcomer is in.

When the player picks a ship, their game creates it and sends it to the server. The server accepts it only if it's a
ship in its data that players may fly, with the systems that ship has. Then it passes it on to the others.

A game whose ship has other figures than the server's data, for example a stronger hull changed after the file
check, is thrown out as soon as it reports its position.

## Leaving

The server removes a player who says goodbye, or who hasn't been heard from for 45 seconds. Their ship is lost,
torpedoes they've already fired fly on, and their score is kept in case they return.

## How this compares with the original

Parts of joining have been compared in paired games with the original server and are marked as matching, among
them the join settings, the names and numbers players are told, and the file check's questions. Other parts are still
being checked, and a few differ on purpose. The [checklist](../validation/CHECKLIST.md) shows each one.

## Next steps

- [Who decides what](who-decides-what.md)
- [How the file checks and the data work](file-checks-and-data.md)

*Applies to the main branch. There are no releases yet.*

<!-- to revisit when in main: no start without ship data or file list -->
