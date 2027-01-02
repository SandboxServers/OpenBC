# RUN-05, each mode to its two ends, in both join orders: result (build d93e8ea4, undrawn, 2027-01-02)

Rule: `run05-rule.md`. Scenes `run05*`, graded with `run05-grade.py`. 44 runs: the 32 of the rule, and three more of
each starbase setup with Alpha first, on each server.

**Ours did as the original in all 16 configurations. The original's server game crashed in 3 of 10 starbase runs;
ours in none.**

- Free for all, team deathmatch and sides, by the clock and by two kills, both join orders: same winner and same
  scoreboard shape on both games; chat heard by both on the results screen; the new round started at zero with both
  flying and no ship of the old round, and the next kill was scored. Points of a finished round 3174 to 3247 on the
  original, 3175 to 3214 on ours.
- Starbase by the clock: the same. Points 2834 to 3277 original, 2823 to 2894 ours.
- Starbase by destruction (its hull set to 100): ends alike. Points spread widely on the original (48 to 98, five runs)
  and less on ours (50 to 60, five runs). The fight is not controlled, so this is noted and not called a difference.
- The original's server game stopped with an access fault in 3 of the 10 starbase runs on it, each at the kill in the
  round after the restart, each with Alpha first (3 of 8; 0 of 2 with Beta first). In all three, Alpha's new ship had
  been given the number of the new round's starbase, the fault `original-defects.md` already lists for Mission5; none
  of the 7 runs without that clash crashed. Ours came through all 10.

Not covered: other maps than Multi1, three or more players, a score limit apart from the kill limit.
