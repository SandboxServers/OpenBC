# Departure, expiry and recovery

Leaving costs the player their ship, not their torpedoes, and their score is kept until the next round.

*For a player: if your game drops, your ship flies on for up to about 45 seconds and then explodes. Join again under
the same name in the same round and your score is back.*

## Claim and scope

How a seated player is removed and what survives, in OpenBC at `b1a00877`. The wire detail is in the
[disconnect flow](../../network-flows/disconnect-flow.md). Scoring rules belong to [score](../matches/score.md).
Numbers and order checked against ed287389; what has changed since was read at `7fba138b`.

## Vocabulary and state

| State kept after removal | Keyed by | Ends at |
|---|---|---|
| Score, kills, deaths, team for a return | Name, exact capitals | Return, or the next round |
| Score line shown to later joiners | Player number, only if the player had finished joining | Number reused, or the next round (zeroed) |
| Damage the leaver did to others | Player number | The next round |
| Torpedoes in flight | Player number and ship | Hit or expiry |
| The burning wreck | Ship number | It burns out, or is removed for a newcomer |
| Player number at rest | The number | 15 seconds |
| Seat at rest (if a ship was flown) | The seat | 20 seconds |

## Control

| Trigger | Who starts it | Code |
|---|---|---|
| Goodbye | The player's game | [`handle_packet`](../../../src/server/server_dispatch.c) |
| Silence for 45 seconds, checked about once a second | The server | [`main.c`](../../../src/server/main.c), `BC_SILENCE_LIMIT_MS` |
| `kick <name>` in the console or by remote administration | The person running the server | [`bc_boot_by_name`](../../../src/server/server_door.c) |
| Ship figures that don't match the data, a flood of shots, or warping on while a new round waits | The server | [`bc_throw_out`](../../../src/server/server_door.c), see [files](files.md) |
| The same player joining again, the old seat silent for 15 seconds | The server | [`bc_take_own_seat`](../../../src/server/server_handshake.c) |
| A new connect key from the same address and port | The player's game | [admission](admission.md) |

The removal itself is [`bc_handle_peer_disconnect`](../../../src/server/server_handshake.c).

## Order and mechanism

1. The others are told. After a goodbye it's the goodbye message; after silence it's a boot with reason "timed out".
   At a kick they get a boot "by the host" at once, and the goodbye message at removal.
2. If the player had a ship, flying or burning, the others get the "has left the game" message.
3. The torpedoes are detached from the seat. Each keeps its player's number.
4. A living ship is destroyed as by nobody: explosion, a death on the score, repair notices.
5. The wreck is kept apart from the seat, so the others still get its movement and health while it burns.
6. Score and damage records move from the seat to the name and number. The seat and number start resting.

A kicked player is told first and removed when their goodbye arrives, or after 45 seconds.

When the server stops, it sends each player the host's goodbye and waits for the answer, so a game returns to its menu
instead of standing still.

## Quantitative contract

- Silent ships keep flying. In paired runs with the game ended at speed 3.7, the ship stayed listed on the other screen
  for 51.7 to 56.0 seconds on ours and 50.9 to 56.0 on the original
  ([world consistency](../../validation/world-consistency.md)).
- A goodbye is remembered for 15 seconds, so repeats of it are answered and not taken for a new player. A goodbye from
  a player the server had already dropped is acknowledged too.
- The wreck burns 5 to 14.9 seconds, drawn at random per death.
- Derived example: you have 300 points, drop, and rejoin as `Ann` two minutes later in the same round: 300 points
  return. Rejoin as `ann`: they don't.

## Why

| Behaviour | Kind of reason |
|---|---|
| Leaving destroys the ship and counts a death | Compatibility: matches the original ([JOIN-11](../../validation/pages/checks/JOIN-11.md)) |
| Score kept by name | Decision (DIFF-01): the original's scripts say it was meant to be kept |
| Torpedoes keep their owner | Compatibility: the original credits the kill ([JOIN-21](../../validation/pages/checks/JOIN-21.md)) |
| Taking a returning player at once | Ours, no decision recorded (DIFF-10) |
| Seat rest and wreck removal | Decision, against an invisible ship and a thrown ship |

## Evidence

| Claim | Evidence |
|---|---|
| Leaving at any stage looks alike to the others | [JOIN-11](../../validation/pages/checks/JOIN-11.md), Matched, to renew |
| Losing the host ends both clients alike; a same-key return differs | [JOIN-12](../../validation/pages/checks/JOIN-12.md), Different |
| Old score returned | [JOIN-22](../../validation/pages/checks/JOIN-22.md), deliberate difference |
| Torpedo kill after leaving is credited | [JOIN-21](../../validation/pages/checks/JOIN-21.md), In progress. Points after a cut-off aren't graded. |
| Leaver's torpedoes hit, nobody credited, in one flown case | [SPAWN-07](../../validation/pages/checks/SPAWN-07.md), In progress |
| Kick and quit reports | [JOIN-16](../../validation/pages/checks/JOIN-16.md), [HOST-12](../../validation/pages/checks/HOST-12.md), In progress |
| Ours | [`tests/test_late_join.c`](../../../tests/test_late_join.c), [`tests/test_server_door.c`](../../../tests/test_server_door.c). Read, not run for this paper. |

The JOIN-21 and SPAWN-07 summaries describe different runs. SPAWN-07's "nobody is credited" predates the credit for a
leaver's torpedo recorded on JOIN-21; no kill by such a torpedo is graded as matched.

## Interactions

- **Returning fast.** On the original a game that joins again within about 15 seconds through its menus often fails or
  crashes (JOIN-12). Ours took it at once in the runs tried. The 2 second pause in [admission](admission.md) still
  applies.
- **Same seat again.** A newcomer counts its ships from the start, so a wreck with the same number can hide the new
  ship. See [spawn](spawn.md).
- **After the round.** A leaver with a ship still gets a death ([station](../matches/station.md) is the exception once
  the starbase has died).
- **Restart.** Scores kept for a return are cleared.

## Reproduction and limits

Scenes `late`, `silentflight` and `torpedokill` cover leaving, silence and the torpedo case; they need the lab. Without
it, end a stock game's process while another player watches and time the ship. Untried: a shooter cut off who returns
before the hit, a kick during the results, many leavers at once.

## Maintenance

Affected pages: [disconnect flow](../../network-flows/disconnect-flow.md),
[What happens when a player joins](../../how-it-works/a-player-joins.md). Reopen on a change to the removal function,
the seat or number rest times, or the score restore.
