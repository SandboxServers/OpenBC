# Scenes waiting to be flown undrawn (31 December 2026)

Two of the waiting scenes are proven now and two more need three drawn flights between
them. The rest need more than that, and for some no number of flights is known to be
enough.

A scene is proven when runs flown undrawn read the same as runs flown drawn, on both
servers (`tools/compare_drawn.py`). Only drawn runs the grader trusts count: most older
ones recorded on a busy PC do not.

| Scene | Where it stands | Drawn flights still needed |
|---|---|---|
| `shields` | proven earlier | none |
| `repairslow` | **proven today**: 3 of 3 undrawn matched on each server | none |
| `powerhalf` | **proven today**: 3 of 3 undrawn matched on each server | none |
| `powerwhole` | ours 3 of 3 matched; the original server has only 1 drawn run to compare with | 2 on the original (queued) |
| `powerbattery` | the original 3 of 3 matched; ours inconclusive against 2 drawn runs | 1 on ours (queued) |
| `powerjoin` | 1 drawn run on each server | about 4 |
| `powerthird` | no drawn run on the original server | about 4 |
| `repairs` | not proven: 12 undrawn runs, none matched, and the drawn runs do not all match each other either | none would settle it run by run; the group test wants 30 drawn runs a server (has 11 and 8) |
| `shots1`, `shots2`, `shots3` | too few trusted drawn runs (0 to 3 a server) | at least 3 a server that has none: 12 |
| `roster1` (version 5) | no trusted drawn run | at least 6 |
| `repairshits` | no drawn run at all | at least 6 |
| `decloaks2` | not a scene on main yet | at least 3 |

"At least" means the smallest set that could prove it. The shot and roster runs already
differ from one another in some readings, so they may need more.

When comparing power scenes on our server, fly both sides with the same build and the
same second player (the drawn ones used the bot). Another build of the bot flies a
slightly different path and reads as a difference.
