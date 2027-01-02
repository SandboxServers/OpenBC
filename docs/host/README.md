# Host a game

You can run a Bridge Commander multiplayer server on a Windows or Linux PC, without the game installed on it. Pick the
machine that will run the server:

- **[Host on Windows](quickstart-windows.md)**
- **[Host on Linux](quickstart-linux.md)**

Your friends need no setup. Send them [Join a server](../play/join-a-server.md).

## Invite

| You want to | Read |
|---|---|
| send a friend what they need | [Send a friend an invitation](../start/invite.md) |
| let friends on the internet in | [Router, ports and firewall](router-ports-firewall.md) |
| decide who can find your server | [Public or private](public-or-private.md) |
| keep people out | [Passwords and bans](passwords-and-bans.md) |

## Operate

| You want to | Read |
|---|---|
| change the name, game mode or limits | [Configure your server](configure.md) |
| plan an evening with more players | [Run a community game night](match-night.md) |
| have it start with a Linux PC | [Run the server as a service](run-as-a-service.md) |
| run it in containers, with Docker | [In containers](#in-containers-with-docker) |
| have it start when you sign in to Windows | [Start on Windows sign-in](windows-sign-in.md) |
| run two servers on one PC | [Run independent servers on one machine](instances.md) |
| run the BC Remastered mod, and tell players to [play it in full screen](../modding/remastered.md#ai-deathmatch) | [BC Remastered](../modding/remastered.md) |
| try a campaign mission | [Campaign missions](campaign.md) (experimental) |
| understand what the server tells you | [Read the log](read-the-log.md) |
| know which faults of the game the server can't mend | [Known limitations and faults of the original game](../play/original-game-faults.md) |
| know what PC and line you need | [Sizing and performance](sizing-and-performance.md) |
| know what's stored and sent | [Privacy and telemetry](privacy-and-telemetry.md) |

## Recover

| You want to | Read |
|---|---|
| fix something | [Troubleshooting](troubleshooting.md) |
| find where a join fails | [Locate a failed join](connectivity.md) |
| keep what you have safe | [Back up your server](back-up.md) |
| get a newer version, or go back | [Upgrade and roll back](upgrade-and-roll-back.md) |
| practise going back before you need to | [Rehearse recovery](restore-drill.md) |
| collect what happened, without giving away too much | [Collect an incident report](incident.md) |
| tell us about a fault | [Report a bug](report-a-bug.md) |

To build the program yourself, or to try macOS, see [Build from source](build-from-source.md).

## In containers, with Docker

Docker runs each game server in a sealed box of its own on a Linux computer. The server keeps running by itself and is
started again if it stops answering. It runs with few rights, apart from your other programs.

1. Install Docker with its Compose plugin, and get a copy of OpenBC.
2. Until you change it, only that computer itself can reach the servers. Before others can, give the servers your own
   names in `compose.yaml` and set `OPENBC_BIND=<the computer's address>` in the file
   `deploy/dedicated-server/.env`. For the public server
   lists, also set `OPENBC_PUBLIC=yes` there.
3. Make the secrets as the folder's README shows, then, in `deploy/dedicated-server`, run `sh build.sh main` and
   `sh update.sh <tag>` with the name that `build.sh` printed. Forward each server's UDP port on your router.

These containers haven't yet been tried with a stock game. Everything else about them is in the folder's
[README](../../deploy/dedicated-server/README.md).

*Applies to the main branch (there are no releases yet), on Windows and Linux.*
