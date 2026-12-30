# Turn a discrepancy into a regression

When ours and the original differ, find the first thing that differs, make a test that fails for it, fix it and fly it
again. The test keeps it from coming back; only the new comparison shows that the fix is right.

## Find the first difference

After the first difference the two games drift apart, so grade no further than that.

1. Name the scene, step, screen and value from the grader's report.
2. Check that it isn't the original's own spread: run the grader with `--scatter`.
3. Look at the messages (`--tap`, then `tools/wire_view.py`) or at [telemetry](telemetry-for-testing.md).
4. Replay one game into both servers and cut at the first lasting difference with
   `tools/compare_battles.py --cut`. See [LAB-05](../validation/pages/checks/LAB-05.md).

## Narrow it

Change one thing at a time until the difference goes away: ship, distance, order, number of players. Keep one case in
which nothing should happen.

## Write it down

In [checks.csv](../validation/checks.csv), set the finding to `seen` with the build it was seen on. What a finding
means for the status is in the [validation README](../validation/README.md#differences).

## Make the test

| The fault is in | Write |
|---|---|
| a rule or a number in the code | a case in a `tests/test_<name>.c` file, using `test_util.h` |
| what a client is sent | a test with a real server, using `test_harness.h` |
| a lab tool or grader | a `tests/test_<name>.py` that ends with `N/N passed` |

Make it fail first, with the old code. A case that is right about the original but not met yet can be marked
`RUN_KNOWN_GAP`: it is reported, doesn't fail the suite, and fails it once it starts to pass.

## Fix and fly again

1. Set the finding to `fixed` with the new build. The check stays `In progress`.
2. Commit, then fly at least three pairs on that build.
3. Set `checked` only when the pairs agree. Add the runs to [runs.csv](../validation/runs.csv).

## An example

The server cut a long player name at 27 letters towards others and 30 towards the server browser. Packet comparisons
showed it, commit `3e06e8f` changed it, and three pairs each of several name lengths then agreed. The record is
[HOST-10](../validation/pages/checks/HOST-10.md), which names `tests/test_gamespy.c`. Its page also shows the next
step of this story: code it rests on has changed since, so it has to be shown again.

## Related

- [What "proven" means](what-proven-means.md)

*Applies to: `tests/` and `docs/validation`.*
