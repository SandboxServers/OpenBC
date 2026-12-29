# JOIN-20: A changed multiplayer script: the original offers its own copy with OK and Cancel, ours refuses, which is deliberate because we ship no game files.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-20

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Join with one changed file in Scripts/Multiplayer. Say OK, then join again and say Cancel

**It passes when:** Match question, files sent, answers, reload, admission; for Cancel the clean return

## Proof

A changed file in Scripts/Multiplayer (tools/stock_files.py), the original host and client, three runs of each button (fights-m1-answer2, ok1 to ok3 and no1 to no3), after three pairs with the box left unanswered (fights-m1-files2). The original sends the player its own copy (0x25) and asks OK or Cancel, and does not let them in while unanswered (watched 30 s). OK: the client writes the file and is flying about 1 s later with no second check; a later join is asked nothing. Cancel: disconnected, nothing written, asked again at the next join (from another address). The browser counts the unanswered one as a player. Ours refuses with 0x22 naming the file, as for any other file; deliberate, the owner 2026-12-28: we ship no game files to offer. Unchanged and extra-file clients still get in (fights-m1-files2/ex1-ours; tests/test_stock_checksums.c judges the recorded stock answer)

**Finding:** seen

**Note:** Found by the source audit of 2026-12-27

**Fixed or seen in:** 1518bdb

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | a changed file in Scripts/Multiplayer |  | work/m1-host, refusal of 0xFF (likely c7d3d8c) | Deviation | refused with 0x22 naming the file, where the original sends its own copy and holds the player out; let in once the file is as it was |
| 2026-12-28 | a changed file in Scripts/Multiplayer |  | work/m1-host, refusal of 0xFF (likely c7d3d8c) | Deviation | refused with 0x22 naming the file, where the original sends its own copy and holds the player out; let in once the file is as it was |
| 2026-12-28 | a changed file in Scripts/Multiplayer |  | work/m1-host, refusal of 0xFF (likely c7d3d8c) | Deviation | refused with 0x22 naming the file, where the original sends its own copy and holds the player out; let in once the file is as it was |

## What changed since

- e0e4c86 Who did damage and then left is still credited when the ship dies
- b0de579 server.toml is held to the command line's ranges, and a wrong file starts nothing
- 9d1766b A newcomer is not started in a seat whose wreck still burns
- 2c001f8 Host removal: the order "boot NAME" on both hosts, and the scene hostboot (HOST-12)
