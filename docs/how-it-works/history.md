# Where OpenBC came from

OpenBC began in February 2026 as a new server for Bridge Commander multiplayer, written so that unchanged games can
join it. This page follows the repository's history.

![February 2026 to December 2026.](images/history.drawio.svg)

## February 2026: a first server

The repository started with design documents. Within about ten days it had the file fingerprint tool, the protocol
code, a server that let players in and passed their messages on, and a first combat simulation.

In those weeks the documents were written from observed behaviour only, and material that didn't come from
observation was removed. That rule has since been dropped. Today the rebuilt source of the original is read to learn
how it behaves. It isn't run, and no code is copied from it.

Late in February came Linux and macOS support, automatic builds, and the groundwork for loadable modules.

## May 2026: corrections

A closer analysis of what goes over the network led to a round of fixes, among them to subsystem health, repair
messages and kill credit.

## December 2026: matching the original

The work turned from "players can connect" to "the game plays the same":

- Combat, movement and rounds were reworked against the original.
- Bots and a lab that flies the same scripted games on both servers were added.
- A [validation campaign](../validation/README.md) began to record each behaviour and its evidence.
- The server got its first ship of its own, the starbase.
- Lab flights spread to more than one PC, and telemetry and a status page for the project followed.

## What's planned

A game client of our own, mod support and ships that the server flies and players command are plans. None of them is
ready to use. There are no releases yet.

## Next steps

- [How openbc-server is put together](architecture.md)

*Applies to the main branch.*
