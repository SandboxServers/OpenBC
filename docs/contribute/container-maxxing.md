# What parallel Codex tasks bought OpenBC

Five historical fixes took **6 minutes 15 seconds** to reach a passing local build with parallel drafts and individual
reviews. Running the same jobs one at a time took **19 minutes 17 seconds**. A single session retained context across
the five fixes and earned the best blind review. Every submission still missed a repair bug on the Shuttle.

**Proposal for maintainers.** Try parallel drafting on a small batch of independent regression tests. Give one
person responsibility for the combined change. Keep the usual [review and merge requirements](review.md). Measure
the maintainer's time through acceptance before expanding the trial.

## What we compared

“Container maxxing” meant starting several Codex Cloud sessions on one pinned OpenBC revision. Each session read
the code and returned proposed edits as text. A local coordinator applied the edits, built the server and ran the
tests. The Cloud checkout was read-only in our capacity check.

| Workflow | Time through local checks | Issues fully met in blind review |
|---|---:|---:|
| A · Five parallel Sol drafts, each reviewed by Astra | 6m 15s | 3 of 5 |
| B · Same draft and review pairs, one pair at a time | 19m 17s | 1 of 5 |
| C · One Astra session, five turns with self-review | 15m 11s | 4 of 5 |

Sol means GPT-6.2 Sol at low reasoning effort. Astra means GPT-6.3 Astra at high effort. A and B isolate scheduling
most closely. C changes the model, context reuse and review process together. A reached the local test milestone
3.08 times as fast as B and 2.43 times as fast as C. The [trial record](container-maxxing-evidence.md) gives the
commits, tests, timings and limits.

## How much of the weekly allowance did we use?

Across the full evaluation, the usage meter on one **OpenAI Pro Lite** subscription rose from **0% to 9% of the
weekly limit**. That includes the pilot, both Wave 1 runs, the Wave 2 prototype and the controlled replay.
During the replay alone, including blind review, the meter went from 6% to 9%. These are account-wide readings.
The [usage record](container-maxxing-evidence.md#weekly-usage) explains what we can attribute to the experiment.

## What the passing tests missed

All three candidates passed 32 suites and five focused checks on macOS. The repair check used an Akira. A fresh
reviewer noticed that the Shuttle has two repair entries. The server selected the first, which had no network ID.
We tried all 16 ship classes. Every candidate finished the Shuttle's repairs without telling the client, and every
candidate sent both expected notifications on the other 15 classes.

The approaches also missed different things. A accepted an empty initial packet as a join. B delayed shield
recovery when a simulation tick crossed the deadline. C handled both cases but forwarded repair notifications
that only the host should send. These results describe the historical submissions. They make no claim about
current server behaviour.

## Where the workflow fits

| For this kind of change | Suggested division of work |
|---|---|
| Independent tests, fixture audits and small fixes | Pin one revision. Assign one observable failure per task. Show that each new test catches it. |
| Shared protocol, loader or configuration work | Agree on the interface and ownership first. Keep one integration owner. Review the full change with its callers and fixtures. |
| Claims about the original game | Use the [comparison process](../testing/compare-with-the-original.md). A local regression test alone cannot settle the claim. |

In the earlier plugin prototype, individual reviews missed three problems that became clear in the combined diff.
That experience is why the proposed trial includes a final review of interactions and a second test fixture chosen
independently of the author.

## Questions for the next batch

1. Which three to five issues can proceed without two authors changing the same interface?
2. Who will own the integration and write at least one check the authors haven't seen?
3. Does the gain survive review, cross-platform builds and rework? Record both elapsed time to acceptance and
   hands-on maintainer minutes. Track changes requested and defects found after the first green build.

This was one run per workflow in a fixed order. Cloud totals include startup and response delivery. Token counters
were unusable. We cannot estimate cost savings, time to merge or a general speedup from this sample.

*Applies to the OpenBC experiments of 31 December 2026, Central time. This is a discussion proposal.*
