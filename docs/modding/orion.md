# Orion Delta compatibility by era

**Experimental, and less tried than [Remastered](remastered.md).** Orion Delta rc4.1 over BC Remastered 1.2.3 joined an
experimental OpenBC build, played whole Deathmatch rounds and fired each of the mod's special weapons, alike on our
server and the original's. Team modes, waves, most maps and most ships are not tried.

The run records, dated 29 to 31 December 2026, are in the lab, not in the repository.

## Evidence

| Part | What was seen | Server |
|---|---|---|
| Join, ship choice, flying | 1 run | original |
| Join and get a ship with data made from the mod | seen in single runs | ours, experimental build |
| A whole Deathmatch round and the next, one matchup of the TNG era | three pairs: every step alike. A ramming in the middle goes either way on both servers | both, with `--scripts` |
| Breen torpedo | three pairs at a Galaxy: shields within 0.4 points, the reactor is at half for 25 seconds. Three at a Klingon ship: no drain on either server, only the torpedo's own small damage. Three at a Borg sphere: its front shield falls to nothing and refills in 11 to 12 seconds, nothing else is hurt | both, with `--scripts` |
| Borg cube's torpedo, Krenim phased plasma | three pairs each: shields within 0.5 points, hull alike | both, with `--scripts` |
| Film era: Hellbore, FMPA | three pairs each: shields within 0.5 points | both, with `--scripts` |
| Film era: Tholian web | three pairs: what it weakens is back after 25 seconds on both | both, with `--scripts` |
| Film era: PlasmaEP | three pairs: the engines are back after 20 seconds on both | both, with `--scripts` |

Each weapon was fired by one kind of ship at one to three others, one salvo at a time. Two ships hit within those seconds
are not tried: by reading, the mod's own script then mixes them up, on any server.

## Era-specific questions

"Era" here means the mod's ship sets and missions, which can differ from each other. None of these has been tested
per era:

| Question | Why it matters |
|---|---|
| Does ship numbering change between missions? | the server reads the player's ship by number |
| Do names and classes match what others see? | a wrong class shows a ship only to its pilot |
| Do the projectiles match? | damage and speed come from the server's data |
| Do the maps load? | main accepts map numbers 1 to 99, and refuses a map whose data is damaged |

## Launch check

1. Make the data and the file list from the same installed copy the players use.
2. Start the server and read the log: the data and manifest loaded, nothing refused.
3. Join with two games. Each picks a ship; the log names the class you picked.
4. Each sees the other ship move and take damage.

See [prove a modded battle](validation.md).
