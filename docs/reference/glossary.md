# Glossary

Words used in the OpenBC documentation, with one meaning each.

| Term | Meaning |
|---|---|
| Actor | Whoever does something in the game: a player, or a ship the server flies. Example: the actor of a kill. |
| Ban list | A file of addresses and host names that may not join. |
| Bot | A computer-flown player run by `openbc-bot`. |
| Class | The kind of ship, such as `Galaxy`. See [the ship list](ship-data.md#ships). |
| Console | The window you type [commands](console-commands.md) in when the server runs with `--console`. |
| Frag limit | The point or kill total that ends a round. |
| Game mode | The rules of a match, such as Deathmatch. |
| Hardpoint file | A game script that describes one ship's systems and weapons. |
| Host | The person who runs a server, as in: the host sets the password. |
| Lab | The setup that compares OpenBC with the original server. |
| Local search | Finding games on your own network. The original game asks UDP ports 22101 to 22201; the server also answers on 6500. |
| Manifest | The fingerprints of the game files a player must have. |
| Master server | A public list of running games. |
| Module | A library the server loads to add behavior. |
| Object | A ship or torpedo in the game, each with a number of its own. Example: the message that creates a ship carries its object number. |
| Observer | A player who isn't the one acting. Example: your friend watching your ship turn. |
| Opcode | The number that says what kind of message follows. |
| Original server | The game's own server. Example: a comparison runs the same scene on it and on OpenBC. |
| Parity | How closely OpenBC behaves like the original server. |
| Player | A person in a game. |
| Player number | The number a connection gets in the messages, used for scores. Not the same as the seat. |
| Protocol | The rules for the messages between a game and a server. |
| Round | One match, from start to the announced end. |
| Seat | One of the server's places for a player. Example: `max_players = 9` gives nine seats, one the server's own. |
| Server | `openbc-server`. |
| Ship data | The JSON files that describe ships, projectiles and maps. |
| Shot | One phaser, torpedo or pulse firing. Example: a torpedo shot can hit after its owner has left. |
| Species | The number the game uses for a ship class. A `Galaxy` is species 3. |
| State update | The message that says where a ship is and how it's doing. |
| Stock game | An unchanged Bridge Commander 1.1. |
| Stock profile | The ship data and manifest for the unchanged game, `vanilla-1.1`. There's no profile setting; see [Profile metadata](profile-format.md). |
| Telemetry | A detailed record of what the server does, off until you turn it on. |
| Tick | One step of the server's loop, about 30 a second. |
| Wreck | A destroyed ship while it still shows. |

*Applies to the main branch. There are no releases yet.*
