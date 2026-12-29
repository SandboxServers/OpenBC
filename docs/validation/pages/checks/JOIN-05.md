# JOIN-05: Joining with a clean game sends the same data as on the original.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-05

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Join clean 1.1, observe each file check group and final acceptance

**It passes when:** Match order, responses, progress, completion and handoff to game settings

## Proof

Packets of three pairs of a join by two original clients (p1-join, p2-join, p3-join; the same again at 4x speed): the file check, the game settings but for the game time, 0x01 and the mission settings are byte for byte the original's. Clean 1.1 copies, Mission1; what the client draws as progress was not looked at. What comes after the settings is JOIN-08. Closed by packets. Run again with the stricter tools/join_wire.py (2026-12-28: every message, its sender, reliable, each answer with its request's number, exactly the two players): p1 to p3, also at 4x, MATCHED. It shows what is sent and who sends it, not what the client does with it Renewed on 53602b3 (scene ram, speed 4): 12 originals and 12 of ours, set judge 12 of 12 matched. A three-pair judgement the same day said different, on systems after the collision, at values the original also produces; it does not stand, by a rule fixed before the further flights. This renews the scene, not the packet comparison. The originals were flown new with the built clock helper: the earlier originals' helper cannot fly on the farm's seats.

**Test or tool:** tests/test_join_flow.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-27 | join with captured packets | ram 1 dce81ae1 | tap 003aecd5d7c4 | Matched | File check, game settings, 0x01 and mission settings the same byte for byte, both players (tools/join_wire.py) |
| 2026-12-27 | join with captured packets | ram 1 dce81ae1 | tap 003aecd5d7c4 | Matched | File check, game settings, 0x01 and mission settings the same byte for byte, both players (tools/join_wire.py) |
| 2026-12-27 | join with captured packets | ram 1 dce81ae1 | tap 003aecd5d7c4 | Matched | File check, game settings, 0x01 and mission settings the same byte for byte, both players (tools/join_wire.py) |

## What changed since

- e138b9e The FedStarbase's data, as a ship no player may choose
- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- fd123d7 A ban list of any length is read whole
- LAB-10 is proven on Windows and Linux
- 68214f1 A password and a ban list, read as the original reads them
