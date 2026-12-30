# Read the dashboard

Mission Control shows what each source said last, and how old that is. An empty or green panel is only as good as the
age beside it.

## Alarms

| Kind | Means |
|---|---|
| you | only the owner can move it on |
| broken | something isn't doing what it should |
| watch | not wrong yet |

## When something counts as old or wrong

| Alarm | Rule |
|---|---|
| A source is stale | not read for longer than its own limit, 120 s unless it sets another |
| The machines' figures stand still | the scheduler wrote nothing for over 120 s. Flights may still be flying |
| A machine is not heard from | no word for over 180 s |
| Most fights on a machine fail | at least 4 ended in the last hour and more than half failed |
| A flight runs far too long | over three times its usual time, and over 10 minutes |
| Low disk | under 15 GB on a test machine, under 100 GB on this PC |
| The telemetry store | stopped, over its ceiling, less than 24 hours of room, or over 90 % of its ceiling |

"Usual time" is the median of the last nine good, unmodded flights of that scene on that server.

## Know the denominator

- A share of checks closed counts `Matched`, `Proven`, `Excluded` and `Deviation`. It is not a share of the game, and
  not a share that matches the original. See [What "proven" means](../testing/what-proven-means.md).
- The progress view reads the records of the newest collected pull-request branch, which can be ahead of `main`.
- A fight count includes only what the page knows of. A flight made by hand in a terminal may be missing.
- A rate of broken flights is about flights that ended, not about flights still in the air.

## What a healthy worker proves

That it was heard from recently. It doesn't prove that it takes jobs, that it is trusted, or that its results count.
Read `waits` for why it has nothing to do, and see [Commission and retire a worker](../testing/worker-qualification.md).

## When a panel looks wrong

1. Read the age.
2. Check the source it names: the scheduler's `status.json`, the recordings, `git`, the store.
3. See [Diagnose a waiting or silent flight](../testing/stuck-job.md).

*Applies to: `tools/mission_control/`.*
