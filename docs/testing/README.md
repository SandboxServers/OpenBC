# Find the right test

Pick the test by what you want to be able to say afterwards. A passing test of ours shows that the code does what we
meant. Only a comparison, or another proof written down, says anything about the original.

| You want to say | Do this | Needs the game |
|---|---|---|
| "My change breaks nothing we test" | [Run the unit and integration tests](unit-and-integration-tests.md) | no |
| "The server survives hours of fighting" | [Run fights with nobody at the PC](staged-fights.md), then [grade an endurance campaign](endurance.md) | no for bots only |
| "This encounter goes as on the original" | [Compare one reproducible encounter](first-pair.md) | yes |
| "A whole scene matches" | [Compare OpenBC with the original](compare-with-the-original.md) | yes |
| "People saw it across the internet" | [Run a witnessed internet test](human-tests.md) | yes |
| "This fault can't come back unnoticed" | [Turn a discrepancy into a regression](regressions.md) | not for the fixture |
| "This release still does it" | [Confirm claims for a release](release-proof.md) | the lab's recordings |

## Judge what you have

- [How we know a check is true](how-we-know.md): the short version, for a reader from outside
- [What "proven" means](what-proven-means.md)
- [Read the validation records](read-the-validation-records.md)
- [Variation and replication](statistics.md)
- [When headless or accelerated evidence counts](rendering.md)
- [Time alignment and missing observations](clocks.md)
- [Use telemetry in testing](telemetry-for-testing.md)

## Set up and run the machines

- [Build the lab](build-the-lab.md)
- [Run the test farm](test-farm.md)
- [Commission and retire a worker](worker-qualification.md)
- [Diagnose a waiting or silent flight](stuck-job.md)
- [Operate the lab and Mission Control](../operations/README.md)

*Applies to: `tests/`, `tools/` and `docs/validation`.*
