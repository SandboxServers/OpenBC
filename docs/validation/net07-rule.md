# NET-07: rounds, a long empty stretch, everybody back at once: the rule, written before the first flight

Scene `netsoak`, build d93e8ea4, undrawn, about 100 minutes. One game stays. Four times: six captains come in at once,
a new round, they all leave after ten minutes, fifteen minutes with only the one game. Then six come in again.
Two runs on our server, two on the original.

Held against the original, and against our own first wave:
1. Every wave: all six captains get in (the staying game's player list) and see ships.
2. Between waves the staying game lists its own ship only: no ship or player left over.
3. The staying game is never dropped, never hangs, and moves to each new round.
4. Our server's private memory and handle count, read every minute: in the empty stretch after wave 4 not more than
   10 % above the one after wave 1, and not rising through waves 2, 3 and 4 by more than that.
5. No crash; the server's log has no error line; it ends when told to.

Not measured here: queue lengths and tick drift inside the server. A run with fewer than four waves does not count.

Added after the first pair: the first pair had one run a server (the rule asks two), so a second and third pair follow.
