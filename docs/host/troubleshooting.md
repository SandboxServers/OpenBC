# Troubleshooting

Find what you see. The server's own message usually says what's wrong, so read its window or
[log](read-the-log.md) first.

## The server window closes at once

The server stopped with a message you couldn't read. Start it with `start.bat` from the
[quickstart](quickstart-windows.md#steps): its `pause` line keeps the window open.

## Failed to bind port

```text
[ERROR] [init] Failed to bind port 22101
```

Something already uses the port, most often another copy of the server. Close that one, or look for the service you set
up. To run a second server on purpose, give it another port with `-p`, and add `--no-lan`.

## The server doesn't start, for another reason

| Message | Fix |
|---|---|
| `unknown option ...` or `... wants a value` | Correct the command line. |
| `not starting with server.toml as it is` | Fix what the line above it names. |
| `manifests in manifests/: choose one` | Keep one file there, or name one with `--manifest`. |
| `Several sets of ship data in data/` | Keep one, or name one with `--data`. |
| `Cannot read the ban list` | Correct the path after `--banlist`. |

## Checksum validation is off

The server didn't find `manifests`. Start it from the server folder. While it's off, players with any files get in.

## A friend is told the password is wrong

Check the [password](passwords-and-bans.md#set-a-password) in `server.toml`, and that it's 15 characters or fewer. A
password on the command line wins over the file.

## A friend is refused because of a file

The message names a file or folder in your friend's game that differs from the stock game, usually because of a mod.
The log shows `refused: wrong file`. Your friend needs an unchanged copy. See
[Why was I refused?](../play/why-was-i-refused.md).

## My server isn't in the list

- **You started it with `--no-master`:** that's expected. Friends search the local network or join by address.
- **The local network search finds nothing:** you must be on the same network. Check the
  [firewall](router-ports-firewall.md#let-the-server-through-your-firewall), and that you didn't use `--no-lan` or turn
  `[gamespy]` off. A line `Could not bind LAN query port 6500` means another program uses it. Join by address.
- **It should be on the internet list:** look for `Registered with` in the log. The stock game hasn't been tried with
  that list, so join by address.

## A friend gets no answer

1. Is the server running, and did your friend type the right address? Local and public addresses differ.
2. Does the log show `Player connected from` when your friend tries? If not, the request never arrives: check the
   [firewall and router](router-ports-firewall.md).
3. If it does, read the lines after it.

## The server is full

The log shows `Server full`. Raise `max_players` in `server.toml`. Nine gives room for eight players, the most there is.

## A friend can't see my ship

See [My friend can't see my ship](../play/friend-cant-see-my-ship.md). It has a part for the host.

## The game stutters

Look for `Long tick` in the log, and see [Sizing and performance](sizing-and-performance.md).

## Still stuck

[Report a bug](report-a-bug.md).

*Applies to the main branch (there are no releases yet), on Windows and Linux.*

<!-- to revisit when in main: server.toml setting: unlisted but found at home -->
