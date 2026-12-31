# Troubleshooting

Find the last step that worked, and start at the next one. The server's own message usually says what's wrong, so read
its window or [log](read-the-log.md) first.

| Last thing that worked | Go to |
|---|---|
| Nothing: the server doesn't start | [The server doesn't start](#the-server-doesnt-start) |
| It starts, but the first lines look wrong | [Checksum validation is off](#checksum-validation-is-off) |
| It runs, but a friend's search or join finds nothing | [My server isn't in the list](#my-server-isnt-in-the-list), [A friend gets no answer](#a-friend-gets-no-answer) |
| Your friend reaches it and is refused | [A friend is refused](#a-friend-is-refused) |
| Your friend is in, but a ship is missing | [A friend can't see my ship](#a-friend-cant-see-my-ship) |
| Someone joins a running game and sees no ships | [A player sees an empty game](#a-player-sees-an-empty-game) |
| You can all see each other, but it isn't smooth | [The game stutters](#the-game-stutters) |
| It ran, and then it was gone | [The server stopped by itself](#the-server-stopped-by-itself) |

For one test of each step, see [Locate a failed join](connectivity.md).

## The server doesn't start

### The server window closes at once

The server stopped with a message you couldn't read. Start it with `start.bat` from the
[quickstart](quickstart-windows.md#steps): its `pause` line keeps the window open.

### Failed to bind port

```text
[ERROR] [init] Failed to bind port 22101
```

Something already uses the port, most often another copy of the server. Close that one, or look for the service you set
up. To run a second server on purpose, see [instances](instances.md).

### Another message

| Message | Fix |
|---|---|
| `unknown option ...` or `... wants a value` | Correct the command line. |
| `... is given twice, with two values` | Keep one of the two. |
| `openbc-server: not starting.` | [It found no ship data or no manifest](#checksum-validation-is-off), or it can't play the mission it names. |
| `not starting with server.toml as it is` | Fix what the line above it names. |
| `there is no file ...` | Correct the path after `--config`. |
| `manifests in manifests/: choose one` | Keep one file there, or name one with `--manifest`. |
| `Several sets of ship data in data/` | Keep one, or name one with `--data`. |
| `Cannot read the ban list` | Correct the path after `--banlist`. |

## Checksum validation is off

`off (--no-checksum)` means you asked for it, and players with any files get in. Take `--no-checksum` off.

Without a manifest or ship data the server doesn't start at all. It prints `openbc-server: not starting.` and where it
looked. Start it from the server folder, and check any `manifest` or `registry` line in `server.toml`.

## My server isn't in the list

- **You started it with `--no-master`, or `server.toml` says `public = false`:** that's expected on the internet list. Friends search the local network or join
  by address.
- **The local network search finds nothing:** you must be on the same network. Check the
  [firewall](router-ports-firewall.md#let-the-server-through-your-firewall), and that the game port is between 22101 and
  22201. With port 22101, players can also join by address.
- **It should be on the internet list:** look for `Registered with` in the log. That shows a master server answered, not
  that a list shows you. The stock game hasn't been tried with that list, so join by address.

## A friend gets no answer

1. Is the server running, and did your friend type the right address? Local and public addresses differ.
2. Does the log show `Turning a connect away` or `Server full, refusing` when your friend tries? Then the request
   arrives and the server refuses it: see [A friend is refused](#a-friend-is-refused).
3. Does it show `Player connected from`? Then read the lines after it.
4. None of these? The request most likely isn't arriving: check the
   [firewall and router](router-ports-firewall.md). Someone who has just left is also ignored for a moment, without a
   line, so have your friend try once more.

## A friend is refused

| The server logs | Why | Fix |
|---|---|---|
| `Turning a connect away, reason 2` | Wrong password. | Check the [password](passwords-and-bans.md#set-a-password): 15 characters or fewer. One on the command line wins over the file. |
| `Turning a connect away, reason 5` | Their address is banned. | Remove the line from `banlist.txt`. |
| `Server full, refusing` | No free seat. | Raise `max_players` in `server.toml`. The default 9 gives room for eight players; 17 gives 16, the most there is. |
| `refused: wrong file <name>` | A file in your friend's game differs from the stock game, usually because of a mod. | Your friend needs an unchanged copy. |
| `refused: not version` | Another version of the game. | Your friend needs version 1.1. |

Players find their side of this in [Why was I refused?](../play/why-was-i-refused.md).

## A friend can't see my ship

Look for `ship initialized:` or `rejecting` at the time they chose a ship. See
[My friend can't see my ship](../play/friend-cant-see-my-ship.md), which has a part for the host.

## A player sees an empty game

Check that each ship they miss has a `ship initialized:` line, and that the player isn't still waiting
(`waits for the next round`). A line `ship message of ... bytes is not kept` means that ship isn't shown to players who
join later. A new round sets everything up again. If it happens again, [report it](report-a-bug.md).

## The game stutters

Start with `--tick-report` and look at the server's lines; see [Sizing and performance](sizing-and-performance.md#measure-your-own).
`Long tick` means the server fell behind. If only one player stutters, look at their PC and line.

If a player's game stops at each new ship, longer every time, it is a
[fault in the game's combat music](../play/unusual-behaviour.md#the-game-that-stands-still). The server prevents it by
default. Check that you didn't start it with `--no-fresh-music` or set `fresh_music = false`. It has been shown in
Mission1 to Mission3, not yet in Mission5.

## A player's game closes after a long battle

It happens without an error, usually after a few thousand torpedoes and pulse shots have flown. It's
[a fault of the original game](../play/unusual-behaviour.md#the-game-that-closes-in-a-long-battle). Ask players to
restart their games between long matches. You can also start the server with `--named-shots-after <n>`, which trades
some sounds for putting the crash off. It isn't a cure; [what a player still hears, and how much later the crash
came](../play/unusual-behaviour.md#the-game-that-closes-in-a-long-battle) is measured there. Eight measured games died after 3,800 to
5,100 shots, so a number such as 2000 starts well before that.

## Players see no countdown after you added maps

That's intended. With `--maps` and a time limit, the stock game can't be sent the time without its clock running ever
faster, so the server says the time left in chat. Start the server with `--clock-fix` and players who accept
[the file](../play/long-battles-file.md#the-round-clock-part) see the countdown.

## The server stopped by itself

A server that was stopped on purpose ends its log with `Server stopped.`. If that line is missing, it ended some other
way: a crash, the PC sleeping or restarting, or a window closed by force. Keep that log before you start again, note the
time, and [report it](report-a-bug.md).

## Still stuck

[Collect an incident report](incident.md) and [report a bug](report-a-bug.md).

*Applies to the main branch (there are no releases yet), on Windows and Linux.*
