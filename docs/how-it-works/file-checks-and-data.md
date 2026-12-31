# How the server checks files and knows the ships

openbc-server needs no game files. It checks players' files against a list of fingerprints, and it gets ships and maps
from data files that come with OpenBC. These are two separate things, and a player can pass the first and still fail
the second.

![Your game's file fingerprints meet the manifest in the file check, which admits you. Then your ship meets the ship data in the ship check; an accepted ship is passed on, and a friend seeing it turn is the proof. The tools that make both files are optional.](images/file-checks.drawio.svg)

Read it from the top: passing the first check gets you in, passing the second gets your ship seen. You don't need the
tools to host: OpenBC comes with the manifest and data files.

| Artifact | Used by | Decides |
|---|---|---|
| The manifest | The file check, when a player joins | Whether the player gets in |
| The ship data | The ship check and the simulation, when a player flies | Whether others see the ship, and what happens to it |

## The manifest

A manifest lists, for each file a player must have, its name, a fingerprint of the name and a fingerprint of the
contents. It holds no file contents. The one for Bridge Commander 1.1 is in `manifests/`.

When someone joins, the server asks for the fingerprints of:

- the two startup scripts
- the ship scripts
- the main menu scripts
- the multiplayer scripts

A missing or changed file means the player is refused and told which file. Extra files are allowed.

The server differs from the original here on purpose. A player who lacks a ship's settings file is refused, so that
nobody can delete it and supply their own unseen. A player with a changed multiplayer script is refused too: the
original offers them its own copy, and the server has no game files to offer.

The check stops mistakes and simple changes. It can't stop a game that reports false fingerprints.

The server uses the manifest it finds in `manifests/`, or the one you name with `--manifest`. If there are several,
you have to name one. `--no-checksum` lets every game in. Without that option, a server that finds no manifest or no
ship data doesn't start.

> [!IMPORTANT]
> A manifest made by an older `openbc-hash` lacks the multiplayer scripts, and the server then doesn't check them. It
> warns at start; make the manifest again.

## Ship, projectile and map data

`data/vanilla-1.1/` holds JSON files:

| Folder | Contents |
|---|---|
| `ships/` | For each ship: hull, shields, speed, weapons, systems, power and the shape of its hull |
| `projectiles/` | Torpedoes and pulse shots: speed, damage, guidance |
| `maps/` | Planets, suns, asteroids and nebulae, and ships that belong to no player |
| `gamemodes/` | The missions of a data set: teams, a starbase, the server list name |

Scripts in `tools/` read most figures from an installed game's scripts. Some figures aren't in any script, such as a
ship's size and hull shape, so they were measured on the running original.

The rules of play, such as damage and scoring, are in the server's C code, not in these files. Changing a ship's
figures changes what the server does, but players whose games hold other figures for that ship are thrown out.

Use `--data <folder>` to name another data folder. `tools/mod_data.py` makes one from a modded game
([experimental](../modding/README.md)). The `mod_packs` setting is read but does nothing yet.

## Passed the check, still invisible

A player can pass the file check, pick a ship, see it on their own screen and be invisible to everyone else. The
server refuses a ship that isn't in its data, may not be flown, or has other systems than the data lists. The file
check can't see this, because it compares files and this compares the ship the game sends.
[What happens when a player joins](a-player-joins.md#your-ship-on-your-screen-and-on-theirs) has the cases, and
[I can fly, but my friend can't see my ship](../play/friend-cant-see-my-ship.md) has the fix and the two-person test.

## Next steps

- [What happens when a player joins](a-player-joins.md)
- [The file challenge and its limits](../papers/session/files.md), the technical paper

*Applies to the main branch. There are no releases yet.*
