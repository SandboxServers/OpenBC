# Evidence from the Codex Cloud trials

The [maintainer proposal](container-maxxing.md) draws on three exploratory waves and one controlled replay.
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
All readings came from the same weekly window. The controlled replay and its blind review fall within that
total, with a rise of 3 percentage points from 6% to 9%.

The meter covers the whole account, including the coordinator. It displays whole percentages and can lag.
Two of the nine points appeared between batches. The CLI reported zero token counts even for completed tasks,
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

*Applies to the listed revisions only. The measurements were taken on 1 January 2027 UTC, 31 December 2026 Central.*
