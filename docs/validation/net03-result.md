# NET-03: join and death bursts over a lossy, reordering line: result (build d93e8ea4, undrawn, 2027-01-01)

Rule: `net03-rule.md`. Scene `netburst` with six computer captains, 5 runs per server in each cell (20 joins and
15 new rounds a cell and server). Graded by `net03-grade.py`.

**No real ship was ever missing on ours, no join failed, nothing dropped, hung or crashed.** Read strictly, by list
against list, ours differs more often than the original, because of left-over ships (below). That is for the reader to
judge.

| | Ours, no bad line / 3 % / 10 % + 2 % twice | Original, the same |
|---|---|---|
| A player's current ship missing in one game | 0 / 0 / 0 | 1 / 8 / 6 |
| Newcomer has every current ship, median / worst s | 0.63 / 0.82, 0.01 / 0.23, 0.01 / 1.80 | 0.01 / 0.81, 0.01 / 1.42, 1.16 / 5.49 |
| Checks where the two games' lists differ at all | 25 / 25 / 25 of 35 | 9 / 18 / 13 of 35 |
| Left-over ships listed, staying game / newcomer | 3.9 / 1.3, 4.0 / 1.3, 4.0 / 1.3 | 3.7 / 3.6, 3.7 / 3.6, 3.7 / 3.4 |

A left-over is a ship of an earlier round or life that a game still lists (the pilot names it `NAME - D1`). The game
that stayed has about four of them on both servers. A newcomer gets nearly all of them on the original and about a
third on ours, so on ours the two lists agree less although neither misses a ship that is flying.

The wire records show the line as asked: one way about 23 / 102 / 181 ms (1st percentile, median, 99th), loss 3 % or
10 %.

The first 30 flights (folder `net03`) had no computer ships and are not counted.
