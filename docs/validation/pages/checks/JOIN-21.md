# JOIN-21: A player whose torpedo destroys a ship after they leave or are cut off keeps the kill, on both. After a clean quit the points match too; after a cut-off they are not graded yet.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-21

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Launch a slow torpedo, leave, and let another player take the seat before it hits. Repeat with a clean quit and a timeout

**It passes when:** Connection, player number, place in the match and ship each end when they do on the original: who gets the kill, the score rows and what becomes of the torpedo

## Proof

**Undrawn, not proven the same as drawn:** 8 of the 24 runs listed here (scene torpedokill, torpedokilldrop, torpedokillteam) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

In three pairs the original gave a returning player number 4 and ours 3 again, while the ship kept its ID on both. The torpedo case, scene torpedokill 4 (work/m1-host), Shuttle shot from behind, the shooter quitting with the killing salvo in the air, three pairs (fights-m1-torpedo, tk4 to tk6): the original counts one kill and 468 to 473 points to the player who left, ours no kill and 194; recorded on the wire (tk8): the original's score message and explosion name their number 3. Ours keeps the number with the torpedo (764301e, tests in test_self_destruct and test_late_join; returning under the same name takes it along, JOIN-22). Not flown: a shooter who is cut off, a return before the hit on the original. After the fix: ours counts the kill in three flights of torpedokill 4 (tf1 to tf3, 404 to 456 points). In a team game (scene torpedokillteam, Mission2, three pairs tt1 to tt3 on 805fe2c) players', teams' kills and points are the same on both, but for one point (403 against 404); scene 1 allows none, so tt2 and tt3 stand as Inconclusive. Scene 2 allows one point: three new pairs (tv1 to tv3) all MATCHED, the original's own points running from 403 to 443. A shooter cut off with the killing salvo in the air (scene torpedokilldrop 4 and 5, td1 to td3, te1 to te3, tg4): both servers credit the kill in every flight; ours 403 or 404 points, the original 403 to 498. A hit counts at full strength on the shield and again on what gets through, so a sliver of shield left for the third torpedo adds about 55 points: seen on ours (tf2, 456), inferred for the original, which logs no hits. No graded match: two originals of scene 5 count, three are needed Points in scene torpedokill (30 December, combat): the original gives Beta 404 or so in some runs and 440 to 473 in others; ours gives 403 to 407. A logged original's low run counts exactly what ours counts; a high one counts part of the killing hit's leftover twice (original-defects.md). Ours does not copy that (DIFF-22, proposed). Drawn, 2026-12-31, scene torpedokilldrop, three pairs (build-win/fights-life hk1 to hk3, ours 846a6f8e, not graded, nothing closed by it. Flown on pilot 2c7f5ce82c46, not the reference c27bac03724a; c27 adds only a ping word, a charge order and tractor logging, none used by this scene (evidence engineering, 31 December)): the cut-off shooter keeps the kill on both, the kill and death rows are equal; its points are 471, 471 and 404 on the original and 407, 404 and 404 on ours. 31 December, flight forensics, main 7d944151, drawn (killdrop and seat). Line cut: td1, td5, tdb8 MATCHED, tdb9 DIFFERENT (points 401 ours, 404 original). Seat taken: ts1, ts3, tsb4 alike in kill, deaths and credit, points 403 ours and 404 original, graded DIFFERENT (the scene has no tolerance). Not comparable, ours' player having been told its lowered shields and the original's not: td2, td3, td4, td6, tdb7, ts2, tsb5.

**Finding:** fixed

**Note:** Astra's review of 6683ce6

**Issue:** 244

