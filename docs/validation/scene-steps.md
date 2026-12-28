# Which step each scene is on

Written by `tools/scene_steps.py`; do not edit. Steps: 1 drawn, 2 undrawn at speed 1, 3 undrawn
and faster. Runs are valid runs on the original / on ours, of the scene's newest version, all made
with the same pilot, helper, scripts and game. A step counts with 3 valid runs on both servers
and the steps before it. **Step** is what the counts reach; it says nothing about the grades, and
the lists are only added to by hand.

Grades are of the newest 10 runs of a step against earlier steps of the same server (M matched,
I inconclusive, D different, N no comparison, F different from fewer than 3 runs of its kind,
which says nothing), original / ours.

Scenes by the step their counts reach: 0: 56, 1: 5, 2: 5, 3: 21, of 87.

A scene can be listed and show a low step: it was proven with an older pilot or helper, or with
fewer runs a step than are asked for now.

Not in this table: runs with `--link`, `--lose` or `--tap` (never faster than real time), runs with a
bot, and the runners that are not scenes (`stock_world.py`, `stock_leave.py`, `stock_seats.py` and
the like).

| Scene | Step | Drawn | Undrawn | Grades, step 2 | Fast | Grades, step 3 | Listed | What it takes |
|---|---|---|---|---|---|---|---|---|
| controls | 3 | 3 / 3 | 3 / 3 | M3 / M3 | 13 / 14 | M10 / I10 | undrawn, x4 | at the top |
| deaths | 3 | 3 / 3 | 3 / 3 | I3 / M3 | 13 / 15 | M10 / M10 | undrawn, x4 | at the top |
| frags | 0 | 1 / 1 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 2 stock, 2 ours |
| time | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| teams | 0 | 1 / 1 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 2 stock, 2 ours |
| teamshits | 0 | 8 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 0 stock, 3 ours |
| mates | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| late | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| shields | 3 | 3 / 3 | 3 / 3 | I1 N2 / N3 | 12 / 14 | I9 F1 / I8 N2 | undrawn, x4 | at the top |
| manual | 0 | 3 / 0 | 0 / 0 | - | 0 / 0 | - | - | never: a person plays it at the screen |
| hull | 1 | 3 / 6 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| volley | 0 | 2 / 1 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 1 stock, 2 ours |
| rammed | 2 | 3 / 3 | 3 / 3 | D3 / D3 | 0 / 0 | - | - | step 3: fly 3 stock, 3 ours; needs speed-1 halts for a limit |
| match | 0 | 0 / 0 | 6 / 6 | - | 1 / 2 | I1 / D2 | undrawn | step 1: fly 3 stock, 3 ours |
| ram | 3 | 3 / 3 | 3 / 3 | M3 / D1 M2 | 9 / 10 | M9 / I10 | undrawn, x4 | at the top |
| ramhits | 0 | 96 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 0 stock, 3 ours |
| drain | 3 | 3 / 3 | 3 / 3 | M3 / M3 | 3 / 3 | M3 / M3 | - | at the top |
| arcs | 3 | 3 / 3 | 3 / 3 | I3 / I3 | 13 / 14 | I10 / I10 | undrawn, x4 | at the top |
| arcsbot | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| evening | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| observer | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| reopen | 0 | 0 / 3 | 0 / 3 | - / I3 | 0 / 0 | - | - | step 1: fly 3 stock, 0 ours |
| leaving | 3 | 3 / 3 | 11 / 13 | M10 / M10 | 6 / 6 | M6 / M6 | undrawn, x4 | at the top |
| holes | 3 | 3 / 3 | 7 / 9 | M7 / M9 | 6 / 6 | M6 / M6 | undrawn, x4 | at the top |
| starbase | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbasefalls | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbasefires | 3 | 3 / 3 | 8 / 8 | I8 / I8 | 6 / 6 | I6 / I6 | undrawn, x4 | at the top |
| starbaseshared | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| cloaks | 0 | 0 / 0 | 0 / 0 | - | 10 / 12 | - | undrawn, x4 | step 1: fly 3 stock, 3 ours |
| takeover | 3 | 3 / 8 | 3 / 3 | M3 / M3 | 3 / 3 | M3 / M3 | - | at the top |
| takeoverlate | 2 | 3 / 3 | 3 / 3 | M3 / M3 | 1 / 1 | M1 / M1 | - | step 3: fly 2 stock, 2 ours |
| beam | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| roundwait | 0 | 0 / 0 | 0 / 1 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| restartwreck | 2 | 3 / 3 | 3 / 3 | M3 / M3 | 0 / 0 | - | undrawn | no higher than 2: the restart halts every game about 2.7 game s at 4x |
| starbaserestart | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbaselate | 0 | 0 / 3 | 0 / 3 | - / I3 | 0 / 0 | - | - | step 1: fly 3 stock, 0 ours |
| torpedolate | 0 | 0 / 3 | 0 / 3 | - / D3 | 0 / 0 | - | - | step 1: fly 3 stock, 0 ours |
| starbaseburning | 0 | 3 / 0 | 3 / 0 | I3 / - | 0 / 0 | - | - | step 1: fly 0 stock, 3 ours |
| starbasecloak | 2 | 3 / 3 | 3 / 3 | I3 / I3 | 0 / 0 | - | - | step 3: fly 3 stock, 3 ours; needs speed-1 halts for a limit |
| starbaseliving | 3 | 3 / 3 | 3 / 3 | I3 / M3 | 3 / 3 | I2 M1 / M3 | undrawn, x4 | at the top |
| recharge | 1 | 3 / 3 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| decloaks | 1 | 6 / 6 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| underfire | 1 | 3 / 3 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| cloakdamage | 3 | 3 / 3 | 3 / 3 | D3 / D3 | 3 / 3 | D3 / D2 M1 | - | at the top |
| birdburst | 3 | 3 / 3 | 3 / 3 | M3 / M3 | 3 / 3 | M3 / M3 | - | at the top |
| cloakorder | 0 | 3 / 0 | 3 / 0 | M3 / - | 0 / 0 | - | - | never: it orders the host to damage a part, which only the original takes |
| alertburst | 3 | 3 / 3 | 3 / 3 | M3 / M3 | 3 / 3 | M3 / M3 | - | at the top |
| cloakfire | 3 | 3 / 3 | 3 / 3 | I3 / I3 | 3 / 3 | D1 M2 / M3 | - | at the top |
| repairs | 3 | 4 / 3 | 3 / 3 | D3 / D2 I1 | 3 / 3 | D3 / D3 | - | at the top |
| reload | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbasetwo | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbaserounds | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbasedyingkill | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbasetimeup | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbaseblind | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbasefull | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| chatfoes | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| chatmates | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| silentflight | 3 | 3 / 3 | 3 / 3 | M3 / M3 | 3 / 3 | M3 / M3 | - | at the top |
| results | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| matesram | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| contribleaves | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| contribdies | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| takeoverfire | 2 | 3 / 8 | 3 / 3 | I1 M2 / M3 | 0 / 0 | - | - | step 3: fly 3 stock, 3 ours |
| map1 | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| map2 | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| map3 | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| map4 | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| map5 | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| map6 | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| map7 | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| map8 | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| map9 | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| takeoverback | 0 | 0 / 8 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 0 ours |
| takeoverfull | 0 | 0 / 31 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 0 ours |
| lowphasers | 3 | 3 / 13 | 3 / 3 | D3 / D2 I1 | 3 / 3 | D3 / D3 | - | at the top |
| blindbeam | 3 | 12 / 12 | 3 / 3 | D2 I1 / D2 I1 | 3 / 3 | D3 / D3 | - | at the top |
| wreckmoves | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| assist | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| tie | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| uvn | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| rejoinscores | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| ffa3 | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| torpedoleave | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| helm | 3 | 3 / 3 | 3 / 3 | M3 / M3 | 3 / 3 | M3 / M3 | - | at the top |
| turns | 3 | 3 / 3 | 3 / 3 | D1 I2 / D1 M2 | 3 / 3 | D1 I2 / I2 M1 | - | at the top |
| refire | 1 | 3 / 3 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
