# NET-02, the wrap: result (build d93e8ea4, undrawn, 2027-01-02)

Rule: `net02-wrap-rule.md`. Scene `netwrap`, one run per server on the same farm machine, line 20 to 180 ms, 3 % lost,
5 % twice. Graded by `net02-wrap-grade.py`.

**Passes: the game-message numbers wrapped in both directions and not one line was lost, doubled or late, on both
servers alike.**

| | Ours | Original |
|---|---|---|
| Lines sent by each of the two games | 71,960 | 71,960 |
| Of the 143,920 lines, heard by each game | all | all |
| Missing / twice / after a later one, both games | 0 / 0 / 0 | 0 / 0 / 0 |
| Numbers past 65535 from each game | once | once |
| Numbers past 65535 towards each game | twice | twice |
| Dropped player, game hang or crash | none | none |
| New ships of both games seen by both after the quiet | yes | yes |

Rule items 1 to 4 hold.

Limits: one run per server. The games flew a pilot with the chat-stream order added (`5a9e3b0c`), which is not the
pilot the reference tables were flown with; both servers were flown with the same one.
