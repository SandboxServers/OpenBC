# HOST-05: Server browser questions in the lobby are answered as by the original. Not tried while readying, at the results or during a reset.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Query basic, info, rules, players and combined status on each lobby transition

**It passes when:** Compare fields, delimiters, identifiers, response parts, version, names and query completion

## Proof

Every question, with keys alone and together, in three pairs (q8 to q10) of the lobby empty, joining and leaving: the same answers. Before the fix ours sent the whole status to anything, numbered every answer 1.1, never split, and listed Dedicated Server always. The states ready, debrief and reset are not flown (HOST-09)

**Finding:** checked

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 2b93227

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | lobby empty, joining and leaving; names short |  | 2b93227 | Matched | All questions of the empty lobby, one client, two of one name, the first gone and all gone answered the same. The long-name state differs: HOST-10 |
| 2026-12-28 | lobby empty, joining and leaving; names short |  | 2b93227 | Matched | All questions of the empty lobby, one client, two of one name, the first gone and all gone answered the same. The long-name state differs: HOST-10 |
| 2026-12-28 | lobby empty, joining and leaving; names short |  | 2b93227 | Matched | All questions of the empty lobby, one client, two of one name, the first gone and all gone answered the same. The long-name state differs: HOST-10 |
