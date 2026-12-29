# JOIN-21: A player whose torpedo destroys a ship after they leave or are cut off keeps the kill, on both. After a clean quit the points match too; after a cut-off they are not graded yet.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-21

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Launch a slow torpedo, leave, and let another player take the seat before it hits. Repeat with a clean quit and a timeout

**It passes when:** Connection, player number, place in the match and ship each end when they do on the original: who gets the kill, the score rows and what becomes of the torpedo

## Proof

In three pairs the original gave a returning player number 4 and ours 3 again, while the ship kept its ID on both. The torpedo case, scene torpedokill 4 (work/m1-host), Shuttle shot from behind, the shooter quitting with the killing salvo in the air, three pairs (fights-m1-torpedo, tk4 to tk6): the original counts one kill and 468 to 473 points to the player who left, ours no kill and 194; recorded on the wire (tk8): the original's score message and explosion name their number 3. Ours keeps the number with the torpedo (764301e, tests in test_self_destruct and test_late_join; returning under the same name takes it along, JOIN-22). Not flown: a shooter who is cut off, a return before the hit on the original. After the fix: ours counts the kill in three flights of torpedokill 4 (tf1 to tf3, 404 to 456 points). In a team game (scene torpedokillteam, Mission2, three pairs tt1 to tt3 on 805fe2c) players', teams' kills and points are the same on both, but for one point (403 against 404); scene 1 allows none, so tt2 and tt3 stand as Inconclusive. Scene 2 allows one point: three new pairs (tv1 to tv3) all MATCHED, the original's own points running from 403 to 443. A shooter cut off with the killing salvo in the air (scene torpedokilldrop 4 and 5, td1 to td3, te1 to te3, tg4): both servers credit the kill in every flight; ours 403 or 404 points, the original 403 to 498. A hit counts at full strength on the shield and again on what gets through, so a sliver of shield left for the third torpedo adds about 55 points: seen on ours (tf2, 456), inferred for the original, which logs no hits. No graded match: two originals of scene 5 count, three are needed

**Finding:** fixed

**Note:** Astra's review of 6683ce6

**Issue:** 244

**Fixed or seen in:** 805fe2c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-29 | shooter quits, team game | torpedokillteam 2 4f3b05f8 | work-torpedo-tolerance-5e662f9 00e8d591a011 | Matched | the kill and the points count for the player who left, and for their team, on both; the points lie within the original's own 403 to 443 |
| 2026-12-29 | shooter quits, team game | torpedokillteam 2 4f3b05f8 | work-torpedo-tolerance-5e662f9 00e8d591a011 | Matched | the kill and the points count for the player who left, and for their team, on both; the points lie within the original's own 403 to 443 |
| 2026-12-29 | shooter quits, team game | torpedokillteam 2 4f3b05f8 | work-torpedo-tolerance-5e662f9 00e8d591a011 | Matched | the kill and the points count for the player who left, and for their team, on both; the points lie within the original's own 403 to 443 |
| 2026-12-29 | shooter quits, team game | torpedokillteam 1 0dbeda07 | work-torpedo-credit-805fe2c 790de5762555 | Inconclusive | the kill and the points count for the player who left, and for their team, on both; the points differ by at most one |
| 2026-12-29 | shooter quits, team game | torpedokillteam 1 0dbeda07 | work-torpedo-credit-805fe2c 790de5762555 | Inconclusive | the kill and the points count for the player who left, and for their team, on both; the points differ by at most one |
| 2026-12-29 | shooter quits, team game | torpedokillteam 1 0dbeda07 | work-torpedo-credit-805fe2c 790de5762555 | Matched | the kill and the points count for the player who left, and for their team, on both; the points differ by at most one |
| 2026-12-29 | shooter cut off | torpedokilldrop 5 69fba789 | work-torpedo-drop-2ad8415 00e8d591a011 | Inconclusive | the kill counts for the player who was cut off, on both; 404 points on both; does not count: the original flew beside 8 other fights and halted 1061 ms |
| 2026-12-29 | shooter cut off | torpedokilldrop 5 69fba789 | work-torpedo-drop-2ad8415 00e8d591a011 | Inconclusive | the kill counts for the player who was cut off, on both; 403 on ours, 404 on the original; does not count: ours flew beside 8 other fights and halted 1106 ms |
| 2026-12-29 | shooter cut off | torpedokilldrop 5 69fba789 | work-torpedo-drop-2ad8415 00e8d591a011 | Inconclusive | the kill counts for the player who was cut off, on both; 404 points on both; does not count: a game of the original's crashed |
| 2026-12-29 | shooter cut off | torpedokilldrop 5 69fba789 | work-torpedo-drop-2ad8415 00e8d591a011 | Inconclusive | the kill counts for the player who was cut off, on both; 404 points on ours, 403 on the original; no verdict: a third original that counts is missing |
| 2026-12-29 | shooter cut off | torpedokilldrop 4 766935a5 | work-torpedo-drop-91e1a91 00e8d591a011 | Inconclusive | the kill counts for the player who was cut off, on both; ours 403 points, inside the original's 403 to 498, seen once there: the grader says inconclusive |
| 2026-12-29 | shooter cut off | torpedokilldrop 4 766935a5 | work-torpedo-drop-91e1a91 00e8d591a011 | Inconclusive | the kill counts for the player who was cut off, on both; ours 404 points, the original 473: the grader says different; the original's own points run from 403 to 498 |
| 2026-12-29 | shooter cut off | torpedokilldrop 4 766935a5 | work-torpedo-drop-91e1a91 00e8d591a011 | Inconclusive | the kill counts for the player who was cut off, on both; ours 404 points, the original 403: scene 4 allows no difference, and the grader, with the originals at 403, 473 and 498, says different |
| 2026-12-29 | shooter quits, torpedo kills | torpedokill 4 b869c286 | work-m1-host-d39051a 65a6c50d4529 | Different | the original counts the kill and the points to the player who left, ours gives them to nobody |
| 2026-12-29 | shooter quits, torpedo kills | torpedokill 4 b869c286 | work-m1-host-d39051a 65a6c50d4529 | Different | the original counts the kill and the points to the player who left, ours gives them to nobody |
| 2026-12-29 | shooter quits, torpedo kills | torpedokill 4 b869c286 | work-m1-host-e0b5fe9 44bcf8334eb3 | Different | the original counts the kill and the points to the player who left, ours gives them to nobody |
