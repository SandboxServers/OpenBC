# I can fly, but my friend can't see my ship

Your game shows your own ship before the server has accepted it. If the server refuses the ship, you stay connected
and can fly it on your screen, but nobody else has it.

## Check what's happening

1. Make sure you're both on the same server, in the same round, close together. Turn off cloaks, leave any nebula and
   wait until you've both chosen a ship.
2. Tell your friend which ship you chose. Ask them to target you, read back the class and watch you turn. Then swap.
3. If either ship is missing, tell the host the time, the game mode, the ship's class and whether either of you changed
   ships. If you use a mod, say which mod and version.

## For the host

Look in the server's window or log for the time your player chose the ship.

| You see | It means |
|---|---|
| `ship initialized:` with the class | The server accepted the ship. The problem is somewhere else. |
| `ship created with systems a ... has not, rejecting` | The player's version of that ship differs from the server's data. |
| `chose species ..., which the game lacks, rejecting` | The server's data doesn't have that ship. |
| `chose a ..., which no player flies, rejecting` | That ship is reserved for the server. |

A player who was refused during the file check never gets this far; see [Why was I refused?](why-was-i-refused.md).

## Fix it

- **The player's game has been changed:** join with an unchanged copy of the game. Keep one for that.
- **Everybody uses the same mod:** mods aren't supported yet. See [Compatibility](compatibility.md#mods).

Keep the file check on. Turning it off doesn't make the server accept the ship.

*Applies to the main branch. There are no releases yet.*
