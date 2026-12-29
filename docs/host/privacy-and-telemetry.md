# Privacy and telemetry

Telemetry is off. But by default the server does announce itself on the internet, and its log holds what players typed.
As the host, you look after that.

## What leaves your PC

| What | When | Turn it off with |
|---|---|---|
| An announcement to public master servers, which see your address | By default | `--no-master` |
| Answers to anyone who asks about the server: its name, game settings and player names | While it runs | Can't be turned off. `--no-lan` closes only the local network search port. |
| The game itself, to your players | While they play | |
| Name lookups for master servers and for host names in the ban list | When used | `--no-master`; list addresses instead of names |
| Telemetry | Only if you name a place to send it | It's off |

## What stays on your PC

- **The log** holds players' addresses and names, and their chat. `--no-log-file` stops the file.
- **A recording** made with `--record` holds what players sent, chat included.
- **Telemetry to a file**, if you turn it on. Names, addresses and message contents are replaced by codes unless you
  also choose `--telemetry-personal`. See [Telemetry](../telemetry/README.md).

Tell your players what you keep, and remove addresses, names and chat before you share a log.

## Related

- [Public or private](public-or-private.md)
- [Read the log](read-the-log.md)

*Applies to the main branch (there are no releases yet), on Windows and Linux.*

<!-- to revisit when in main: server.toml setting: unlisted but found at home -->
