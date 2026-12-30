# Orion Delta compatibility by era

**Experimental, and less tried than [Remastered](remastered.md).** Orion Delta rc4.1 over BC Remastered 1.2.3 joined an
experimental OpenBC build and got a ship. That is about as far as the evidence goes.

The run records, dated 29 December 2026, are in the lab, not in the repository.

## Evidence

| Part | What was seen | Server |
|---|---|---|
| Join, ship choice, flying | 1 run | original |
| Join and get a ship with data made from the mod | seen in single runs | ours, experimental build |
| Scripted deaths scene | one run: the first attack did not destroy its target on ours, and did on the original | both, experimental |

The failed kill was flown before a later fix to mod beam weapons and has not been repeated.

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
