# How we know a check is true

**We call something the same as the original game only after running the original and ours side by side, or showing it
another way that's written down.** Most of what we want to show isn't shown yet.

OpenBC replaces the server of a game from 2002. Its goal is that an unchanged game notices no difference. That goal is cut
into 347 checks, each one thing to compare: who gets the points for a kill, what a banned player sees, how long a warp
takes.

## First, the thing has to happen

A test that gives an order proves nothing until the order has had its effect. Before a new test scene counts, it has to
show on the original server that the thing under test really happened: the towed ship moved, the meant shield was hit,
the ship died, the round ended. Two games in which nobody was hit agree perfectly and say nothing about damage.

## Four ways a check gets closed

| Word | What it means |
|---|---|
| **Matched** | At least three pairs of games, one on each server and set up alike, came out the same, and no such pair differed |
| **Proven** | Shown another way: the messages of both servers compared, many runs counted, a menu worked by hand, or a test of our own tools and rules |
| **Deviation** | Ours differs on purpose. Somebody decided it, and it never counts as a match |
| **Excluded** | Can't happen in a multiplayer game on a dedicated server |

The others are still open, partly shown, unclear or shown to differ.

## A closed check can stop counting

A result holds for the code it was measured with. When code it rests on changes, the check is **waiting to be shown again**
on the current version. The old result isn't wrong; nobody has confirmed it since.

## Where it stood

Counted on 1 January 2027 from [`checks.csv`](../validation/checks.csv). "Still holds" is judged against one fixed
version of that day (`d93e8ea4`), the one the checks are being shown again on. The
[pages of the checks](../validation/pages/README.md) judge against an older snapshot that is saved in the repository, and
can name different ones.

| Closed as | Checks | Still holds | Waiting to be shown again |
|---|---:|---:|---:|
| Matched | 25 | 1 | 24 |
| Proven | 50 | 12 | 38 |
| Deviation | 10 | 0 | 10 |
| Excluded | 17 | 17 | 0 |
| **All closed** | **102** | **30** | **72** |

The other 245: 195 partly shown, 46 not looked at, 3 shown to differ and 1 unclear. There is no release yet, so no check
is final. [The status page](../validation/STATUS.md) is made from the records.

## What a match doesn't say

Three pairs of games are three games. A difference that shows only now and then can slip past them. A match is a
statement about what was tried, not a promise about every game.

## Next steps

- [What "proven" means](what-proven-means.md): the full rules
- [Every check and its proof](../validation/pages/README.md)
- [Variation and replication](statistics.md): how much a few games can show

*Applies to: the validation records in `docs/validation`.*
