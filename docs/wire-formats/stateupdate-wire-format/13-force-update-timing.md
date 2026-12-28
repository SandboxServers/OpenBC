# Force-Update Timing


The serializer tracks per-field timestamps for when each field was last sent. A field is force-sent when the elapsed time since last transmission exceeds a global threshold, even if the value hasn't changed. This ensures all fields are periodically refreshed despite unreliable delivery.

When all dirty fields are sent simultaneously, the master force-update timer resets.

## How often the server sends

The server keeps a record for each player of each ship: when that player was last told of the ship, the last whole position it was sent, the last value of each field and the subsystem whose turn is next. An update is due when this much time has passed since the last one:

| The ship is | Interval |
|-------------|----------|
| the player's own, or less than 170 units from it | 0.1 s |
| from 170 to 228 units away | 0.2 s |
| from 228 to 343 units away | 0.5 s |
| 343 units away or more | 1.0 s |

- 0.1 s becomes 0.125 s for a player on a modem once more than four are in the game.
- A player without a ship gets no updates at all, from the end of the old ship's explosion to the next spawn. Nobody gets updates of ships in another star system.
- A burning ship is told of like any other until its explosion ends, its drift included.
- The original also has a rule to keep the player's target at the full rate, but a dedicated host never learns the target: 0x0D names the old one. In a recorded three-player battle, 543 of 549 updates of ships that the player had fired at in the last five seconds, from 175 to 338 units away, came at the interval for their distance.

An offset (0x02) counts from the last whole position sent to that player. If the whole one was lost, the offsets that follow are off until the next one, which the server does not know or correct.

