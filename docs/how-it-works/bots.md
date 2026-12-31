# What a captain is

A captain is a bot that fights on its own: the program `openbc-bot` joins a game like a player and decides what its
ship does. It isn't the starbase, and it isn't a person's game.

## Three kinds of ship

| | A player's game | A bot | The starbase |
|---|---|---|---|
| What it is | Bridge Commander 1.1 on someone's computer | A separate program, `openbc-bot` | Part of the server |
| Connects over the network | Yes | Yes | No |
| Takes a seat | Yes | Yes, one for each bot | No player's seat: the server's own |
| Flies | A person | The program | Nobody; it has no helm |
| Who decides what its hits do | The server | The server | The server |
| Needs a game installed | Yes | No | No |

The server treats a bot as a player. Bots send only messages a stock game would send.

## What a bot can do

One `openbc-bot` can run up to 16 bots. Without more options they wait. With `--behavior` they circle, ram, come to
you or attack, and any player can type `stop`, `circle`, `ram`, `come` or `attack` in the game's chat. With `--mind`
each bot becomes a captain: it picks a target, chooses how to fly at it, fires, and looks after its ship. The code
says this is modelled on how the game's own computer ships fight and on what a player can do.

A captain knows what a player's game would be told. It answers the file check from
`manifests/vanilla-1.1-answers.txt`, so it needs no game files. That is also a reminder that the file check can't stop
a program that reports the right fingerprints.

On Linux or macOS, after `make bot`:

```bash
./build/openbc-bot --join 127.0.0.1 --count 2 --mind 1
```

Bots also run against a game hosted by the original.

## Captains the server runs itself

With `--captains 3`, the server starts `openbc-bot` for you and keeps three captains in the game, so one person has
someone to fight. They take no player's seat, and the server list counts people only. Players and captains together are
at most 16, so lower `--max` or `--captains` if the server refuses to start.

- The `openbc-bot` program has to be in the same folder as `openbc-server`. A Windows build's download holds both; on
  Linux and macOS, `make bot` builds it into `build/`. Its log is `openbc-captains.log`.
- If it ends, the server starts it again after 5 seconds. After five ends in a row, each within 10 seconds, the server
  goes on without captains and says so in its log.
- Captains are called Captain Arden, Captain Brisco and so on, sixteen names in all.
- A captain flies another ship each life, from those the original's ship menu offers: never the freighter or the
  starbase. In Mission3 the first side flies the Federation's ships and the second all others, as that menu has it.
- In a team game, the captains divide evenly among themselves, four and four of eight, however the people stand: six
  people on one side and two on the other stay that uneven.
- With one map, no time or point limit ends the captains' round while no person is in. The first person to arrive
  gets a new round if it has a limit, unless they were in this one before.
- With a list of maps (`maps`) or with `--all-maps`, and `restart_after` above 0, the captains' rounds end and begin
  with nobody there: the map changes with each, and whoever arrives finds the round as it is and is told the time left.
  With a list, a server that starts begins on a map drawn from it, unless `system` is given.
- With `--all-maps`, where people warp between nine maps, the captains go where people are. A captain's next ship starts
  near one of them, in the place with the fewest captains for its people. A captain who has had no person around for 15
  to 45 seconds warps there like a player: never from inside a nebula, with a broken warp drive or cloaked, and not
  again for a minute. A quarter of the captains stay where everybody starts, so that who begins again finds somebody.
  On a server with one map at a time, no captain warps.

## The starbase

In the starbase mission the server puts a starbase on the map and flies it itself. It is nobody's player, its number
is 0, and it fires its phasers at attackers it can see. When it is destroyed, the round ends. Its explosion doesn't
damage nearby ships yet, which the original's does
([DAMAGE-06](../validation/pages/checks/DAMAGE-06.md)).

## Next steps

- [How computer captains make decisions](../papers/matches/captains.md)
- [Defending the station](../papers/matches/station.md)
- [Command-line options](../reference/command-line-options.md)

*Applies to the main branch. There are no releases yet.*
