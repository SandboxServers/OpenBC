# How the server checks files and knows the ships

openbc-server needs no game files. It checks players' files against a list of fingerprints, and it gets ships and
maps from data files that come with OpenBC.

![Tools make a manifest and data files from an installed game; the server compares a joining player's fingerprints with the manifest.](images/file-checks.drawio.svg)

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
you have to name one. `--no-checksum` lets every game in.

> [!IMPORTANT]
> The `openbc-hash` tool can make a manifest, but it doesn't yet include the multiplayer scripts. With a manifest
> made that way, the server doesn't check them.

## Ship, projectile and map data

`data/vanilla-1.1/` holds JSON files:

| Folder | Contents |
|---|---|
| `ships/` | For each ship: hull, shields, speed, weapons, systems, power and the shape of its hull |
| `projectiles/` | Torpedoes and pulse shots: speed, damage, guidance |
| `maps/` | Planets, suns, asteroids and nebulae |
| `gamemodes/` | The missions; the server reads from them which are played in teams |

Scripts in `tools/` read most figures from an installed game's scripts. Some figures aren't in any script, such as a
ship's size and hull shape, so they were measured on the running original.

The rules of play, such as damage and scoring, are in the server's C code, not in these files. Changing a ship's
figures changes what the server does, but players whose games hold other figures for that ship are thrown out.

Use `--data <folder>` to name another data folder. Support for mods is planned: the `mod_packs` setting is read but
does nothing yet.

## Next steps

- [What happens when a player joins](a-player-joins.md)

*Applies to the main branch. There are no releases yet.*

<!-- to revisit when in main: no start without ship data or file list -->
