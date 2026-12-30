# Choose a public or private server

Being listed and being locked are two separate choices. By default your server is **listed**: it announces itself to
public master servers on the internet. To stay off those lists, start it with `--no-master`, or set `public = false`
under `[gamespy]` in `server.toml`. To keep people out, set a
[password](passwords-and-bans.md).

| | No password | Password |
|---|---|---|
| **Listed** (the default) | Anyone who sees the list can join. | Seen by anyone, joined by those with the password. |
| **Unlisted** (`--no-master`) | Anyone who has your address can join. | Needs both the address and the password. |

## Who can find the server

| You start with | Announced to master servers | Port 6500 open | The game's LAN search finds it | Join by address |
|---|---|---|---|---|
| nothing extra | Yes | Yes | Yes | Yes |
| `--no-master` | No | Yes | Yes | Yes |
| `--no-lan` | Yes | No | Yes | Yes |
| both | No | No | Yes | Yes |

This assumes the game port is 22101 and your settings don't say otherwise. "Join by address" also needs the packets to
get through your [firewall and router](router-ports-firewall.md).

**`--no-lan` doesn't hide the server at home.** The game's LAN search asks on ports 22101 to 22201 (read from the
original's code), and the server answers on its game port. We've tested that our server answers such a search with
`--no-lan`; we haven't tried it with a game.

In `server.toml`, under `[gamespy]`, `public = false` does what `--no-master` does, `lan_discovery = false` does what
`--no-lan` does, and `enabled = false` does both. A `--master` on the command line switches the announcements on again.

The stock game hasn't been tried with the internet server list, so give your friends your address either way.

## Keep your server unlisted

Put `--no-master` on the command that starts the server:

```bash
./build/openbc-server --no-master
```

On Windows, it's in your `start.bat`. Or keep it in `server.toml`:

```toml
[gamespy]
public = false
```

## List your server

Remove `--no-master` and any `public = false`, [open the port](router-ports-firewall.md) and start the server. To use master servers of your own,
see `--master` in [Command-line options](../reference/command-line-options.md).

## Check that it works

An unlisted server logs no `Registered with` line and prints no `Master servers:` line.

A listed server logs `Registered with <master>` when a master server answers it. That isn't proof that a player's list
shows you: only looking you up in a list, from a game, would show that.

## Related

- [Privacy and telemetry](privacy-and-telemetry.md)
- [Locate a failed join](connectivity.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux.*
