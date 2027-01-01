# How computer captains make decisions

A captain is `openbc-bot` flying by itself. It joins like a player and only sends messages a stock game could send.

In short for players: captains pick weak and near targets, fly attack runs and sweeps, and sometimes break off, cloak
or ram.

**Scope:** `openbc-bot --mind`, main branch, read at commit `3d4c0b7f`. Numbers and order checked against ed287389; what
has changed since was read at `7fba138b`. The decisions are made in `openbc-bot`, not in the server, also when the
server [runs captains itself](../../how-it-works/bots.md#captains-the-server-runs-itself). Besides the
[starbase](station.md), the ships the server flies itself are the stations of `--stations` and what a modded map or
mission script calls for.

## State and control

Each captain has its own random number state (from `--mind SEED`), a temper from careful to reckless, one of two flying
styles, a target and a current move ([`bot_mind.h`](../../../src/bot/bot_mind.h)). The server treats it as any player
and decides damage and score.

## The loop

The program steps about every 10 ms. Each step
[`bot_mind_tick`](../../../src/bot/bot_mind.c):

1. identifies ships within half its sensor range, the distance bent by any nebula;
2. picks a target;
3. plans a move and sets the cloak;
4. flies;
5. now and then does "one thing of choice", on average every 12 seconds;
6. fires.

## Targeting

For each enemy it can see it computes, and takes the lowest:

`(distance + 120) × (0.05 + hull³) × (0.2 + shields²)`

with hull and shields from 0 to 1, times 1.35 for each other ship within 57 units (10 km) of it. Example (derived, ships
alone): a whole ship at 40 units scores about 202. A ship at half hull
and half shields at 100 units scores about 17, so the captain goes for the hurt one. One time in four it takes any
visible enemy instead. It keeps a target for 20 to 40 seconds. With `--finish` it stays until the target is down,
unless that one has long been out of reach or a nearly destroyed ship is close.

## Moves and aim

| Move | When |
|---|---|
| ram | hull under 12 % and a reckless temper |
| break off | low hull, not for the most reckless; at most every 90 s |
| evade | torpedoes coming, more often for the careful |
| turn a shield away | after a hard hit, or when the face to the enemy is weak |
| open out | nearer than 0.6 of the range it wants: away, to come in from another side |
| attack run, pass, sweep, hold, ambush | otherwise, by distance and chance |

**Range.** For each move it draws a distance from those people fired at in one recorded game of two (30 to 260 units),
nearer more often for a ship with cannons or a quick turn, and scaled by how far its beams carry. With two or more other
ships within 57 units it also steers out of the crowd.

In an attack run it leads the target by its velocity times the torpedo's flight time. It opens phasers within twice the
banks' full-damage distance, at most 240 units, and torpedoes within what the torpedo can steer (100 to 260 units), two
at a time. Now and then it aims at one subsystem, changes power, phaser level or torpedo
type, sets a repair priority, uses the tractor or drops shields briefly.

## Why

The moves are modelled on the game's own AI scripts and on one recorded battle on the original
([how two players fought](../../planning/how-players-fight.md)). Two people in one battle are a pattern to imitate, not
a rule about players. This is a **design choice**, not the original's AI.

## Measuring pressure

| Tool | What it gives |
|---|---|
| [`bot_fight.py`](../../../tools/bot_fight.py) | a bots-only fight on one server, from a seed |
| [`bot_proof.py`](../../../tools/bot_proof.py) | whether a bot can stand in for a second player in a test scene |
| `openbc-bot --capture` | messages to hold against the recorded players' figures |

A seed fixes a captain's choices, not the timing, so two runs with one seed need not be the same fight. Compare many
runs, and report shots fired, hits and deaths per ship per hour with the build and the number of runs.

## Limits

- Captains are not evidence of how people play or how the stock game behaves.
- Hit rates against people differ from rates against captains. One play session suggested so; its data is in the lab,
  not in the repository.
- Captains in a siege of the starbase don't use this mind; they fly straight at it.

**Next experiment:** capture several games of people against captains and hold both against the same figures.

## Maintenance

Reopen on changes to [`bot_mind.c`](../../../src/bot/bot_mind.c). Affects
[staged fights](../../testing/staged-fights.md).
