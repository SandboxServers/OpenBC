# HOST-07: The server browser shows the same as the original, on every map and in all four game types, words a game's limits the same, and joining from the list works, also with a password.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-07

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Advertise every system, game type, password state and finite or unlimited time

**It passes when:** Compare underlying keys and rendered labels, select listing and join the advertised match

## Proof

**Undrawn, not proven the same as drawn:** 48 of the 75 runs listed here flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

All nine maps, and missions 1, 2, 3 and 5, empty lobby (y and z runs, fights-m1-query): the same answers, after missions 3 and 5 were named UVN and DEF as by the original. Time limit 5 and none. Password waits for HOST-11; selecting and joining from the list was done for Mission1 only. Password state: hostname *name and password 1, the same as the original (p5 to p7) 2026-12-29, farm (m0-checks, on 53602b3): joined from the LAN list in missions 2, 3 and 5, three pairs each: listed and joined alike (tools of work/m1-host). Flown again with a proof that does not rest on the joining game's word (jr1 to jr3, m0-checks-proof, new pilot): on both servers a second player sees the ship, and ours logs it initialized; nine pairs. 2027-01-01 (pw1 to pw3, build adfe6be2, drawn): from the LAN list into a server with a password, missions 1, 2, 3 and 5 with the right word: listed, joined and seen by a second player on both, three pairs each; mission 1 with a wrong word: refused with "Disconnected: Incorrect Password" on both, three pairs. 2027-01-01 (maps1-1 to maps9-3): every map, three query pairs: maps 1 to 7 the same field for field; on maps 8 and 9 ours said the system was Albirea3 and Poseidon2 where the original says Albirea and Poseidon, mended and flown again on both maps (a3d4f663). The panel of the selected game, mission 1 without a password, same map (labels-1 to labels-3): the same text on both, time limit, score limit, system and description, and the player joined from it. 2027-01-01 (dr1x to dr5x, drawn): the panel of a game with a 5 minute time limit and a score limit of 2, with a kill limit of 2, and in kill mode without limits: the same whole text on both, three pairs each, and also with neither limit; and the player joined.

