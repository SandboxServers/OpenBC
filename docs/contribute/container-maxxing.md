# What parallel Codex tasks bought OpenBC

**Would you try parallel drafts on three to five independent regression tests?** Give one failure to each
Sol Low session, have Astra High review each draft and the combined change, and put one contributor in
charge of integration, verification and the pull request. Keep changes that share helpers in one session.

The clearest gain came on five independent fixes. Parallel work reached automated approval in **5m 55s**,
about 14 minutes ahead of the same pairs working serially. On shared code, both sets of separate authors
changed the same test helper in incompatible ways. Even running them one at a time didn't help because
each author started from the same unchanged files.

## What we compared

“Container maxxing” meant starting several Codex Cloud sessions on a pinned OpenBC revision. The Cloud
checkout was read-only. Workers returned edits as text. A local coordinator combined them and ran the tests.

- **A · Parallel.** Five GPT-6.2 Sol Low drafts ran concurrently. A fresh GPT-6.3 Astra High session reviewed each.
- **B · Serial.** The same pairs ran one at a time. Each pair started fresh.
- **C · One session.** One Astra High session kept context across five turns and reviewed its own work.

Each row covers five historical issues. Times start at first dispatch. Compare workflows **within a row**.

| Batch and milestone | A · Parallel | B · Serial | C · One session |
|---|---:|---:|---:|
| Original replay, first local pass | 6m 15s | 19m 17s | 15m 11s |
| Independent fixes, first local pass | 4m 18s | 18m 24s | 8m 19s |
| Independent fixes, automated approval after any corrections | 5m 55s | 20m 06s | 9m 45s |
| Shared code, first local pass | 12m 56s | 27m 05s | 12m 09s |

The original replay ended at local checks. The two later batches added hidden checks and a fresh Astra review
after integration. **We can't compare approval times for shared code.** We required a test in a file missing
from that revision while forbidding new files. All three reviewers blocked on that contradiction after one
correction. We kept those outcomes and [reported the follow-up reviews separately](container-maxxing-evidence.md#shared-code).

## What a passing build missed

- **Original replay.** All three versions passed on the Akira and silently missed repair notifications on
  the Shuttle. One Astra session ranked first in blind review.
- **Independent fixes.** Parallel ranked first in blind review. After automated approval, an extra check
  found that the single session's version accepted a player name from an oversized first keepalive.
- **Shared code.** One session reached passing checks 47 seconds before parallel and ranked first in blind
  review. Its first passing version missed six damage notifications and couldn't retry the eighth player's
  score. Its correction and the first passing parallel version handled both. The serial version still lost
  retry coverage after two corrections.

In the [plugin prototype](container-maxxing-evidence.md#wave-2), a review of the combined change caught three
problems the individual reviews missed. One handler could run before the server checked the sender's authority.
That's why the pilot needs someone to check interactions and choose extra test cases independently.

## Decisions for maintainers

1. **Which work would you trust to this process?** Pick independent, reproducible failures on public code.
   Keep shared interfaces and protocol changes with one owner. Use the
   [comparison process](../testing/compare-with-the-original.md) for claims about the original game.
2. **Who integrates and who reviews?** Agree on test locations and shared helpers before drafting. Have a
   reviewer pick a second fixture and a boundary case, inspect the complete diff and verify corrections.
   Keep the usual [review and merge requirements](review.md), including builds on all three systems.
3. **Which recent contributions make a fair comparison?** Record time to local pass, maintainer approval
   and merge. Track hands-on integration and review minutes, revisions and missed defects. Expand only if
   comparable work reaches approval sooner without adding maintainer effort or missed defects.

Each workflow ran once per batch. Only A and B closely isolate scheduling. No run measured human approval or
merge time. The OpenAI Pro Lite weekly meter rose from 0% to 9% during the original evaluation and from 10%
to 17% during the two follow-ups. [Account-wide readings](container-maxxing-evidence.md#weekly-usage)
can't establish cost per workflow.

The [trial record](container-maxxing-evidence.md) includes the six original experimental branches, the two
new batches and the timing data. Merging this documentation would leave contribution rules unchanged.

*Applies to historical OpenBC experiments on 31 December 2026 and 1 January 2027, Central time.*
