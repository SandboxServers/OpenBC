# How ships fly, shoot and take damage

The server keeps its own copy of every ship and works out hits on that copy. A hit meets a shield first, and what
gets through hurts the hull and the systems near the point it struck.

![A shot meets a shield side, what gets through hurts hull and systems, and a lost ship is scored.](images/damage.drawio.svg)

## Flight

Your game flies your ship and reports it. The server's copy follows those reports with the ship's own top speed,
acceleration and turning, so it trails a little in a hard turn, as the original server's copy does. Damaged or
unpowered engines lower those limits.

Planets and suns destroy a ship that touches them. Atmospheres and damaging nebulae wear down the shields, and the hull once a shield side is down.

## Phasers

While a player holds fire, the server checks each bank: charged enough, working, the target inside its arc and in
range. A beam hits whatever is first in its way, which may be another ship or an asteroid.

Damage per second for one bank is:

`bank's maximum damage x condition of the bank and its group x 0.5`

At low phaser level the last factor is 0.25, and the bank drains more slowly. Beyond the bank's full-damage
distance, damage falls in proportion to the distance.

## Torpedoes and pulse weapons

The server flies each shot itself. A guided torpedo steers toward its target, less sharply as its guidance runs out.
An unguided shot is aimed where the target will be. Planets, suns and asteroids stop shots.

## Shields

A ship has six shield sides. For a weapon hit, how full the side is decides what happens:

| Side strength | What gets through |
|---|---|
| Below 10% | Everything |
| 10% to 60% | Part of each hit, from 60% of it at the low end to none at the high end |
| Above 60% | Nothing, until the side is used up |

## Damage

What gets through hurts the hull and every system within reach of the hit, each by the full amount. A ship is lost
when its hull or a critical system reaches zero. It burns for a while and explodes; the player's game then sends the
next ship.

## Collisions

Collisions skip the shields. For each point of contact, with `raw = force / mass / number of contacts`, the damage is
`raw x 900 + 500`, or `raw` itself when it's 0.01 or less. A second contact only does what the first couldn't,
because a system it hit was already destroyed. The server also pushes the two copies apart.

## Score

When a ship is lost, everyone who damaged it gets one point for each 10 points of damage, on shields and hull
together. Damage to a teammate counts against you. The kill goes to whoever destroyed the ship.

## How sure we are

These rules are in the server's code and its tests. Many come from reading the source of the original, and each is
being compared in paired games. Not all match yet: for example, after one kind of ramming, the first kill comes later
more often on openbc-server than on the original. The [checklist](../validation/CHECKLIST.md) has the current state,
and [Validation](../validation/README.md) the method.

## Next steps

- [How power and repair work](power-and-repair.md)

*Applies to the main branch. There are no releases yet.*
