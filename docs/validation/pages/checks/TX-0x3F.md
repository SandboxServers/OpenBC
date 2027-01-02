# TX-0x3F: Joiners are sent the scores as by the original; ours also tells a returning player's kept score, on purpose (DIFF-01).

[All checks](../README.md) > [OpenBC wire inventory](../categories/openbc-wire-inventory.md) > TX-0x3F

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but we can't confirm it on the current build.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** SCORE_INIT_MESSAGE — correlate 0x3F with stock captures and the dispatcher or mission script

**It passes when:** Verify actual direction, framing, routing, values, timing and resulting state. Document absent cases without emitting synthetic events into stock clients

## Proof

Build 8856b4d8 against the original 81d884e1922c, farm with --tap, 2 January 2027, msg-rows11, scenes late (Mission1, 0x37, 17 bytes) and latejoin2 (Mission2, 0x3F, 18 bytes with the team), three pairs each, all reliable. At a player's first join both send the joiner the same entries with the same numbers (deaths 1 after a self-destruct), and at the return the same entries for those who were in before; kill scores in them 930 to 977 on the original and 964 to 969 on ours. Ours alone: for the one who comes back, the kept score goes under their new number, to them and to those already in (to the other player twice, the same bytes). That is DIFF-01: the original starts a returner at nothing.

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** 8856b4d8
