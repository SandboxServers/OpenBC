# What parallel Codex tasks bought OpenBC

Five historical fixes took **6 minutes 15 seconds** to reach a passing local build with parallel drafts and individual
reviews. Running the same jobs one at a time took **19 minutes 17 seconds**. A single session retained context across
the five fixes and earned the best blind review. Every submission still missed a repair bug on the Shuttle.

**Should we try this on three to five independent regression tests?** The parallel run saved about 13 minutes
before review of the combined change. We don't know how much of that time survives corrections or how much work
falls on the maintainer. The [six experimental branches](container-maxxing-evidence.md) preserve the results,
including the missed cases. None is proposed for merge.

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

In [Wave 1](container-maxxing-evidence.md#wave-0-and-wave-1), Sol and Astra each caught 9 of 11 hand-picked
faults. They missed different respawn cases. In [Wave 2](container-maxxing-evidence.md#wave-2), review of the
combined plugin prototype found three problems the individual reviews missed. One handler could run before the
server checked the sender's authority. That's why the proposal pairs independent tests with a final review of
the whole change.

## Decisions for maintainers

1. **Scope.** Start with separate regression tests on public code, or repeat the historical trial first? Keep
   changes to shared interfaces and protocol behaviour with one owner during a live pilot.
2. **Review.** Who will integrate the drafts, and who will choose a second fixture before the authors start?
   Have the reviewer check the combined diff and verify each correction. Keep the usual
   [review and merge requirements](review.md), including builds on all three systems.
3. **Success.** Which recent, comparable contributions should serve as a baseline? Expand only if comparable
   work reaches approval sooner without adding hands-on maintainer time or leaving more defects after review.
   If the evidence is mixed, keep the pilot small.

## How to test the remaining uncertainty

**Repeat the comparison.** Try two more batches of five historical issues, one independent and one with shared
code. Rotate the order of A, B and C. Choose extra checks before drafting and keep them hidden from all three
workflows. Follow each candidate through the same review and correction process. Record any that never pass.

**Measure a live pilot separately.** If maintainers opt in, record when work starts, when local checks first
pass, when a maintainer approves and when the change merges. Count revision rounds, defects found after the
first pass and active minutes spent integrating and reviewing. This separates time waiting for review from time
spent doing it. Report the account usage change over the same period.

We ran each workflow once in a fixed order. A single Astra reviewer judged all three submissions blind. Token
counters were unusable. We cannot estimate cost savings, time to merge or a general speedup from this sample.

*Applies to the OpenBC experiments of 31 December 2026, Central time. This is a discussion proposal.*
