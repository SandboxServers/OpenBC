# I can fly, but my friend can't see my ship

Your game shows your own ship before the server has accepted it, so you can fly a ship that nobody else has.

## Check what's happening

1. Make sure you're both on the same server, in the same round, close together. Turn off cloaks, leave any nebula and
   wait until you've both chosen a ship.
2. Tell your friend which ship you chose. Ask them to target you, read back the class and watch you turn. Then swap.
3. If either ship is missing, tell the host the time, the game mode, the ship's class and whether either of you changed
   ships. If you use a mod, say which mod and version.

## For the host

Look in the server's window or log for the time your player chose the ship. To copy the lines, search the log for
`rejecting` or `ship initialized:`.

| You see | It means | Do this |
|---|---|---|
| `ship initialized:` with the class | The server accepted the ship. | Go to [The ship was accepted](#the-ship-was-accepted). |
| `has not, rejecting` | The player's version of that ship differs from the server's data. | See [Fix it](#fix-it). |
| `which the game lacks, rejecting` | The server's data doesn't have that ship. | See [Fix it](#fix-it). |
| `which no player flies, rejecting` | That ship is reserved for the server. | Choose another ship. |
| `with changed figures` | The player's ship has other shield, engine or power figures, and the server removed the player. | See [Fix it](#fix-it). |
| None of these | The server has seen no new ship from that player. | Check that you're on the same server. |

A player who was refused during the file check never gets this far; see [Why was I refused?](why-was-i-refused.md).

## The ship was accepted

- **It happened right after someone left or a ship was lost:** a game that still holds the old wreck can miss the new
  ship. The original has this fault. OpenBC removes the old wreck before the new player gets a ship, also when every
  seat is taken, so [report it](../host/report-a-bug.md) if you see it. A new round clears it.
- **The host runs with `--keep-wrecks`:** this brings that fault back.
- **Anything else:** [report it](../host/report-a-bug.md) with both players' times and the log.

## Fix it

- **The player's game has been changed:** join with an unchanged copy of the game. Keep one for that.
- **Everybody uses the same mod:** mods are experimental. See [Compatibility](compatibility.md#mods).

Keep the file check on. Turning it off doesn't make the server accept the ship.

*Applies to the main branch. There are no releases yet.*
