# How two players fought

From one recorded battle on the original: three players, 33 minutes, of whom two fought all out
(here A and B) and one mostly watched and is left out. The model for the captains in
`src/bot/bot_mind.c`, with the game's own AI scripts as the second source.

Measured from the players' own packets (places, attitudes, fire) and the original host's
(shields, deaths), once a second while both flew. Quartiles are lower / middle / upper. Two
people in one battle: a pattern to fly like, not a rule about players.

| | A | B |
|---|---|---|
| Distance to the other | 58 / 83 / 130 | the same pair |
| Speed | 0 / 6.9 / 7.7 | 1.0 / 5.1 / 6.9 |
| Stops in 33 min, and how long | 19, 2 / 8 / 10 s | 20, 4 / 11 / 23 s |
| Enemy off own bow | 27 / 74 / 115° | 36 / 77 / 122° |
| Face shown: front, rear, left, right, top, bottom | 38 18 24 13 2 4 % | 33 19 14 12 10 12 % |
| Torpedoes: distance | 72 / 103 / 130 | 67 / 101 / 136 |
| Torpedoes: off bow (middle) | 18° | 27° |
| Torpedoes: how many at once | mostly 4 or 2 | mostly 4 or 2 |
| Between volleys | 14 / 24 / 35 s | 15 / 26 / 37 s |
| Phasers opened: distance | 61 / 92 / 130 | 69 / 84 / 125 |
| Phasers opened: off bow | 46 / 94 / 136° | 42 / 93 / 137° |
| Another face within 8 s of a hard hit | 83 % of 24 | 64 % of 14 |

- They fight at range and on the broadside: half of all phaser fire starts with the enemy more
  than 90° off the bow.
- Neither turns a strong shield to the enemy by choice: while one was below half, the weakest
  face was the one shown 15 and 17 % of the time, what chance gives. After a hard hit they
  usually show another face.
- No breaking off before a death is visible, and no cloak (neither flew a ship with one).
- B flies over and under the other more (top and bottom 22 % against 6 %).

Not measured here: aim at subsystems, and how power was set (every update carries the sliders;
their changes were not counted).

The same figures for bots: record with `openbc-bot --capture` and hold them against this table.
