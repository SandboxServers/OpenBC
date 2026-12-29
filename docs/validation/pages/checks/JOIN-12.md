# JOIN-12: Leaving and losing the host end alike. A player straight back makes the original wait or harms it; ours takes them at once.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-12

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Lose host or one client during combat and reconnect after timeout

**It passes when:** Match disconnect cause, roster removal, remaining game and clean return

## Proof

Leaving is as on the original in three pairs of late (c-): explosion, death and the number free again. Only the old score, given back on purpose, differs (JOIN-22). The original leaves a player from the same address waiting about 15 s after they left, OpenBC takes them at once. Losing the host is not tried yet. Losing the host: in three pairs (d2 to d4, tools/stock_door.py) both clients end the same way on both servers within a second (status 4, boot reason 0, round over). Back from the same address. A real game joining through the menus says a new connect key each time (six connects, six keys, fights-m1-menukey), a lab game started with -Client says 38 almost always (2,976 of 2,977 recorded connects). Same key (replayed clients, tools/stock_again.py, three pairs at each of 3, 8, 12 and 18 s, fights-m1-again): the original lets one who asks sooner than 15 s in at 15 s, ours at once. Through the menus, same game (tools/stock_join.py --again, three pairs): back after 16 s both let them in within a second (fights-m1-menutime); asked again after about 5 s (nine runs: fights-m1-menufast, and fights-m1-border w10 and w13, which were meant to wait and did not) the original fails the return in 6, mostly with bogus entries in its player list and a crash of the returning game; 3 got in, after 7, 15 and 27 s. After 10 s none of three got in (fights-m1-border v10), after 13 s one of three, after 67 s (v13). Ours took them at once in the three tried at 5 s. Ours taking them at once is not decided (DIFF-10). The same-key runs at 3 and 8 s on the original were flown again with a tool that demands the mission's settings (fix/copilot-237, bac50e4): 3 pairs of 3 and 8 s, in at 15.2 to 15.3 s (fights-m1-again2)

**Finding:** checked

**Test or tool:** tests/test_join_flow.c

**Issue:** 216

