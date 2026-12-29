# Choose a public or private server

By default your server is **public**: it announces itself to public master servers on the internet. To stay off those
lists, start it with `--no-master`.

| | Private, with `--no-master` | Public, the default |
|---|---|---|
| Found by a local network search | Yes | Yes |
| Joined by address | Yes | Yes |
| Announced to master servers | No | Yes |

The stock game hasn't been tried with the internet server list, so give your friends your address either way.

> [!IMPORTANT]
> Private means unlisted, not locked. Anyone who has your address can join. Set a
> [password](passwords-and-bans.md) to keep them out.

## Keep your server private

Put `--no-master` on the command that starts the server:

```bash
./build/openbc-server --no-master
```

On Windows, it's in your `start.bat`.

In `server.toml`, `enabled = false` under `[gamespy]` also keeps you off the lists, but it turns off the local network
search too.

## Make your server public

Remove `--no-master`, [open the port](router-ports-firewall.md) and start the server. To use master servers of your own,
see `--master` in [Command-line options](../reference/command-line-options.md).

## Check that it works

A public server logs `Registered with <master>` for each master server that answers. A private one logs none.

To leave the local network search alone as well, add `--no-lan`.

## Related

- [Privacy and telemetry](privacy-and-telemetry.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux.*

<!-- to revisit when in main: server.toml setting: unlisted but found at home -->
