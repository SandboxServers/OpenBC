# HOST-05: Server browser questions in the lobby are answered as by the original. Not tried while readying, at the results or during a reset.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Query basic, info, rules, players and combined status on each lobby transition

**It passes when:** Compare fields, delimiters, identifiers, response parts, version, names and query completion

## Proof

Every question, with keys alone and together, in three pairs (q8 to q10) of the lobby empty, joining and leaving: the same answers. Before the fix ours sent the whole status to anything, numbered every answer 1.1, never split, and listed Dedicated Server always. The states ready, debrief and reset are not flown (HOST-09)

**Finding:** checked

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 2b93227

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-q10-status"></a>q10-status<br><a id="run-q8-status"></a>q8-status<br><a id="run-q9-status"></a>q9-status | 2026-12-28 | lobby empty, joining and leaving; names short |  | original 1.1 dedicated server 81d884e1922c | 2b93227 | Matched | All questions of the empty lobby, one client, two of one name, the first gone and all gone answered the same. The long-name state differs: HOST-10 |
