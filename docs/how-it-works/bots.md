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

One `openbc-bot` can run up to eight bots. Without more options they wait. With `--behavior` they circle, ram, come to
you or attack, and any player can type `stop`, `circle`, `ram`, `come` or `attack` in the game's chat. With `--mind`
each bot becomes a captain: it picks a target, chooses how to fly at it, fires, and looks after its ship. The code
says this is modelled on how the game's own computer ships fight and on what a player can do.

A captain knows what a player's game would be told. It answers the file check from
`manifests/vanilla-1.1-answers.txt`, so it needs no game files. That is also a reminder that the file check can't stop
a program that reports the right fingerprints.

```bash
openbc-bot --join 127.0.0.1 --count 2 --mind 1
```

Bots also run against a game hosted by the original.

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