**Fixed or seen in:** 884d789

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | back through the menus after 5 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | got in after 7 s, player list clean |
| 2026-12-28 | back through the menus after 5 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | the returning game crashed |
| 2026-12-28 | back through the menus after 5 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | did not get in |
| 2026-12-28 | back through the menus after 5 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | got in after 15 s |
| 2026-12-28 | back through the menus after 5 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | the returning game crashed |
| 2026-12-28 | back through the menus after 5 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | the returning game crashed |
| 2026-12-28 | back through the menus after 13 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | the returning game crashed |
| 2026-12-28 | back through the menus after 13 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | the returning game crashed |
| 2026-12-28 | back through the menus after 13 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | got in after 67 s |
| 2026-12-28 | back through the menus after 10 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | did not get in |
| 2026-12-28 | back through the menus after 10 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | the returning game crashed |
| 2026-12-28 | back through the menus after 10 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | did not get in |
| 2026-12-28 | back through the menus after 16 s |  | work/m1-host, c608cce (flown from the tree before it) | Matched | both let in within a second |
| 2026-12-28 | back through the menus after 16 s |  | work/m1-host, c608cce (flown from the tree before it) | Matched | both let in within a second |
| 2026-12-28 | back through the menus after 16 s |  | work/m1-host, c608cce (flown from the tree before it) | Matched | both let in within a second |
| 2026-12-28 | back through the menus after 5 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | on the original bogus entries in the player list and the returning game crashed; ours lets in at once |
| 2026-12-28 | back through the menus after 5 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | on the original bogus entries in the player list and the return got in after 27 s; ours lets in at once |
| 2026-12-28 | back through the menus after 5 s |  | work/m1-host, c608cce (flown from the tree before it) | Different | on the original bogus entries in the player list and the returning game crashed; ours lets in at once |
| 2026-12-28 | back after 8 s, same key |  | work/m1-host, c608cce (flown from the tree before it) | Different | the original lets in at 15 s, ours at once |
| 2026-12-28 | back after 8 s, same key |  | work/m1-host, c608cce (flown from the tree before it) | Different | the original lets in at 15 s, ours at once |
| 2026-12-28 | back after 8 s, same key |  | work/m1-host, c608cce (flown from the tree before it) | Different | the original lets in at 15 s, ours at once |
| 2026-12-28 | back after 3 s, same key |  | work/m1-host, c608cce (flown from the tree before it) | Different | the original lets in at 15 s, ours at once |
| 2026-12-28 | back after 3 s, same key |  | work/m1-host, c608cce (flown from the tree before it) | Different | the original lets in at 15 s, ours at once |
| 2026-12-28 | back after 3 s, same key |  | work/m1-host, c608cce (flown from the tree before it) | Different | the original lets in at 15 s, ours at once |
| 2026-12-28 | back after 18 s, same key |  | work/m1-host, c608cce (flown from the tree before it) | Matched | both let in at once |
| 2026-12-28 | back after 18 s, same key |  | work/m1-host, c608cce (flown from the tree before it) | Matched | both let in at once |
| 2026-12-28 | back after 18 s, same key |  | work/m1-host, c608cce (flown from the tree before it) | Matched | both let in at once |
| 2026-12-28 | back after 12 s, same key |  | work/m1-host, c608cce (flown from the tree before it) | Different | the original lets in at 15 s, ours at once |
| 2026-12-28 | back after 12 s, same key |  | work/m1-host, c608cce (flown from the tree before it) | Different | the original lets in at 15 s, ours at once |
| 2026-12-28 | back after 12 s, same key |  | work/m1-host, c608cce (flown from the tree before it) | Different | the original lets in at 15 s, ours at once |
| 2026-12-27 | a player quits and comes back | late 1 e1ad5314 | 62465f8 with the port helper (bin18) | Different | Beta stays on the list after leaving, and comes back as number 3 instead of 4 |
| 2026-12-27 | a player quits and comes back | late 1 e1ad5314 | 62465f8 with the port helper (bin18) | Different | Beta stays on the list after leaving, and comes back as number 3 instead of 4 |
| 2026-12-27 | a player quits and comes back | late 1 e1ad5314 | 62465f8 with the port helper (bin18) | Different | Beta stays on the list after leaving, and comes back as number 3 instead of 4 |
| 2026-12-27 | late | late 2 f6b5ccd9 | 96867fb (m0) 620b82e57ba1 | Different | Leaving and everything else as on the original. Only the return differs: OpenBC gives the player their old score back, on purpose (JOIN-22) |
| 2026-12-27 | late | late 2 f6b5ccd9 | 96867fb (m0) 620b82e57ba1 | Different | Leaving and everything else as on the original. Only the return differs: OpenBC gives the player their old score back, on purpose (JOIN-22) |
| 2026-12-27 | late | late 2 f6b5ccd9 | 96867fb (m0) 620b82e57ba1 | Different | Leaving and everything else as on the original. Only the return differs: OpenBC gives the player their old score back, on purpose (JOIN-22) |
| 2026-12-27 | a player quits and comes back; no host loss |  | fe7caec (bin17) | Different | 11 of 13 steps the same. On ours the leaver stays on the list, the ship vanishes without an explosion or a death, and the number is used again |
| 2026-12-27 |  | late 2 f6b5ccd9 | 884d789 (bin27) | Different | 13 steps, the first that differs is 'join Beta'. Only the return differs: OpenBC gives the player their old score back, on purpose (JOIN-22) |
| 2026-12-27 |  | late 2 f6b5ccd9 | 884d789 (bin27) | Different | 13 steps, the first that differs is 'join Beta'. Only the return differs: OpenBC gives the player their old score back, on purpose (JOIN-22) |
| 2026-12-27 |  | late 2 f6b5ccd9 | 884d789 (bin27) | Different | 13 steps, the first that differs is 'join Beta'. Only the return differs: OpenBC gives the player their old score back, on purpose (JOIN-22) |
