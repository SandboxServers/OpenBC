# HOST-12: The host can remove a player on ours too, and what everyone sees matches the original in three tries each. Those tries are not graded yet.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-12

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Boot in lobby and combat, then rejoin. Check whether bans exist on dedicated

**It passes when:** Compare operator availability, reason, peer notification, persistence and cleanup

## Proof

Bans exist on the original's dedicated server, through banlist.txt (JOIN-13). Ours takes --banlist. Boot by the host: The owner can now type kick NAME into the server (--console), which does what the original host's Boot button does. Scene hostboot, three pairs (fights-m1-hostboot, hb1 to hb3, on 2c001f8): the removed game is told reason 4 and shows round over, the others get the same list and messages and the removed ship counts a death, alike in all six; on coming back ours restores the score (JOIN-22). Not graded: the PC flew six to seven fights beside them. Drawn, 2026-12-31, scene hostboot, three pairs (build-win/fights-life hk1 to hk3, ours 846a6f8e, not graded, nothing closed by it. Flown on pilot 2c7f5ce82c46, not the reference c27bac03724a; c27 adds only a ping word, a charge order and tractor logging, none used by this scene (evidence engineering, 31 December)): the booted game gets reason 4 and shows round over, the other player is told the same message types in the same order and drops the name, the booted ship counts a death, coming again works, no crash. The name leaves the list 0.3 s after the lab's order on the original and 0.9 s on ours (3 of 3, cause not looked into). The returner's row shows its earlier death on ours and 0 on the original (DIFF-01). 2 January, boot in combat, drawn (farm/host12drawn hd1, hd3, hd44; original 81d884e1922c, ours 9fa86504; hd2 void, Beta got no ship): read by evidence engineering with the two other pairs' originals as spread: the boot is alike; only "join Beta" differs, 4 of 4 readings: the returner keeps the score under the new number and Alpha is told it twice (DIFF-01, read in source by flight forensics). Boot in the lobby: still to read, two messages there are not yet named.

**Finding:** fixed

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 2c001f8

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-hostboot-hb1"></a>hostboot-hb1<br><a id="run-hostboot-hb2"></a>hostboot-hb2<br><a id="run-hostboot-hb3"></a>hostboot-hb3 | 2026-12-29 | host removes a player | hostboot 1 d3a910e4 | 81d884e1922c | work-host-boot-2c001f8a 0d921be6caac | Inconclusive | removal looks the same on both; on coming back ours restores the score; not graded, the PC was busy |
