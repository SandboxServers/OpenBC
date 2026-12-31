# Firing at stations, flown 31 December 2026

Still stations on map 3, one stock client in a Sovereign, three runs per scene on the original 1.1
dedicated server and three on ours (e25236eb's server code, with station data and hull shapes). No map
of the stock game has these stations, so `tools/station_flight.py` adds them for a flight, on both
sides. Scenes: `outpostshot`, `base12shot`, `stationgap` in `scenes.json`.

| What | Original | Ours |
|---|---|---|
| Cardassian outpost, 20 s of phasers: facing shield from 100 | 70.6 to 71.4 | the same |
| Cardassian outpost, 25 s of torpedoes: facing shield from about 72 | 31.8 to 32.5 | the same |
| Starbase 12 (no shields), 25 s of torpedoes: hull from 100 | 98.8 | the same |
| Nearly dead copies shot down | destroyed and gone | the same |
| Death blast on the attacker's shields | yes | the same (since b4a06e6b) |
| Outpost behind a Cardassian starbase, on a line through an opening | hit only once the starbase's facing shield is worn | the same |
| Same, on a line through solid hull | outpost never hit; starbase hull 100 to about 91 | the same |
| Flying into the opening | passes through unharmed | the same |
| Flying into solid hull | destroyed, stopping at y = 593.0 | the same |

## The death blast

The attacker had flown to about 58 units from Starbase 12 when it died, and lost 3080 on each shield
facing: (1 - 58/362) x 22000 / 6, with 22000 a tenth of the starbase's hull and 362 twice its radius.
Only the host's copy of a station has these two values (the client's read 0 and 1), so the host applies
the blast to its copy of each ship near by and the owner is told over the wire.

Ours applied none until b4a06e6b. Flown again on it, what each shield facing of the attacker lost, against
(1 - distance / reach) x damage / 6:

| Station, distance | Reckoned | Original | Ours | Runs a side |
|---|---|---|---|---|
| Starbase 12, about 59 (flying attacker) | 3046 to 3073 | 3041 to 3063 | 3062 to 3106 | 3 |
| Cardassian outpost, 17 | 78 | 65 to 86 | 79 to 86 | 3 |
| Starbase 12, 230, attacker standing | 1338 | 1330 to 1338 | 1330 to 1338 | 6 |
| Starbase 12, 450, beyond twice the radius (362) | 0 | 0 | 0 | 2 |

Scenes `baseblast`, `baseblastfar`, `baseblastdown`.

**An attacker with shields switched off** (green alert before the wreck blows up, 230 units) loses hull on
both: on the original the hull goes to about a third and the shields are untouched in 6 of 8 runs, as on
ours. In the other 2 the host's copy never took the shield switch (its own record showed one system off
instead of two) and the shields took the blast; why is not known.

With the shield generator's power set to nothing in Engineering instead, the original's shields still take
the blast (facings down to 87.5 % and 75.3 %, hull untouched; 2 runs). Ours was not flown for this.

A single facing emptied by the player's own game could not be tried: the host's value is back within a moment,
on both servers.

## Stations that fire back

Flown on 2d9270fb (station disruptors), a Cardassian outpost, station and starbase, each hit once with
phasers from 100 units and then left alone; three runs a side. Scenes `gunpost`, `gunstation`, `gunbase` and
the same with `two` appended. Ours has `"fires": "when shot at"`. No stock multiplayer mission has such a
station, so the original's host gives it the game's own `AI.Compound.StarbaseAttack` the moment it is
first hit, with both players' names as targets. How soon the original fires and whom it picks come from
that arrangement and say nothing about a stock mission.

| What | Original | Ours |
|---|---|---|
| First pulse after the hit that wakes it | 0 to 0.3 s (the AI was just given) | 1.2 to 1.7 s |
| Rhythm of a cannon (since 1dc6f82c) | three pulses about 0.35 s apart, then single ones every 3 to 4 s | the same, shot for shot |
| Pulses in the first 30 s: outpost, station, starbase | 58, 100, 46 | 58, 100, 44 |
| Lost by the facing toward the outpost in 30 s | 3149 to 3494 | 4005 to 4227 (see below) |
| Lost by the facing toward the station | 7586 to 7592 | 8498 (see below) |
| Lost by the facing toward the starbase | 3796 | 4270 (see below) |
| Attacker crossing in front at full impulse, 25 s, all shield loss: outpost, station, starbase | 3130 to 3300, 5340 to 5500, 4930 to 4970 | 2930 to 3170, 5090 to 5240, 4600 to 4690 |
| Pulses on the attacker's screen | shown | shown |

**The extra that ours seemed to take in 30 s is an artifact of the test, not a difference.** The scenes move
the attacker to the station with the pilot's `beside` a few seconds before the first volley. The original's
host brings its copy of a jumped ship over only gradually (still about 13 units off six seconds later), and
the volley's first three pulses then did no damage there; ours takes the new position at once. Flown again
with the attacker standing 20 s before the station is woken (scene `gunbaseagain` 2, starbase, phasers
destroyed so only cannons count, 3 runs original and 2 ours): every pulse of the opening volley takes its
full damage on both, the first 10 s take 1105 to 1111 from the facing on the original and 1085 to 1105 on
ours, and a second volley, flown into from outside the cannons' arc, does the same on both. The phasers
alone were already the same (2583 to 2630 original, 2595 to 2651 ours in 30 s). So the 30 s figures in the
table above understate the original by the first volley. For the runs without cannons or phasers, ours had
their `min_firing_charge` raised in the flown copy of the data, and the original's host destroyed them
(`tools/station_flight.py --no-cannons`, `--no-phasers`).

**For other tests:** on the original, do not judge damage in the seconds after `beside` or `place`.

The two-attacker runs were flown before 1dc6f82c.

With two attackers (one run a side and station): ours fires on nobody who has not shot at it, and on both
once both have. The original, with both names on its list, fires at both from the start; at the station it
went on the first name until that ship was nearly destroyed, which may be the order of the list.

Sound cannot be checked on a farm machine.

## Not flown

Station torpedoes (no station has any), sound, a station that fires on sight, the other seven
stations, macOS.

## A far target, and damaged cannons (work/review284, bec12708)

Outpost, scenes `gunpostfar` and `gunpostdamaged`; for the second the original's host sets the conditions.

**At 380 units** (only pulses fired 20 s or more after the jump): 22 pulses in every run on both, hits after
8.6 to 8.8 s, misses living to 9.9 s, the attacker losing 4321 to 4426 from its shields on the original and
4329 to 4398 on ours. So the original's pulse lives 10 s, as ours does since this branch; at 8 s these would
have died short. **At 500 units** neither fired a pulse. Three runs a side.

**Damaged cannons** (two that bear; 2 runs a side). With their system at 90 %, a cannon at 80 % stops on the
original (0.8 x 0.9 = 0.72, under its 75 %) and fires again once the system is whole; a cannon at 90 % fires
throughout. So the original multiplies the cannon's condition by the system's. **Ours does the same** (since
f0a727a3, whose lab order names a system as `system_of_Cannon_1`; scene `gunpostdamagedours`, 2 runs): the
same 4 and 7 pulses from the one working cannon (original 4 and 7), the facing losing 877 to 883 and 2462 to
2582 (original 882 to 889 and 2486 to 2599), and both cannons again once the system is whole.
