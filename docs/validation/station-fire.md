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
| Death blast on the attacker's shields | yes | **none** |
| Outpost behind a Cardassian starbase, on a line through an opening | hit only once the starbase's facing shield is worn | the same |
| Same, on a line through solid hull | outpost never hit; starbase hull 100 to about 91 | the same |
| Flying into the opening | passes through unharmed | the same |
| Flying into solid hull | destroyed, stopping at y = 593.0 | the same |

## The death blast

The attacker had flown to about 58 units from Starbase 12 when it died, and lost 3080 on each shield
facing: (1 - 58/362) x 22000 / 6, with 22000 a tenth of the starbase's hull and 362 twice its radius.
Only the host's copy of a station has these two values (the client's read 0 and 1), so the host applies
the blast to its copy of each ship near by and the owner is told over the wire. Our server applies none.

## Not flown

Stations firing back (their weapons are being written), more than one attacker, the other seven
stations, macOS.