**Finding:** checked

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** a3d4f663

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-pw1-5"></a>pw1-5<br><a id="run-pw2-5"></a>pw2-5<br><a id="run-pw3-5"></a>pw3-5 | 2027-01-01 | join a server with a password from the LAN list, Mission5, right word |  | original 1.1 dedicated server 81d884e1922c | adfe6be2 | Matched | listed as DEF 0/8, joined, took a ship; a second player sees it |
| <a id="run-pw1-3"></a>pw1-3<br><a id="run-pw2-3"></a>pw2-3<br><a id="run-pw3-3"></a>pw3-3 | 2027-01-01 | join a server with a password from the LAN list, Mission3, right word |  | original 1.1 dedicated server 81d884e1922c | adfe6be2 | Matched | listed as UVN 0/8, joined, took a ship; a second player sees it |
| <a id="run-pw1-2"></a>pw1-2<br><a id="run-pw2-2"></a>pw2-2<br><a id="run-pw3-2"></a>pw3-2 | 2027-01-01 | join a server with a password from the LAN list, Mission2, right word |  | original 1.1 dedicated server 81d884e1922c | adfe6be2 | Matched | listed as TDM 0/8, joined, took a ship; a second player sees it |
| <a id="run-pw1-1w"></a>pw1-1w<br><a id="run-pw2-1w"></a>pw2-1w<br><a id="run-pw3-1w"></a>pw3-1w | 2027-01-01 | join a server with a password from the LAN list, Mission1, wrong word |  | original 1.1 dedicated server 81d884e1922c | adfe6be2 | Matched | listed as DM 0/8; refused: Disconnected: Incorrect Password |
| <a id="run-pw1-1"></a>pw1-1<br><a id="run-pw2-1"></a>pw2-1<br><a id="run-pw3-1"></a>pw3-1 | 2027-01-01 | join a server with a password from the LAN list, Mission1, right word |  | original 1.1 dedicated server 81d884e1922c | adfe6be2 | Matched | listed as DM 0/8, joined, took a ship; a second player sees it |
| <a id="run-maps9-1"></a>maps9-1<br><a id="run-maps9-2"></a>maps9-2<br><a id="run-maps9-3"></a>maps9-3 | 2027-01-01 | the browser query, map 9, empty lobby |  | original 1.1 dedicated server 81d884e1922c | a3d4f663 | Matched | every field the same |
| <a id="run-maps8-1"></a>maps8-1<br><a id="run-maps8-2"></a>maps8-2<br><a id="run-maps8-3"></a>maps8-3 | 2027-01-01 | the browser query, map 8, empty lobby |  | original 1.1 dedicated server 81d884e1922c | a3d4f663 | Matched | every field the same |
| <a id="run-maps7-1"></a>maps7-1<br><a id="run-maps7-2"></a>maps7-2<br><a id="run-maps7-3"></a>maps7-3 | 2027-01-01 | the browser query, map 7, empty lobby |  | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | every field the same |
| <a id="run-maps6-1"></a>maps6-1<br><a id="run-maps6-2"></a>maps6-2<br><a id="run-maps6-3"></a>maps6-3 | 2027-01-01 | the browser query, map 6, empty lobby |  | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | every field the same |
| <a id="run-maps5-1"></a>maps5-1<br><a id="run-maps5-2"></a>maps5-2<br><a id="run-maps5-3"></a>maps5-3 | 2027-01-01 | the browser query, map 5, empty lobby |  | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | every field the same |
| <a id="run-maps4-1"></a>maps4-1<br><a id="run-maps4-2"></a>maps4-2<br><a id="run-maps4-3"></a>maps4-3 | 2027-01-01 | the browser query, map 4, empty lobby |  | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | every field the same |
| <a id="run-maps3-1"></a>maps3-1<br><a id="run-maps3-2"></a>maps3-2<br><a id="run-maps3-3"></a>maps3-3 | 2027-01-01 | the browser query, map 3, empty lobby |  | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | every field the same |
| <a id="run-maps2-1"></a>maps2-1<br><a id="run-maps2-2"></a>maps2-2<br><a id="run-maps2-3"></a>maps2-3 | 2027-01-01 | the browser query, map 2, empty lobby |  | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | every field the same |
| <a id="run-maps1-1"></a>maps1-1<br><a id="run-maps1-2"></a>maps1-2<br><a id="run-maps1-3"></a>maps1-3 | 2027-01-01 | the browser query, map 1, empty lobby |  | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | every field the same |
| <a id="run-labels-1"></a>labels-1<br><a id="run-labels-2"></a>labels-2<br><a id="run-labels-3"></a>labels-3 | 2027-01-01 | the panel of the selected game on the LAN list, Mission1, no limits |  | original 1.1 dedicated server 81d884e1922c | a3d4f663 | Matched | the same text: Time Limit: None, Score Limit: None, System: Space, the mode description; listed DM 0/8; joined |
| <a id="run-dr51"></a>dr51<br><a id="run-dr52"></a>dr52<br><a id="run-dr53"></a>dr53 | 2027-01-01 | the panel of the selected game on the LAN list, kill mode, unlimited |  | original 1.1 dedicated server 81d884e1922c | a3d4f663 | Matched | the same text (Time Limit: None, Frag Limit: None, System: Space, the mode description); joined |
| <a id="run-dr31"></a>dr31<br><a id="run-dr32"></a>dr32<br><a id="run-dr33"></a>dr33 | 2027-01-01 | the panel of the selected game on the LAN list, kill limit 2, no time limit |  | original 1.1 dedicated server 81d884e1922c | a3d4f663 | Matched | the same text (Time Limit: None, Frag Limit: 2, System: Space, the mode description); joined |
| <a id="run-dr21"></a>dr21<br><a id="run-dr22"></a>dr22<br><a id="run-dr23"></a>dr23 | 2027-01-01 | the panel of the selected game on the LAN list, time 5 minutes, score limit 2 |  | original 1.1 dedicated server 81d884e1922c | a3d4f663 | Matched | the same text (Time Limit: 5, Score Limit: 20000, System: Space, the mode description); joined |
| <a id="run-dr11"></a>dr11<br><a id="run-dr12"></a>dr12<br><a id="run-dr13"></a>dr13 | 2027-01-01 | the panel of the selected game on the LAN list, score mode, unlimited |  | original 1.1 dedicated server 81d884e1922c | a3d4f663 | Matched | the same text (Time Limit: None, Score Limit: None, System: Space, the mode description); joined |
| <a id="run-m0j1-join5"></a>m0j1-join5<br><a id="run-m0j2-join5"></a>m0j2-join5<br><a id="run-m0j3-join5"></a>m0j3-join5 | 2026-12-29 | select from the LAN list and join, Mission5 |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | listed as DEF 0/8, joined, took a ship |
| <a id="run-m0j1-join3"></a>m0j1-join3<br><a id="run-m0j2-join3"></a>m0j2-join3<br><a id="run-m0j3-join3"></a>m0j3-join3 | 2026-12-29 | select from the LAN list and join, Mission3 |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | listed as UVN 0/8, joined, took a ship |
| <a id="run-m0j1-join2"></a>m0j1-join2<br><a id="run-m0j2-join2"></a>m0j2-join2<br><a id="run-m0j3-join2"></a>m0j3-join2 | 2026-12-29 | select from the LAN list and join, Mission2 |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | listed as TDM 0/8, joined, took a ship |
| <a id="run-jr1-join5"></a>jr1-join5<br><a id="run-jr2-join5"></a>jr2-join5<br><a id="run-jr3-join5"></a>jr3-join5 | 2026-12-29 | select from the LAN list and join, Mission5, seen by a second player |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | listed as DEF 0/8, joined; the second player sees the ship; ours logs a Galaxy initialized |
| <a id="run-jr1-join3"></a>jr1-join3<br><a id="run-jr2-join3"></a>jr2-join3<br><a id="run-jr3-join3"></a>jr3-join3 | 2026-12-29 | select from the LAN list and join, Mission3, seen by a second player |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | listed as UVN 0/8, joined; the second player sees the ship; ours logs a Galaxy initialized |
| <a id="run-jr1-join2"></a>jr1-join2<br><a id="run-jr2-join2"></a>jr2-join2<br><a id="run-jr3-join2"></a>jr3-join2 | 2026-12-29 | select from the LAN list and join, Mission2, seen by a second player |  | original 1.1 dedicated server 81d884e1922c | 53602b3 | Matched | listed as TDM 0/8, joined; the second player sees the ship; ours logs a Galaxy initialized |

## What changed since

- e138b9e The FedStarbase's data, as a ship no player may choose
- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- fd123d7 A ban list of any length is read whole
- LAB-10 is proven on Windows and Linux
