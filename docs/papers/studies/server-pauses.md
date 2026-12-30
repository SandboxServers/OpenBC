# Fast ticks and a slow game

A server can do its work in a few milliseconds and the game can still hitch. The pause can be in the server's writing,
in the whole machine or in a player's game.

**Scope:** observations of 28 and 29 December 2026. Numbers and order checked against ed287389. Traces and working notes are in the lab, **not in the repository**.
The code is main at `b1a00877`.

## Three sources seen

| Source | What was seen | What it shows |
|---|---|---|
| The machine | in 15 of 15 server pauses over 0.3 s checked in one long flight, every bot program was silent too | not the server |
| Our writing | on a build before the writer threads, ticks of 136 to 628 ms; in four, the track file's write was caught in the middle. A console nobody read froze the Linux server for good after 3 s | the server's fault, since changed |
| A player's game | one stock game neither read nor sent for 5.3 s and 3.9 s, while the server's longest stall was 0.63 s | not the server; the cause is unknown |

## What the server does now

Log, console, recording, capture and track output go through writer threads with a bounded queue
([`writer.c`](../../../src/shared/log/writer.c)). When an output falls behind, lines are dropped and counted, and the
log says how many. After the change, a test with an unread console dropped about 12,000 console lines and no file lines,
with the longest tick under 12 ms on Linux and Windows. Not tried: macOS, a hanging disk on real hardware, loss in a
crash.

A later campaign on this code has not yet been examined.

## Reading your own log

A tick has 33 ms.

| Log line | Level | Meaning |
|---|---|---|
| `Late tick: <ms> after the one before` | debug | more than three ticks passed |
| `Long tick: <us>, of them writing the log, on the processor` | info | one tick took over 33 ms |
| `Last minute: ... longest gap` | info, with `--tick-report` | tick times and the longest wait between starts |

A long tick with little time in logging and little on the processor means the program was waiting on something else.
It does not say on what. A minute with short ticks and a long gap points outside the tick's own work.

## Why it matters

Tick duration alone would have cleared the server in cases where the delay was between ticks. Report the gap between
tick starts as well.

## Still unknown

Why this PC stands still, what stalled the player's game, and behaviour on a slow or single-board computer. Lab halts
went with a busy processor and disk on one PC; that is a correlation, not a proven cause.

**Next experiment:** a public-style game with a frame and processor log on each player's PC and `--tick-report` on the
server, so that a hitch can be placed on one clock.

## Maintenance

Reopen on changes to the writers or the tick loop. Affects
[sizing and performance](../../host/sizing-and-performance.md).
