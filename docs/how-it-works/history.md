# Where OpenBC came from

OpenBC began in February 2026 as a new server for Bridge Commander multiplayer, written so that unchanged games can
join it. This page follows the repository's history.

| Date | What happened | Record |
|---|---|---|
| 7 February 2026 | The repository started, with design documents. | commit `45655196` |
| 16 February 2026 | The fingerprint tool, the protocol code, a server that let players in and passed their messages on, and combat tests. | commits `fa43daa7`, `b075a54a`, `2e1fc16b` |
| 17 February 2026 | Documents were rewritten from observed behaviour only. That rule has since been dropped: today the rebuilt source of the original is read to learn how it behaves. It isn't run, and no code is copied from it. | commit `d77afc9f` |
| 21 February 2026 | Linux and macOS support. | commit `970b458e` |
| 23 and 24 February 2026 | Automatic builds, and groundwork for loadable modules. | commits `3f20cfb7`, `e5b2a572` |
| 29 May 2026 | A closer look at what goes over the network led to fixes to subsystem health, repair messages and kill credit. | commit `e1ffa6f3` |
| 27 December 2026 | The work turned from "players can connect" to "the game plays the same": combat, movement and rounds were reworked against the original, with bots and a lab that flies scripted games on both servers. | commit `c483f140` |
| 27 December 2026 | A [validation campaign](../validation/README.md) began to record each behaviour and its evidence. The server got its first ship of its own, the starbase. | commits `22069b32`, `388424af` |
| 28 December 2026 | Lab flights spread to more than one PC, and telemetry and a status page for the project followed. | commits `20c380d6`, `f682e869`, `a884cecc` |

## What's planned

A game client of our own, mod support and ships that the server flies and players command are plans. None of them is
ready to use. There are no releases yet.

## Next steps

- [How openbc-server is put together](architecture.md)

*Applies to the main branch.*
