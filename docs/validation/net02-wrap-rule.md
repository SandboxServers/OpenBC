# NET-02, the wrap: the rule, written before the graded flight

Scene `netwrap`, build d93e8ea4, undrawn. Two real games each send 10 numbered chat lines a second for two hours
(about 72,000 each); the host sends every line back to both, so each game receives about 144,000. Then 2 minutes of
quiet, then both destroy their ships and take new ones. Line: as `net02-rule.md` without the outage (20 to 180 ms,
3 % lost, 5 % twice). Everything on one farm machine, no live server, no telemetry. One run per server first.
A first pair under other settings did not count: no wrap could be graded on both servers.

A run counts only if the wire record shows the game-message numbers going from 65535 to 0 towards both games
(and from each game, which takes 65,536 lines sent).

Passes on ours if:
1. Every line a game sent reaches both games: none missing at the end.
2. None arrives twice.
3. Lines that arrive after a later one: counted for both servers; ours not more than 1.5 times the original's.
   (Nothing here promises order; the original is the measure.)
4. Nobody is dropped, no game hangs or falls, and after the quiet both games see both new ships.
