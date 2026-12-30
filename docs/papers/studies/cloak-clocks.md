# How a timing conclusion changed

We once concluded that ships under fire were hit much sooner on our server after cloaking than on the original. Most
of that gap came from measuring the two sides differently.

**Scope:** the time from a player's cloak switch to the first hull damage, under phaser fire, on 29 December 2026. Numbers and order checked against ed287389. The
numbers come from lab working notes and recordings that are **not in the repository**.

## The question

On the original, a ship that cloaks under fire is not hit on the hull at once. How long does the protection last, and
does ours match?

## First reading

| | seconds, mean | how it was taken |
|---|---|---|
| Original | 0.97 | one method |
| Our build with the shield-sampling change | 0.54 | the server's own clock |

This left a gap of 0.43 s, and more changes were considered.

## The correction

Both sides were measured again the same way: the cloaking player's own log, from the switch to the first change of its
hull, polled about every 0.1 s.

| | runs | mean | median | rank test against the original |
|---|---|---|---|---|
| Original | 16 | 1.23 | 1.25 | |
| Our build before the sampling change | 14 | 0.87 | 0.61 | p 0.0006 |
| Our build with the sampling change | 14 | 1.15 | 1.0 | p 0.06 |

The build with the change had one run at 3.31 s. Without it its mean is 0.98. Both figures are given, because one
outlier carries much of the difference between them.

So the sampling change is supported: before it, ours differed clearly from the original. The remaining 0.1 to 0.25 s is
**not established**, and no further change was made for it.

## What the code does now

At `b1a00877`, a cloak switch is stored and acted on at the device's next step, and the shields go off then
([`combat.c`](../../../src/shared/game/combat.c)). Weapons meet the shield state sampled at the last charge step, see
[how much damage reaches the hull](../shield-settlement.md). Whether the original restarts the device's
clock at the end of a decloak, as ours does, was first an inference and was later settled: it does.

## Lessons

1. Compare the same start and end events on the same clock.
2. Say which outliers move the result, and give both numbers.
3. A negative follow-up is a result: an extra switch-off message first looked like the cause and was not.

## Still unknown

Whether any gap is left. Cloak checks on visibility and weapons are in
[CLOAK-03](../../validation/pages/checks/CLOAK-03.md) and [CLOAK-05](../../validation/pages/checks/CLOAK-05.md); they
do not measure this delay.

**Next experiment:** the current main build and the original, at least 16 runs each in turns, with the method above,
and the recordings kept with a check.

## Maintenance

Reopen on changes to the cloak device, shield sampling or the tick.
