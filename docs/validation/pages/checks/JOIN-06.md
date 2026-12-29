# JOIN-06: Changed and extra files are treated alike; a missing script is refused by ours and let in by the original, which is deliberate to stop cheating.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-06

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Use known incompatible, missing and extra content fixtures

**It passes when:** Compare fail stage, reason, disconnect, no admission and retry with matching files

## Proof

One player in, a second with one change under its scripts (tools/stock_files.py, fights-m1-files), three pairs of each. A changed ship script or hardpoint file: refused alike, the same text. An extra file: let in on both. A hardpoint file missing: the original lets the player in and flying (it compares only files both have), ours refuses. Deliberate, the owner 2026-12-28: the original's way lets a player delete a .pyc and supply a .py unseen. Not tried: a missing file of another folder. Not shown by the extra and missing runs: the rejoin with the file as it was; the original asked no file check of the same address about 45 s after its flying client was ended, and was watched only some 20 s then (the tool took the startup "no game" for an outcome; fixed)

**Finding:** seen

**Test or tool:** tests/test_join_flow.c

**Fixed or seen in:** 4b2a0b3

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | a changed ship script |  | work/m1-host, 4b2a0b3 | Matched | refused with the same text naming the same file; let in once the file is as it was |
| 2026-12-28 | a changed ship script |  | work/m1-host, 4b2a0b3 | Matched | refused with the same text naming the same file; let in once the file is as it was |
| 2026-12-28 | a changed ship script |  | work/m1-host, 4b2a0b3 | Matched | refused with the same text naming the same file; let in once the file is as it was |
| 2026-12-28 | a hardpoint file missing |  | work/m1-host, 4b2a0b3 | Deviation | the original lets the player in, ours refuses |
| 2026-12-28 | a hardpoint file missing |  | work/m1-host, 4b2a0b3 | Deviation | the original lets the player in, ours refuses |
| 2026-12-28 | a hardpoint file missing |  | work/m1-host, 4b2a0b3 | Deviation | the original lets the player in, ours refuses |
| 2026-12-28 | a changed hardpoint file |  | work/m1-host, 4b2a0b3 | Matched | refused with the same text naming the same file; let in once the file is as it was |
| 2026-12-28 | a changed hardpoint file |  | work/m1-host, 4b2a0b3 | Matched | refused with the same text naming the same file; let in once the file is as it was |
| 2026-12-28 | a changed hardpoint file |  | work/m1-host, 4b2a0b3 | Matched | refused with the same text naming the same file; let in once the file is as it was |
| 2026-12-28 | an extra file |  | work/m1-host, 4b2a0b3 | Matched | let in on both |
| 2026-12-28 | an extra file |  | work/m1-host, 4b2a0b3 | Matched | let in on both |
| 2026-12-28 | an extra file |  | work/m1-host, 4b2a0b3 | Matched | let in on both |

## What changed since

- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- e0e4c86 Who did damage and then left is still credited when the ship dies
- b0de579 server.toml is held to the command line's ranges, and a wrong file starts nothing
- 9d1766b A newcomer is not started in a seat whose wreck still burns