**Fixed or seen in:** 805fe2c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-torpedokillteam-VO2-JOIN-21"></a>torpedokillteam-VO2-JOIN-21<br><a id="run-torpedokillteam-VO3-JOIN-21"></a>torpedokillteam-VO3-JOIN-21 | 2027-01-02 | kill in teams, screening | torpedokillteam 2 4f3b05f8 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Matched | matched, screening |
| <a id="run-torpedokillteam-VO1-JOIN-21"></a>torpedokillteam-VO1-JOIN-21 | 2027-01-02 | kill in teams, screening | torpedokillteam 2 4f3b05f8 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Inconclusive | screening |
| <a id="run-torpedokilldrop-VN3-JOIN-21"></a>torpedokilldrop-VN3-JOIN-21 | 2027-01-02 | kill, the killer gone, screening | torpedokilldrop 5 69fba789 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Matched | matched, screening |
| <a id="run-torpedokilldrop-VN1-JOIN-21"></a>torpedokilldrop-VN1-JOIN-21<br><a id="run-torpedokilldrop-VN2-JOIN-21"></a>torpedokilldrop-VN2-JOIN-21 | 2027-01-02 | kill, the killer gone, screening | torpedokilldrop 5 69fba789 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Inconclusive | points 401 ours, 404 or 407 original |
| <a id="run-m9x1-torpedokill"></a>m9x1-torpedokill<br><a id="run-m9x2-torpedokill"></a>m9x2-torpedokill | 2026-12-30 | the shooter quits with the killing salvo in the air | torpedokill 4 b869c286 | original 1.1 dedicated server 81d884e1922c | 90347311 b7ada94630d5 | Matched | Kill, deaths and kill count to the departed shooter on both; the shooter's points 404 on ours, 401 to 468 over six originals. |
| <a id="run-torpedokillteam-tv1"></a>torpedokillteam-tv1<br><a id="run-torpedokillteam-tv2"></a>torpedokillteam-tv2<br><a id="run-torpedokillteam-tv3"></a>torpedokillteam-tv3 | 2026-12-29 | shooter quits, team game | torpedokillteam 2 4f3b05f8 | 81d884e1922c | work-torpedo-tolerance-5e662f9 00e8d591a011 | Matched | the kill and the points count for the player who left, and for their team, on both; the points lie within the original's own 403 to 443 |
| <a id="run-torpedokillteam-tt2"></a>torpedokillteam-tt2<br><a id="run-torpedokillteam-tt3"></a>torpedokillteam-tt3 | 2026-12-29 | shooter quits, team game | torpedokillteam 1 0dbeda07 | 81d884e1922c | work-torpedo-credit-805fe2c 790de5762555 | Inconclusive | the kill and the points count for the player who left, and for their team, on both; the points differ by at most one |
| <a id="run-torpedokillteam-tt1"></a>torpedokillteam-tt1 | 2026-12-29 | shooter quits, team game | torpedokillteam 1 0dbeda07 | 81d884e1922c | work-torpedo-credit-805fe2c 790de5762555 | Matched | the kill and the points count for the player who left, and for their team, on both; the points differ by at most one |
| <a id="run-torpedokilldrop-tg4"></a>torpedokilldrop-tg4 | 2026-12-29 | shooter cut off | torpedokilldrop 5 69fba789 | 81d884e1922c | work-torpedo-drop-2ad8415 00e8d591a011 | Inconclusive | the kill counts for the player who was cut off, on both; 404 points on both; does not count: the original flew beside 8 other fights and halted 1061 ms |
| <a id="run-torpedokilldrop-te3"></a>torpedokilldrop-te3 | 2026-12-29 | shooter cut off | torpedokilldrop 5 69fba789 | 81d884e1922c | work-torpedo-drop-2ad8415 00e8d591a011 | Inconclusive | the kill counts for the player who was cut off, on both; 403 on ours, 404 on the original; does not count: ours flew beside 8 other fights and halted 1106 ms |
| <a id="run-torpedokilldrop-te2"></a>torpedokilldrop-te2 | 2026-12-29 | shooter cut off | torpedokilldrop 5 69fba789 | 81d884e1922c | work-torpedo-drop-2ad8415 00e8d591a011 | Inconclusive | the kill counts for the player who was cut off, on both; 404 points on both; does not count: a game of the original's crashed |
| <a id="run-torpedokilldrop-te1"></a>torpedokilldrop-te1 | 2026-12-29 | shooter cut off | torpedokilldrop 5 69fba789 | 81d884e1922c | work-torpedo-drop-2ad8415 00e8d591a011 | Inconclusive | the kill counts for the player who was cut off, on both; 404 points on ours, 403 on the original; no verdict: a third original that counts is missing |
| <a id="run-torpedokilldrop-td3"></a>torpedokilldrop-td3 | 2026-12-29 | shooter cut off | torpedokilldrop 4 766935a5 | 81d884e1922c | work-torpedo-drop-91e1a91 00e8d591a011 | Inconclusive | the kill counts for the player who was cut off, on both; ours 403 points, inside the original's 403 to 498, seen once there: the grader says inconclusive |
| <a id="run-torpedokilldrop-td2"></a>torpedokilldrop-td2 | 2026-12-29 | shooter cut off | torpedokilldrop 4 766935a5 | 81d884e1922c | work-torpedo-drop-91e1a91 00e8d591a011 | Inconclusive | the kill counts for the player who was cut off, on both; ours 404 points, the original 473: the grader says different; the original's own points run from 403 to 498 |
| <a id="run-torpedokilldrop-td1"></a>torpedokilldrop-td1 | 2026-12-29 | shooter cut off | torpedokilldrop 4 766935a5 | 81d884e1922c | work-torpedo-drop-91e1a91 00e8d591a011 | Inconclusive | the kill counts for the player who was cut off, on both; ours 404 points, the original 403: scene 4 allows no difference, and the grader, with the originals at 403, 473 and 498, says different |
| <a id="run-torpedokill-tk5"></a>torpedokill-tk5<br><a id="run-torpedokill-tk6"></a>torpedokill-tk6 | 2026-12-29 | shooter quits, torpedo kills | torpedokill 4 b869c286 | 81d884e1922c | work-m1-host-d39051a 65a6c50d4529 | Different | the original counts the kill and the points to the player who left, ours gives them to nobody |
| <a id="run-torpedokill-tk4"></a>torpedokill-tk4 | 2026-12-29 | shooter quits, torpedo kills | torpedokill 4 b869c286 | 81d884e1922c | work-m1-host-e0b5fe9 44bcf8334eb3 | Different | the original counts the kill and the points to the player who left, ours gives them to nobody |
