# JOIN-18: Every file-check request and answer is the same as the original's, with graphics. Waiting for the pilot's proof.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-18

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Compare each 0x20 and 0x21 field by field: numbers 0 to 3 and 0xFF, directory, filter, version hash

**It passes when:** Match order, fields, values and delivery

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 9 runs listed here (scene ram) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

All five 0x20 and all five 0x21 of two joining players, three pairs (p1-join, p2-join, p3-join): byte for byte the same, so numbers 0 to 3 and 0xFF, directory, filter, version hash and delivery. Clean 1.1 copies; other content is JOIN-06 and JOIN-19. Closed by packets. Run again with the stricter tools/join_wire.py (2026-12-28: every message, its sender, reliable, each answer with its request's number, exactly the two players): p1 to p3, also at 4x, MATCHED. It shows what is sent and who sends it, not what the client does with it Renewed on 53602b3 (scene ram, speed 4): 12 originals and 12 of ours, set judge 12 of 12 matched. A three-pair judgement the same day said different, on systems after the collision, at values the original also produces; it does not stand, by a rule fixed before the further flights. This renews the scene, not the packet comparison. The originals were flown new with the built clock helper: the earlier originals' helper cannot fly on the farm's seats. The packets were compared undrawn; that drawing does not change them is shown on the original alone (29 Dec): in 11 scenes with captured drawn and undrawn runs (first three of each by name, speed 1: contribdies, contribleaves, decloaks, ffa3, killphaser, killtorpedo, nolock, results, starbasefires, teamchange, torpstraight) every player's join is byte for byte the same but for the host's game time, and the joins of p1 to p3 (ram, undrawn) have the drawn ones' file check, and the settings of the drawn ffa3 joins. Reopened 30 December: the three pairs (scene ram) flew undrawn and ram is not proven the same undrawn; 3 drawn pairs are missing. 30 December: three drawn pairs on 32c00b3e, every 0x20 and 0x21 the same (laptop-drawn, both servers). 2 January: waiting for the pilot's proof (c27bac03724a and 08a52318d478 are being proven against fd340aaedc77, 12 a side); without c27bac03724a only three undrawn pairs of 27 December are left. If the proof fails this opens again. 2 January: some runs flew a pilot with no proof: c644ef.

**Note:** Found by the source audit of 2026-12-27

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-jw-48-1"></a>jw-48-1<br><a id="run-jw-48-2"></a>jw-48-2<br><a id="run-jw-48-3"></a>jw-48-3 | 2026-12-30 | join with captured packets | controls 2 d438f5d5 | original 1.1 dedicated server 81d884e1922c | 48482009 | Matched | Every 0x20 and 0x21 the same byte for byte, numbers 0 to 3 and 0xFF, both players (tools/join_wire.py) |
| <a id="run-dl-jc1"></a>dl-jc1<br><a id="run-dl-jc2"></a>dl-jc2<br><a id="run-dl-jc3"></a>dl-jc3 | 2026-12-30 | join with captured packets | controls 2 d438f5d5 | original 1.1 dedicated server 81d884e1922c | 32c00b3e | Matched | Every 0x20 and 0x21 the same byte for byte, numbers 0 to 3 and 0xFF, both players (tools/join_wire.py) |
| <a id="run-p1-join"></a>p1-join<br><a id="run-p2-join"></a>p2-join<br><a id="run-p3-join"></a>p3-join | 2026-12-27 | join with captured packets | ram 1 dce81ae1 | original 1.1 dedicated server 81d884e1922c | tap 003aecd5d7c4 | Matched | Every 0x20 and 0x21 the same byte for byte, numbers 0 to 3 and 0xFF, both players (tools/join_wire.py) |

## What changed since

- e138b9e The FedStarbase's data, as a ship no player may choose
- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- fd123d7 A ban list of any length is read whole
- LAB-10 is proven on Windows and Linux
