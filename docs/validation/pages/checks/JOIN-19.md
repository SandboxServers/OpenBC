# JOIN-19: A changed game program file is refused alike. A different game version has not been tried.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-19

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Join with another App.pyc and with another game version. Read the client's text

**It passes when:** Match message, name or version in it, text on the screen and the disconnect

## Proof

Another App.pyc: refused alike with the file's name, three pairs (fights-m1-files, app). Another game version: not tried

**Note:** Found by the source audit of 2026-12-27

**Issue:** 220

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | another App.pyc |  | work/m1-host, 4b2a0b3 | Matched | refused with the same text naming the same file; let in once the file is as it was |
| 2026-12-28 | another App.pyc |  | work/m1-host, 4b2a0b3 | Matched | refused with the same text naming the same file; let in once the file is as it was |
| 2026-12-28 | another App.pyc |  | work/m1-host, 4b2a0b3 | Matched | refused with the same text naming the same file; let in once the file is as it was |
