# Compatibility

You can join an OpenBC server with an unchanged Bridge Commander 1.1; mods are experimental and nothing about them is
promised.

This page is about the server on the main branch, read at commit `3d4c0b7f` on 2026-12-29. There are no releases, so
another commit may behave differently. For the server's platforms and builds, see the
[version and platform matrix](../reference/compatibility.md).

## Game and computers

| Item | Status |
|---|---|
| Bridge Commander 1.1, unchanged | What the server is made and compared for. |
| Other game versions | Not tried ([JOIN-19](../validation/pages/checks/JOIN-19.md)). |
| Players per server | Up to eight. |
| Server on Windows or Linux | Built and run. The server needs no game installed. |
| Server on macOS | Built online. Nobody has run it by hand or joined it with a game. |

## Getting in is three steps

Each step can succeed while the next one fails.

| Step | What it shows | What it doesn't show |
|---|---|---|
| The file check passes | The files the server checks match. | That your ship will be accepted. |
| The server accepts your ship | The host's log says `ship initialized:`. | That another player sees it properly. |
| Another player targets your ship and watches it turn | You're flying together. | That every weapon and rule behaves as on the original. |

## Ways to find a server

| Way | Status |
|---|---|
| Local network search | Tried with the stock game ([HOST-03](../validation/pages/checks/HOST-03.md)). |
| Join by address | Tried with the stock game. |
| Internet server list | The server announces itself to master servers. Not tried with the stock game. |

## Game modes

| Mode | What has been compared with the original | Not yet |
|---|---|---|
| Deathmatch | Three players and a change of side behave alike ([MODE-02](../validation/pages/checks/MODE-02.md)). | A match played to a winner. |
| Team deathmatch | Two players match ([MODE-03](../validation/pages/checks/MODE-03.md)). | Three players, changing sides, a winner. |
| Faction deathmatch | Nothing: choosing sides hasn't been run ([MODE-04](../validation/pages/checks/MODE-04.md)). | All of it. |
| Defenders vs Attackers | The starbase stands, fires and dies as on the original ([MODE-06](../validation/pages/checks/MODE-06.md)). | A whole match by itself. |

The host picks the mode and one of the nine star systems. Not every system has been tried with every mode.

## The starbase and the end of a round

These are separate things, and they don't stand at the same point.

| What happens | State |
|---|---|
| The starbase is destroyed and the round ends | Matches the original in the runs made ([MODE-07](../validation/pages/checks/MODE-07.md)). Running out of time and near-simultaneous deaths aren't tried. |
| The starbase's explosion hurts ships nearby | No player sees it, on either server: the game ends and takes the ships away at that moment ([DAMAGE-06](../validation/pages/checks/DAMAGE-06.md)). |
| The next round starts clean | Restarts with a burning wreck behave alike. Held beams and torpedoes across a restart aren't tried ([END-11](../validation/pages/checks/END-11.md)). |

## Mods

Mods are experimental. A host can make the server's data and file list from a modded game
([which modded games can I host?](../modding/README.md)), and we have no record in the repository of a modded game on
the main branch. Read from the code, this is what the standard setup does:

| Your change | Result |
|---|---|
| You changed a script that the server checks: the game's two startup scripts, or the ship, main menu or multiplayer scripts | You're refused. |
| You removed a ship hardpoint file | You're refused. |
| You added extra files | You're let in. |
| You changed files the server doesn't check, such as other scripts | The file check lets you in. |
| Your ship's figures differ from the server's | You're removed when you fly, if the server's data has a check figure for that ship. |
| Your ship has a system the server's copy of that ship doesn't | The server refuses the ship. You stay connected, but nobody else sees you. |
| A mod sends messages of its own | The server doesn't pass on messages it doesn't know. |

A host can give the server its own manifest and ship data. That setup is experimental too, and game rules added by a
mod don't run on the server: special weapons do their plain damage, and no computer ships appear. A host who turns the file check off lets any files in, which doesn't make a mod work.

## How this is checked

[Validation](../validation/README.md) explains how we compare the server with the original.
[Where stock parity stands](../validation/STATUS.md) lists each check.

## Related

- [Join a server](join-a-server.md)
- [Differences from the original server](differences-from-the-original.md)
- [Is this expected in multiplayer?](unusual-behaviour.md)

*Applies to the main branch. There are no releases yet.*
