# Privacy and telemetry

Telemetry is off. But by default the server announces itself on the internet, and its log holds players' addresses,
names and chat. As the host, you look after that.

## What leaves your PC

| What | When | Turn it off with |
|---|---|---|
| An announcement to public master servers, which see your address | By default | `--no-master`, or `public = false` in `server.toml` |
| Answers to anyone who asks about the server: its name, game settings and player names | While it runs | Can't be turned off. `--no-lan` closes only port 6500; the game port still answers. |
| The game itself, to your players | While they play | |
| Other players' addresses, to your players | Never: the server tells each player under a [made-up address](../play/differences-from-the-original.md#on-purpose) | |
| Name lookups for master servers, and for host names in the ban list | When used | `--no-master`; list addresses instead of names |
| Telemetry | Only if you name a place to send it | It's off |

## Where things are kept

| Place | What's in it | On by default | Change it with |
|---|---|---|---|
| The server's window or terminal | Every log line: addresses, names, chat | Yes | `-q` stops the log lines; the first lines still print |
| The log file | The same lines | Yes, a new file each start | `--no-log-file` |
| A service's journal (Linux) | What the terminal would show, with the date and your PC's name | Only as a service | [Run the server as a service](run-as-a-service.md) |
| A recording | What players sent, chat included | No | `--record` |
| A track file | Ships' positions and health, with player names | No | `--track` |
| Telemetry | Events. Names, addresses and message contents are replaced by codes, unless you also choose `--telemetry-personal`. | No | [Telemetry](../telemetry/README.md) |

To check what your settings keep: start the server, join once, stop it, and look in the folder you started it from. With
`--no-log-file`, no `openbc-<date>-<time>.log` appears.

## Share only what's needed

For most faults, a few lines are enough. Replace addresses and names with stand-ins:

```text
[00:00:01.153] [INFO ] [net] Player connected from <address> -> slot 1 (1/8), connect key 24848561
[00:00:01.163] [INFO ] [net] slot=1 player name: <player A>
[00:00:02.731] [INFO ] [game] slot=1 ship initialized: Galaxy (species=3, hull=15000, repair_obj=0x4000001F)
```

Names also appear inside other lines, such as chat, combat and `kicked` lines, so read the copy through. See
[Collect a privacy-conscious incident report](incident.md). Don't share recordings, track files or `server.toml` as they
are.

Tell your players what you keep.

## Related

- [Public or private](public-or-private.md)
- [Read the log](read-the-log.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux.*
