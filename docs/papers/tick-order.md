# Simulation time and ordering

The server handles messages as they arrive and moves the fight forward at most about 30 times a second, so what
happens first at a boundary depends on the order inside one loop.

For a player: two things that look simultaneous are still handled one after the other, and a figure on your screen
is older than the server's.

Read at commit `b1a00877`; what has changed since was read at `9abd876d`. The code and tests named here were read, not run, for this page.
Numbers and order checked against ed287389.

## Clocks

| Clock | What it is | Used for |
|---|---|---|
| Millisecond clock | `bc_ms_now`, never set back ([log.c](../../src/server/log.c)) | Tick schedule, timeouts, resends |
| Game time | Milliseconds added up per tick, sent to games | Round limit, ship timers |
| Tick step `dt` | The real time since the last tick, in seconds | Movement, power, weapons, shields |

The match clock restarts only when no person is on the server (its captains don't count) and it is old
([tick.h](../../include/openbc/tick.h), `bc_match_clock_restart_if_idle`).

## The schedule

A tick is due every 33 ms (`BC_TICK_MS`). If the server is late by more than one tick, it does not run the missed
ticks in a burst: the next is 33 ms from now ([bc_tick_due](../../include/openbc/tick.h)). So a tick's `dt` can be
much longer than 33 ms. The simulation uses the real `dt`. Some parts keep their own fixed steps inside it:

| Part | Step |
|---|---|
| Weapon charging and torpedo reload | 1/3 s |
| Repairs | 1/3 s |
| Shield charging | about 0.66 s |
| Once-a-second work (timeouts, master servers) | every 30th tick |

## Order of one pass

The main loop is in [main.c](../../src/server/main.c).

1. Packets waiting on the game port are read and acted on at once, up to 1024 in a pass. Messages are not held for
   the tick.
2. Questions on the local search port are answered.
3. If a tick is due, then:
   1. Clock, round restart, and every 30th tick the waiting players, timeouts and master servers.
   2. Console commands, then burning wrecks.
   3. Each seat in turn, from 1 up: power, movement, world, shields, torpedo reload, held phasers, weapon charge,
      cloak, repair, tractor.
   4. Lab orders, the server's own ships, wreck timers, ships bouncing off each other.
   5. Torpedoes, then docking.
   6. Updates for each player.
   7. Round time limit and respawn countdown.
   8. Each connection's waiting messages are sent, and overdue reliable ones again.

## What follows from the order

These are readings of the code, not observations.

- A message that arrives just before a tick takes effect in that tick. One that arrives during a long tick waits
  until the tick ends.
- Seats are handled one after another. When seat 1's beam hits seat 2, it lands before seat 2's shield step of that
  tick. When seat 2's beam hits seat 1, it lands after seat 1's step. This has not been measured and no check names it.
- A ship destroyed by an earlier seat in a tick no longer fires when its own seat comes up.
- Torpedoes are judged after every ship has moved.
- Updates are built after torpedoes, so they carry that tick's damage.

## Slow writes

Log, console, track and recording lines go to writer threads while the game runs, so a slow disk does not stretch a
tick ([writers](runtime/writers.md)). A tick that takes longer than 33 ms is logged, with its processor time; a
start more than about 99 ms after the last is logged at debug level.

## A numerical example

Suppose one pass is stalled for 200 ms. The next tick runs once with `dt` = 0.2, and the schedule moves to 33 ms
after that moment. Six ticks are not replayed. A shield step is at most one step per tick, using the power gathered
over the whole time.

## Evidence

| Test | Expects |
|---|---|
| [test_tick.c](../../tests/test_tick.c) `no_burst_after_a_stall` | No catch-up |
| `test_tick.c` `rate_does_not_depend_on_the_clock`, `rate_survives_the_clock_wrapping` | Steady rate |
| `test_tick.c` `match_clock_keeps_time_for_a_month` | No drift from rounding |
| [test_held_weapons.c](../../tests/test_held_weapons.c) `lumps_are_the_same_at_any_tick_rate` | Phaser damage does not depend on the tick rate |
| [test_writer.c](../../tests/test_writer.c) `a_writer_that_hangs_holds_up_no_tick` | Stuck output |

| Check | Status |
|---|---|
| [INT-01](../validation/pages/checks/INT-01.md) to [INT-05](../validation/pages/checks/INT-05.md) | Open |
| [INT-06](../validation/pages/checks/INT-06.md) kill at round end | In progress |

The original has no fixed tick ([main loop timing](../architecture/main-loop-timing.md)), so equal order cannot be
assumed from equal rules.

## Unknown, and the next experiment

How the original orders two events inside one of its frames is unknown. Start with seat order here: put two ships
that fire on each other at the same moment in seats 1 and 2, swap them, and see whether the outcome follows the seat.

## Keeping this right

Reopened by any change to the order in the main loop, to `tick.h`, or to a subsystem's fixed step. Related:
[shield settlement](shield-settlement.md).
