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

## Not flown

Stations firing back (their weapons are being written), more than one attacker, the other seven
stations, macOS.
