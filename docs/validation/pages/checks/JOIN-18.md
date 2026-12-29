# JOIN-18: The file check asks the same questions and gets the same answers as on the original.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-18

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Compare each 0x20 and 0x21 field by field: numbers 0 to 3 and 0xFF, directory, filter, version hash

**It passes when:** Match order, fields, values and delivery

## Proof

All five 0x20 and all five 0x21 of two joining players, three pairs (p1-join, p2-join, p3-join): byte for byte the same, so numbers 0 to 3 and 0xFF, directory, filter, version hash and delivery. Clean 1.1 copies; other content is JOIN-06 and JOIN-19. Closed by packets. Run again with the stricter tools/join_wire.py (2026-12-28: every message, its sender, reliable, each answer with its request's number, exactly the two players): p1 to p3, also at 4x, MATCHED. It shows what is sent and who sends it, not what the client does with it Renewed on 53602b3 (scene ram, speed 4): 12 originals and 12 of ours, set judge 12 of 12 matched. A three-pair judgement the same day said different, on systems after the collision, at values the original also produces; it does not stand, by a rule fixed before the further flights. This renews the scene, not the packet comparison. The originals were flown new with the built clock helper: the earlier originals' helper cannot fly on the farm's seats.

**Note:** Found by the source audit of 2026-12-27

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-27 | join with captured packets | ram 1 dce81ae1 | tap 003aecd5d7c4 | Matched | Every 0x20 and 0x21 the same byte for byte, numbers 0 to 3 and 0xFF, both players (tools/join_wire.py) |
| 2026-12-27 | join with captured packets | ram 1 dce81ae1 | tap 003aecd5d7c4 | Matched | Every 0x20 and 0x21 the same byte for byte, numbers 0 to 3 and 0xFF, both players (tools/join_wire.py) |
| 2026-12-27 | join with captured packets | ram 1 dce81ae1 | tap 003aecd5d7c4 | Matched | Every 0x20 and 0x21 the same byte for byte, numbers 0 to 3 and 0xFF, both players (tools/join_wire.py) |

## What changed since

- e138b9e The FedStarbase's data, as a ship no player may choose
- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- fd123d7 A ban list of any length is read whole
- LAB-10 is proven on Windows and Linux
- 68214f1 A password and a ban list, read as the original reads them
