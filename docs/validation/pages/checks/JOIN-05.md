# JOIN-05: Joining sends the same packets as the original and shows the same boxes while connecting, checking the game's files and loading, and the same lobby. Waiting for the pilot's proof.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-05

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Join clean 1.1, observe each file check group and final acceptance

**It passes when:** Match order, responses, progress, completion and handoff to game settings

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 15 runs listed here (scene ram) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Packets of three pairs of a join by two original clients (p1-join, p2-join, p3-join; the same again at 4x speed): the file check, the game settings but for the game time, 0x01 and the mission settings are byte for byte the original's. Clean 1.1 copies, Mission1; what the client draws as progress was not looked at. What comes after the settings is JOIN-08. Closed by packets. Run again with the stricter tools/join_wire.py (2026-12-28: every message, its sender, reliable, each answer with its request's number, exactly the two players): p1 to p3, also at 4x, MATCHED. It shows what is sent and who sends it, not what the client does with it Renewed on 53602b3 (scene ram, speed 4): 12 originals and 12 of ours, set judge 12 of 12 matched. A three-pair judgement the same day said different, on systems after the collision, at values the original also produces; it does not stand, by a rule fixed before the further flights. This renews the scene, not the packet comparison. The originals were flown new with the built clock helper: the earlier originals' helper cannot fly on the farm's seats. The packets were compared undrawn; that drawing does not change them is shown on the original alone (29 Dec): in 11 scenes with captured drawn and undrawn runs (first three of each by name, speed 1: contribdies, contribleaves, decloaks, ffa3, killphaser, killtorpedo, nolock, results, starbasefires, teamchange, torpstraight) every player's join is byte for byte the same but for the host's game time, and the joins of p1 to p3 (ram, undrawn) have the drawn ones' file check, and the settings of the drawn ffa3 joins. Reopened 30 December: the three pairs (scene ram) flew undrawn and ram is not proven the same undrawn; 3 drawn pairs are missing. 30 December: three drawn pairs on 32c00b3e, packets of the scene controls, byte for byte the same (laptop-drawn, both servers). Back to In progress (30 December): the check asks for progress and completion as seen, and no run has compared what the screen shows while joining. 30 December, on 48482009: three pairs of packets again (scene controls, jw-48-1 to 3), the join code having changed since 32c00b3e: the same byte for byte. Three pairs of screens (scene joinlook, jl-48-1 to 3, drawn): the joining player's window photographed from the start of the game until flying; the loading box, the lobby and the black picture are the same to the pixel in all six runs; the arriving picture, had by one side or both, has the same stars; its banner fades differently from run to run, and on the player's own ship some 160 points differ between the two servers, nearly all by one step of brightness, the rest at edges, cause unknown (the original differs from itself there too, by fewer). A game draws little while it loads, so three or four different pictures are taken of a join: the box saying Connection completed, Loading; the lobby with its settings; black; arriving. Reopened 30 December by the second reader (flight forensics): all six picture sets begin at the loading box, after the file check. The client has earlier status lines (a pilot log has 'Server found...checksumming scripts'), so what a player sees during the check is not yet held against the original. The rest stands: the packets judged again by the reader, box, lobby and black picture identical. To do: that stage's screen or its status line at every change, both servers, three pairs. 31 December, matched: the stage that was missing is in series js (scene joinlook, js-48-1 to 3, on 48482009, drawn), read by flight forensics, who had reopened it: the boxes 'Connecting..', 'Server found...checksumming scripts' and 'Connection completed. Loading..' are identical to the pixel between servers in all six runs; the client shows one line for the whole file check on both, none per group. The lobby is in only some js runs; it is held by the jl pairs, which all have it. The arriving picture's small unexplained differences above stand as written. 2 January: waiting for the pilot's proof (c27bac03724a and 08a52318d478 are being proven against fd340aaedc77, 12 a side); without c27bac03724a only three undrawn pairs of 27 December are left. If the proof fails this opens again. 2 January: some runs flew a pilot with no proof: c644ef.

**Test or tool:** tests/test_join_flow.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-jw-48-1"></a>jw-48-1<br><a id="run-jw-48-2"></a>jw-48-2<br><a id="run-jw-48-3"></a>jw-48-3 | 2026-12-30 | join with captured packets | controls 2 d438f5d5 | original 1.1 dedicated server 81d884e1922c | 48482009 | Matched | File check, game settings, 0x01 and mission settings the same byte for byte, both players (tools/join_wire.py; game time aside) |
| <a id="run-js-48-1"></a>js-48-1<br><a id="run-js-48-2"></a>js-48-2<br><a id="run-js-48-3"></a>js-48-3 | 2026-12-30 | screen while joining | joinlook 1 d49c4723 | original 1.1 dedicated server 81d884e1922c | 48482009 | Matched | The three boxes while joining (Connecting, Server found and checksumming scripts, Connection completed and loading) the same as the original's to the pixel; one line stands for the whole file check on both, none per group |
| <a id="run-jl-48-1"></a>jl-48-1<br><a id="run-jl-48-2"></a>jl-48-2<br><a id="run-jl-48-3"></a>jl-48-3 | 2026-12-30 | screen while joining | joinlook 1 d49c4723 | original 1.1 dedicated server 81d884e1922c | 48482009 | Matched | The box saying the connection is completed and loading, the lobby with the game's settings and the black picture after it the same as the original's to the pixel |
| <a id="run-dl-jc1"></a>dl-jc1<br><a id="run-dl-jc2"></a>dl-jc2<br><a id="run-dl-jc3"></a>dl-jc3 | 2026-12-30 | join with captured packets | controls 2 d438f5d5 | original 1.1 dedicated server 81d884e1922c | 32c00b3e | Matched | File check, game settings, 0x01 and mission settings the same byte for byte, both players (tools/join_wire.py; game time aside) |
| <a id="run-p1-join"></a>p1-join<br><a id="run-p2-join"></a>p2-join<br><a id="run-p3-join"></a>p3-join | 2026-12-27 | join with captured packets | ram 1 dce81ae1 | original 1.1 dedicated server 81d884e1922c | tap 003aecd5d7c4 | Matched | File check, game settings, 0x01 and mission settings the same byte for byte, both players (tools/join_wire.py) |

## What changed since

- e138b9e The FedStarbase's data, as a ship no player may choose
- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- fd123d7 A ban list of any length is read whole
- LAB-10 is proven on Windows and Linux
