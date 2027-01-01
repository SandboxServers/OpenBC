# Review a behavioral claim

Before you accept a sentence about how the game or the server behaves, find out which kind of statement it is. A true
sentence about our code can be a false one about the original.

## Label the claim

| Label | It rests on | It doesn't show |
|---|---|---|
| Code | what a named function does | that it runs on the path you mean, or that the original does it |
| Test | what a test of ours expects | that the original does it |
| Seen on the original | a run or capture of the original | that it happens every time, or that ours does it |
| Confirmed by comparison | alike runs on both servers, as [What "proven" means](../testing/what-proven-means.md) sets out | cases that weren't flown |
| Inference | reasoning from one of the above | anything by itself |
| Unknown | nothing yet | |

An intention of the original's makers is always inference, unless they recorded it. A difference we keep on purpose is a
**deviation**: it needs an entry in [deliberate differences](../validation/deliberate-differences.md) and never counts
as a match.

## Steps

1. Split the sentence into single claims. "A message is sent", "it reaches the right players" and "it has the same
   effect" are three.
2. Find the check in [checks.csv](../validation/checks.csv) and open its
   [page](../validation/pages/README.md). Read the pass condition, not only the status.
3. Read the runs: both builds, the setup, what differed and whether the event happened at all.
4. Look for evidence against: inconclusive or different runs, and later changes to the code the result rests on.
5. Check the boundary: just below, at and above a limit, and a case where nothing should happen.
6. Name what stays untried: other modes, ships, a late joiner, a bad link.
7. Reword the claim to what's left.

## Example

*"A ship can fire a torpedo every 0.3 seconds."*

- **Code:** `do_game_message` in [server_dispatch.c](../../src/server/server_dispatch.c) stops counting damage when one
  ship's torpedoes come faster than one each 0.3 s on average, or faster than its tubes load, with up to eight at once
  or all its tubes hold. The shot is still passed on to
  the other players.
- **Original:** no such limit is known (DIFF-11, still open).
- **Test:** we found none that expects the figure.
- **Better sentence:** "openbc-server counts torpedo damage for at most one shot every 0.3 s on average from a ship,
  with bursts of eight; this is our own limit, and whether a stock ship can reach it isn't settled."

## Record what you found

A comparison goes in `runs.csv`, whatever came out; see [the validation records](../validation/README.md#working-on-a-check).
After a change to a table, run `python tools/validation.py report` and `python tools/validation.py check`. Never edit
the generated pages.

*Applies to the validation records in `docs/validation`.*
