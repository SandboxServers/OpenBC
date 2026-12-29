# Compatibility

What you can join with and play, and how far each part has been checked.

## Game and computers

| Item | Status |
|---|---|
| Bridge Commander 1.1, unchanged | Supported. |
| Other game versions | Not tried. |
| Players per server | Up to eight. |
| Server on Windows or Linux | Supported. The server needs no game installed. |
| Server on macOS | Builds, but nobody has run it by hand. |

## Ways to find a server

| Way | Status |
|---|---|
| Local network search | Tried with the stock game. |
| Join by address | Tried with the stock game. |
| Internet server list | The server announces itself to master servers. Not tried with the stock game. |

## Game modes

| Mode | Status |
|---|---|
| Deathmatch | Works. Still being compared with the original, including a match played to a winner. |
| Team deathmatch | Matches the original with two players. More players, changing sides and a winner are still to be tried. |
| Faction deathmatch (Federation against the others) | Choosing sides hasn't been tried. |
| Starbase defense | Works in the situations tried. A whole match hasn't been played through. |

The host picks the mode and one of the nine star systems. Not every system has been tried with every mode.

## Mods

Playing with mods hasn't been tested. With the standard setup, this is what happens:

| Your change | Result |
|---|---|
| You changed a script that the server checks: the game's two startup scripts, or the ship, main menu or multiplayer scripts | You're refused. |
| You removed a ship hardpoint file | You're refused. |
| You added extra files | You're let in. |
| You changed files the server doesn't check, such as other scripts | The file check lets you in. |
| Your ship's figures differ from the server's | You're removed when you fly. |
| Your ship has a system the server's copy of that ship doesn't | The server refuses the ship. You stay connected and can still see it, but nobody else does. |
| A mod sends messages of its own | The server doesn't pass on messages it doesn't know. |

A host can give the server its own file fingerprints and ship data for a mod. That setup isn't tested either, and
game rules added by a mod don't run on the server.

A host can also turn the file check off, or run the server without fingerprints. The server then accepts any files.

## How this is checked

[Validation](../validation/README.md) explains how we compare the server with the original.
[Where stock parity stands](../validation/STATUS.md) lists each check.

## Related

- [Join a server](join-a-server.md)
- [Differences from the original server](differences-from-the-original.md)

*Applies to the main branch. There are no releases yet.*
