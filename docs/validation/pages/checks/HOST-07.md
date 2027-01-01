# HOST-07: The server browser shows the same as the original, and joining from the list works in all four game types, also with a password; a wrong password is refused alike.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-07

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Advertise every system, game type, password state and finite or unlimited time

**It passes when:** Compare underlying keys and rendered labels, select listing and join the advertised match

## Proof

**Undrawn, not proven the same as drawn:** 18 of the 33 runs listed here flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

All nine maps, and missions 1, 2, 3 and 5, empty lobby (y and z runs, fights-m1-query): the same answers, after missions 3 and 5 were named UVN and DEF as by the original. Time limit 5 and none. Password waits for HOST-11; selecting and joining from the list was done for Mission1 only. Password state: hostname *name and password 1, the same as the original (p5 to p7) 2026-12-29, farm (m0-checks, on 53602b3): joined from the LAN list in missions 2, 3 and 5, three pairs each: listed and joined alike (tools of work/m1-host). Flown again with a proof that does not rest on the joining game's word (jr1 to jr3, m0-checks-proof, new pilot): on both servers a second player sees the ship, and ours logs it initialized; nine pairs. 2027-01-01 (pw1 to pw3, build adfe6be2, drawn): from the LAN list into a server with a password, missions 1, 2, 3 and 5 with the right word: listed, joined and seen by a second player on both, three pairs each; mission 1 with a wrong word: refused with "Disconnected: Incorrect Password" on both, three pairs.

**Finding:** checked

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** adfe6be2

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-pw1-5"></a>pw1-5<br><a id="run-pw2-5"></a>pw2-5<br><a id="run-pw3-5"></a>pw3-5 | 2027-01-01 | join a server with a password from the LAN list, Mission5, right word |  | original 1.1 dedicated server 81d884e1922c | adfe6be2 | Matched | listed as DEF 0/8, joined, took a ship; a second player sees it |
| <a id="run-pw1-3"></a>pw1-3<br><a id="run-pw2-3"></a>pw2-3<br><a id="run-pw3-3"></a>pw3-3 | 2027-01-01 | join a server with a password from the LAN list, Mission3, right word |  | original 1.1 dedicated server 81d884e1922c | adfe6be2 | Matched | listed as UVN 0/8, joined, took a ship; a second player sees it |
| <a id="run-pw1-2"></a>pw1-2<br><a id="run-pw2-2"></a>pw2-2<br><a id="run-pw3-2"></a>pw3-2 | 2027-01-01 | join a server with a password from the LAN list, Mission2, right word |  | original 1.1 dedicated server 81d884e1922c | adfe6be2 | Matched | listed as TDM 0/8, joined, took a ship; a second player sees it |
| <a id="run-pw1-1w"></a>pw1-1w<br><a id="run-pw2-1w"></a>pw2-1w<br><a id="run-pw3-1w"></a>pw3-1w | 2027-01-01 | join a server with a password from the LAN list, Mission1, wrong word |  | original 1.1 dedicated server 81d884e1922c | adfe6be2 | Matched | listed as DM 0/8; refused: Disconnected: Incorrect Password |
| <a id="run-pw1-1"></a>pw1-1<br><a id="run-pw2-1"></a>pw2-1<br><a id="run-pw3-1"></a>pw3-1 | 2027-01-01 | join a server with a password from the LAN list, Mission1, right word |  | original 1.1 dedicated server 81d884e1922c | adfe6be2 | Matched | listed as DM 0/8, joined, took a ship; a second player sees it |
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
