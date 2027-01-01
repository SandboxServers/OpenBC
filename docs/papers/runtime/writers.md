# Logging, recording and backpressure

When an output cannot keep up, the server drops and counts lines rather than making the game wait.

For a host: a console window with text selected, or a slow disk, should not freeze the game. It can leave holes in
what was written, and the server says how many.

Read at commit `b1a00877`. Read, not run. Numbers and order checked against ed287389; what has changed since was read at
`7fba138b`.

## The queues

While the game loop runs, each output has its own queue and thread
([writer.c](../../../src/shared/log/writer.c)). A line is queued whole or not at all.

| Output | Queue | Time to finish at the end | Code |
|---|---:|---:|---|
| Console | 256 KiB | 2 s | [log.c](../../../src/server/log.c) |
| Log file | 8 MiB | 5 s | `log.c` |
| Track | 8 MiB | 5 s | [track.c](../../../src/shared/game/track.c) |
| Recording | 4 MiB | 5 s | [server_track.c](../../../src/server/server_track.c) |
| Telemetry | 8 MiB ring of events | 3 s | [telemetry.c](../../../src/shared/telemetry/telemetry.c) |

When the console window is being closed there is only a short time, which the writers share (about 4.7 s), and
telemetry gets none.

The shot record (`--shot-record`) is not queued: the game thread writes that small file itself.

## When something sticks

| Case | What happens |
|---|---|
| Queue full | The new line is dropped and counted |
| Lines were dropped | A warning at most once a minute, and totals at the end |
| A writer does not finish in time | It is left behind, with what it held |
| A writer thread cannot be started | A file is written directly, with a warning; the console is left out during the game |
| Telemetry receiver silent | Rows go to the spool file if one is named; otherwise they are lost and counted |
| Telemetry file at its size limit (4 GB unless set) | Telemetry stops, and says so once |
| `--log-flood-cap`, and one kind of line comes too fast | Lines are dropped; the next one let through says how many |

Before and after the game loop, lines are written directly, so a stuck output can then hold the program.

## Reading a record with holes

Read the loss counts before using a log, track, recording or telemetry run to show that something did not happen
([evidence](../evidence.md)). The dropped warning goes to the log, which may itself be the output that is full; the
totals at exit are the other place to look.

## Evidence

[test_writer.c](../../../tests/test_writer.c) expects: `a_writer_that_hangs_holds_up_no_tick`,
`a_full_queue_drops_whole_lines_and_counts_them`, `a_writer_that_never_comes_back_is_given_up`,
`a_stuck_file_writer_holds_no_lock_of_the_stream`, `without_a_thread_files_are_written_directly_and_it_is_said`,
`stops_share_the_time_they_are_given` and `a_threaded_track_is_whole_when_it_is_closed`.
[test_log.c](../../../tests/test_log.c) `a_password_is_not_logged` covers that one secret. Check:
[OPS-06](../../validation/pages/checks/OPS-06.md), open.

A recording holds what players send, and telemetry with personal data on holds names and chat. Treat such files as
private ([privacy and telemetry](../../host/privacy-and-telemetry.md)).

## Unknown

A full disk during a long game has not been tried for this page. Fill a small volume and confirm that ticks stay on
time and the counts are reported.

## Keeping this right

Reopened by a new output, a queue size or a stop limit.
