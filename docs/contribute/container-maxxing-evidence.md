# Evidence from the Codex Cloud trials

The [maintainer proposal](container-maxxing.md) draws on three exploratory waves and three historical replays.
The [two further replays](#two-further-replays) tested independent changes and shared code.
The six branch heads below preserve the original experiments, including their limitations. None is a candidate
for a direct merge. Compare each with its own starting commit.

| Trial | Starting commit | Branch | Result commit |
|---|---|---|---|
| Wave 1, Sol | 0c7dcb6a | `agent/210-cloud-pilot` | [44af777e](https://github.com/SandboxServers/OpenBC/tree/44af777e0bea528838818bab8b657cc1945ab894) |
| Wave 1, Astra | 0c7dcb6a | `agent/210-astra-wave1` | [fd783d9d](https://github.com/SandboxServers/OpenBC/tree/fd783d9dac5eef71a282b9ec452d241a0e319afa) |
| Wave 2, integrated prototype | c24bc48a | `agent/125-wave2` | [8f97c14a](https://github.com/SandboxServers/OpenBC/tree/8f97c14a4e5a7e846ee15fb414c6c1a30e79f431) |
| A, parallel pairs | d4956249 | `agent/190-benchmark-a` | [36355bce](https://github.com/SandboxServers/OpenBC/tree/36355bce7c168667389eba603248ec58fe3f7779) |
| B, sequential pairs | d4956249 | `agent/190-benchmark-b` | [e4a5837f](https://github.com/SandboxServers/OpenBC/tree/e4a5837fc3fecb1d9a9b43d325cfa263d90ac235) |
| C, one session | d4956249 | `agent/190-benchmark-c` | [bf14edb3](https://github.com/SandboxServers/OpenBC/tree/bf14edb303177d55fe3e95393a4f72d2c3882d70) |

## Weekly usage

The OpenAI Pro Lite meter showed 0% of the weekly allowance used before Wave 0 and 9% after the blind review.
The original replay and blind review accounted for the interval from 6% to 9%. The two follow-up batches
ran together during a separate observation from 10% to 17%, a rise of **7 percentage points**. The gap
between observations is unassigned.

The meter covers the whole account, including the coordinator. It displays whole percentages and can lag.
Two of the original nine points appeared between batches. The CLI reported zero token counts even for completed tasks,
so we cannot isolate the containers' share or compare usage by model.

## Wave 0 and Wave 1

Three capacity and audit jobs finished in 99.7 seconds. A write probe returned a read-only filesystem error.
A Python packet test ran there. C compilation and integration ran locally. Cloud sometimes checked out a newer
revision, so workers read files from the requested commit with Git. The observed overlap shows concurrency.
It doesn't establish dedicated CPU capacity.

Wave 1 ran the same six prompts twice, once with GPT-6.2 Sol Low and once with GPT-6.3 Astra High.
Each batch included five C regression tests and one audit of trace evidence. The table gives elapsed seconds
from CLI dispatch to reply, including startup. Tasks overlapped within each batch.

| Prompt | Sol | Astra |
|---|---:|---:|
| #210 · viewer update cadence | 71.5 | 100.8 |
| #215 · Mission5 restart | 135.9 | 202.7 |
| #218 · shots blocked by asteroids | 107.1 | 104.8 |
| #220 · version refusal and seat release | 105.9 | 151.5 |
| #225 · player identity across respawns | 124.0 | 138.1 |
| Trace audit | 117.0 | 197.0 |
| Whole batch | 135.9 | 202.7 |

All ten original test bodies compiled and passed individually after registration. Each model caught 9 of 11
hand-selected faults in disposable builds. Both missed a clock rewind. Sol alone caught a missing update to
an observer. Astra alone caught a missing confirmation to the ship's owner. The owner check was added after
seeing the observer result. This was exploratory. The committed branches contain no injected faults.

Each combined branch passed 97 macOS jobs with the same 11 compiler warnings as the base. The Sol integration
included local adjustments to fixtures and assertions. The trace audit also found multiple checks sharing the same
runs. Counting each check as an independent observation would overstate the evidence.

## Wave 2

Five Sol tasks covered Lua (#134), event handlers (#137), mode files (#136), protocol dispatch (#125) and
chat (#133). A sixth checked compatibility. The slowest took 264.5 seconds. Five individual Astra reviews
overlapped local integration. A sixth reviewed the combined change. Only the combined head has every fix.

Early reviews received partial diffs and reported missing files that existed elsewhere in the change. The full
review then found three real problems. The server could invoke handlers before checking authority, a client could
recover a suppressed spawn, and a configured kill handler never fired. The coordinator corrected all three and
reran tests. There was no further reviewer sign-off.

The clean macOS build passed 103 jobs with 12 existing warnings. Two local UDP clients exercised the chat and
protocol modules with a Lua filter. Stock scoring remained built in. The whole request took about 20 minutes,
including planning and the report. That timing has different endpoints from the replay below.

## Controlled replay

The replay used five historical issues from [the revision before the fixes](https://github.com/SandboxServers/OpenBC/tree/d4956249a421b781ed2b244fed331bd292d467ac).
The jobs were instructed to consult only that revision. Later history remained accessible. All three arms had
the same issue descriptions, acceptance criteria and test requirements.

- A launched five Sol drafts together. As each returned, a fresh Astra reviewer could keep or replace it once.
- B used identical draft prompts and review instructions, finishing each pair before the next. Each pair saw the
  original base. B measures scheduling without sharing the previous worker's context.
- C used five turns of one Astra session. It kept earlier decisions and reviewed its own work.

The coordinator applied submitted edits by line number with no manual repairs. A's initial draft built the
server but the new connection test lacked headers. Astra changed three drafts including that test. B's first
draft passed the original checks. Astra changed one draft. C returned only self-reviewed submissions.

### How to check the time comparison

The [25 turn timings](container-maxxing-times.csv) give the inputs. Subtract the earliest start in each arm
from the end of its local verification. For example, B took 1,156.650 seconds and A took 375.457 seconds.
Dividing B by A gives 3.08. Adding individual turn durations instead measures how long sessions were open in
aggregate. It cannot measure compute or billing.

| Arm | First dispatch UTC | Local verification ended UTC | Cloud elapsed, seconds | Sum of turns, seconds | Total, seconds |
|---|---|---|---:|---:|---:|
| A | 04:07:03.938 | 04:13:19.395 | 282.55 | 1,121.69 | 375.457 |
| B | 04:13:20.326 | 04:32:36.976 | 1,051.53 | 1,051.53 | 1,156.650 |
| C | 04:30:53.043 | 04:46:04.123 | 816.88 | 806.99 | 911.080 |

The clock includes integration and local verification, a 13-second fixture inspection in B and a 10-second
CLI resume correction in C. C began during B's local checks. The three generation windows were separate.
Setup, blind evaluation, follow-up checks and the clean replay are excluded. Each arm ran once in A, B, C order.

### What the reviewer and follow-up checks found

The unchanged base passed 32 suites and failed all five focused checks. Every final branch passed both sets,
including a second run from clean exports. All had three existing warnings. A fresh Astra session reviewed the
combined patches in random order without author, timing or test results. It ranked C first, A second and B third.
The table gives that single reviewer's judgments. A partial result means the reviewer identified unfinished work.

| Focused check | A | B | C |
|---|---|---|---|
| [#190](https://github.com/SandboxServers/OpenBC/issues/190) · Akira repair queue and reliable notifications | Partial | Partial | Partial |
| [#191](https://github.com/SandboxServers/OpenBC/issues/191) · beam and torpedo kills without duplicate explosions | Pass | Pass | Pass |
| [#192](https://github.com/SandboxServers/OpenBC/issues/192) · shield timing, recharge and forced decloak | Pass | Partial | Pass |
| [#201](https://github.com/SandboxServers/OpenBC/issues/201) · master server selection and precedence | Pass | Partial | Pass |
| [#202](https://github.com/SandboxServers/OpenBC/issues/202) · local join event before checksums | Partial | Partial | Pass |

These extra cases were chosen after reading the patches. They help explain the rankings and were excluded from
the original five checks.

| Follow-up case | A | B | C |
|---|---|---|---|
| Ship classes that sent both repair notifications | 15/16 | 15/16 | 15/16 |
| Suppressed client-supplied repair completion events | Yes | Yes | No |
| Shields active one second after decloak when a tick crossed completion by 250 ms | Yes | No | Yes |
| Malformed addresses rejected before resolution, out of three | 3 | 0 | 2 |
| Rejected an empty initial packet | No | Yes | Yes |
| Rejected a header-only connect message | No | No | Yes |

The Shuttle's first repair entry had ID zero. A later entry had a usable ID. All three implementations discarded
the notifications. For #191, C included tests for both weapon paths. A and B supplied beam tests. The independent
check covered both paths in every arm.

### Limits

The pinned [repair guide](https://github.com/SandboxServers/OpenBC/blob/d4956249a421b781ed2b244fed331bd292d467ac/docs/game-systems/repair-system.md#L216-L226)
and #190 disagree about field order. We scored the issue's explicit order with the existing 21-byte serializer.
The pinned parser skips the multiplayer cloak flag, so the timing test starts the transition directly. The join
check covers a local callback. Remote notification encoding remained unresolved. Changes to the ship structure
also warrant a compatibility check with previously built modules.

The runs used Codex CLI 0.180.0 and macOS arm64 for local verification. Windows, Linux builds and original-game
comparisons remain unverified. The judge used the same model as C and the reviewers in A and B. A second judge
or a different issue mix could change the ranking.

## Two further replays

We rotated the order from A, B, C in the original replay to B, C, A for independent fixes and C, A, B
for shared code. That's 15 scoped historical tasks across three batches, each attempted three ways. The
follow-ups used the [same workflows](#controlled-replay) and added a review after integration. Each
workflow ran once in each batch. Tasks covered specific parts of issues, sometimes already partly implemented.

Before dispatch we fixed five ordinary checks and five additional checks per batch, one of each per issue.
Workers didn't see either set. Both starting revisions passed their existing suites and failed all ten new
checks. We counted a local pass when a fresh export built, passed the suites and passed the ordinary checks.
Every first pass also passed all five extra checks.

A fresh Astra High reviewer saw the complete diff or conflicting edits and the local results. A separate
Astra session could correct the submission, with up to two rounds of corrections and rechecks. Approval
required all ten checks and an explicit approval from the combined reviewer. Separately, a fresh Astra
reviewer ranked each batch's initial submissions in random order without names, timing or test results.
That review scored individual requirements even when the proposed edits conflicted.

### Independent fixes

At [acbf78a4](https://github.com/SandboxServers/OpenBC/tree/acbf78a4bacd43cc7b3affd6628487023a7df8e2)
the tasks covered reactor initialisation (#91), species encoding (#94), ship requests (#100), keepalive
refresh (#101) and the player departure parser (#102). Two tasks touched different functions in one file.
The intended edits and tests were otherwise separate. A control based on `37448f39`, with a parser
adapter and stricter request checks, passed all ten checks.

| Workflow | Drafts and individual reviews | First local pass | Automated approval | Issues fully met in initial blind review |
|---|---:|---:|---:|---:|
| A · Parallel | 3m 05s | 4m 18s | 5m 55s | 5 of 5 |
| B · Serial | 13m 59s | 18m 24s | 20m 06s | 3 of 5 |
| C · One session | 6m 01s | 8m 19s | 9m 45s | 4 of 5 |

The individual reviewers kept all ten Sol drafts. A misplaced comment terminator in B prevented compilation.
One correction fixed that and handling of an oversized first keepalive. All final versions passed 20 suites
and ten checks with the same 11 warnings as the starting revision. After approval, a new check showed that
C discarded the oversized payload for echo but still accepted a 30-character name from it. A and B rejected both.

B took 1,206.444 seconds to automated approval and A took 355.394 seconds, a ratio of **3.39**. Their draft
and individual review turns summed to 839 and 842 seconds respectively. Overlap accounts for most of the
drafting gain. C waited 61 seconds for local tests. Even subtracting that wait leaves about 8m 44s to approval.

### Shared code

At [7384da70](https://github.com/SandboxServers/OpenBC/tree/7384da70b4f6550b501db610a595959467e6fb3e)
all five tasks touched the dispatcher. They covered respawn ownership (#57), the joining player's roster
entry (#59), collision explosions (#60), collision repair notifications (#61) and the join limit (#62).
A control at `4d20c462` passed nine checks and missed repairs already queued. `acbf78a4` passed all ten.

| Workflow | Drafts and individual reviews | First local pass | Local pass after one correction | Issues fully met in initial blind review |
|---|---:|---:|---:|---:|
| A · Parallel | 5m 52s | 12m 56s | 12m 56s | 3 of 5 |
| B · Serial | 19m 29s | 27m 05s | 27m 05s | 4 of 5 |
| C · One session | 11m 00s | 12m 09s | 19m 49s | 4 of 5 |

C was the only first submission that assembled. The blind reviewer ranked C, B, A. A and B hit the same
three overlapping edits in `tests/test_self_destruct.c`. In a separate copy of B we combined duplicate edits.
One test still called a helper another task had renamed. No manual repairs counted toward the timed results.

After one correction each, all passed 16 suites and ten checks. A, B and C had 8, 9 and 6 compiler warnings
respectively, against 9 on the base. **Our instructions for #59 conflicted.** We required a test in
`tests/test_join_flow.c`, absent from the pin, and prohibited new files. All three added coverage to the
registered `tests/test_battle.c` suite. The filename was the sole blocker in all three reviews at that point.

In the second round, A and C explained the conflict and offered no edits. The harness expected edits and
stopped both runs with a parsing error. B expanded two-player coverage and passed again at 31m 30s.
At 33m 48s the reviewer flagged the filename, missing score retries and a possible loss of retries during
a large collision. We verified the score issue. The specific collision burst remains unverified.
None received approval under the original rules.

Three fresh reviewers then assessed the first corrections with the existing suite allowed. Only C received
approval in this supplemental comparison. The reviewer of A treated acknowledgement rollover as a blocker.
The reviewer of C considered it optional. The reviewer of B caught the eighth player's missing retry.
We kept those decisions and the following additional checks separate from the timed scores.

| Follow-up check | A · Parallel | B · Serial | C · One session |
|---|---|---|---|
| Notifications for six damaged parent subsystems on two ships | 6 of 6 | 6 of 6 | 0 of 6 initially, 6 after correction |
| Player scores retained for retry on an eight-player join | 8 of 8 | 7 of 8 after both corrections | 7 of 8 initially, 8 after correction |
| Unmatched acknowledgements in 42 isolated round trips | 10 | 10 | 10 |

The original server queued all eight scores during the handshake. We acknowledged that phase before entering
play. Moving the scores after the roster produced 17 messages in free-for-all and 19 in team mode. With a
16-entry queue, the joining player's score went out once without retry coverage in both modes. A and C raised
capacity to 160 and 192 respectively in their first corrections. We inspected the queue without simulating
packet loss on a game client.

For sequence numbers 224 through 265, the starting revision and every runnable submission failed to match
acknowledgements from 256 onward. The wire carries the low byte and the queue compares the full sequence.
A larger burst can reach that boundary sooner. This check didn't demonstrate a disconnect.

### Check the follow-up timings

The [73 turn records](container-maxxing-replay-times.csv) include drafts, reviews, corrections and comparisons.
For each batch and arm, subtract the earliest `start_utc` from the first passing `local_check_end_utc` or the
first approving **combined review**'s `end_utc`. Each combined review row records the preceding local result.
Attempt 0 is the original submission. Correction rows refer to the attempt being corrected. Supplemental reviews
and blind comparisons are outside the scoring rules.

The two batches overlapped. The first dispatch to last verdict took **51m 56s**. Drafting windows ran in
sequence within each batch, but verification and review could overlap the next workflow. Native suites shared
a lock to avoid UDP conflicts. Timings include startup and lock waits. Preparation and later probes are excluded.
All nine saved patches matched the files tested. All eight runnable versions reproduced their frozen check
results. The follow-up patches and raw logs remain local. The six published branches cover the earlier work.

*Applies only to the historical revisions listed. All trials used macOS arm64 for verification. No Linux,
Windows, original game client or human approval measurements are included.*
