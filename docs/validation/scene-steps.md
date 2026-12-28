# Which step each scene is on

Written by `tools/scene_steps.py`; do not edit. Steps: 1 drawn, 2 undrawn at speed 1, 3 undrawn
and faster. Runs are valid runs on the original / on ours, of the scene's newest version, all made
with the same pilot, helper, scripts and game. A step counts with 3 valid runs on both servers
and the steps before it. **Step** is what the counts reach; it says nothing about the grades, and
the lists are only added to by hand.

Grades are of the newest 10 runs of a step against earlier steps of the same server (M matched,
I inconclusive, D different, N no comparison), original / ours.

Scenes by the step their counts reach: 0: 51, 1: 14, 2: 10, 3: 1, of 76.

A scene can be listed and show a low step: it was proven with an older pilot or helper, or with
fewer runs a step than are asked for now.

Not in this table: runs with `--link`, `--lose` or `--tap` (never faster than real time), runs with a
bot, and the runners that are not scenes (`stock_world.py`, `stock_leave.py`, `stock_seats.py` and
the like).

| Scene | Step | Drawn | Undrawn | Grades, step 2 | Fast | Grades, step 3 | Listed | What it takes |
|---|---|---|---|---|---|---|---|---|
| controls | 2 | 3 / 3 | 3 / 3 | M3 / M3 | 0 / 0 | - | undrawn, x4 | step 3: fly 3 stock, 3 ours |
| deaths | 0 | 0 / 0 | 6 / 6 | - | 2 / 3 | I2 / I3 | undrawn, x4 | step 1: fly 3 stock, 3 ours |
| frags | 0 | 1 / 1 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 2 stock, 2 ours |
| time | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| teams | 0 | 1 / 1 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 2 stock, 2 ours |
| teamshits | 0 | 8 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 0 stock, 3 ours |
| mates | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| late | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| shields | 2 | 9 / 9 | 9 / 9 | I2 M7 / I9 | 0 / 0 | - | undrawn, x4 | step 3: fly 3 stock, 3 ours |
| manual | 0 | 3 / 0 | 0 / 0 | - | 0 / 0 | - | - | never: a person plays it at the screen |
| hull | 1 | 3 / 6 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| volley | 0 | 2 / 1 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 1 stock, 2 ours |
| rammed | 2 | 3 / 3 | 3 / 3 | D3 / D3 | 0 / 0 | - | - | step 3: fly 3 stock, 3 ours; needs speed-1 halts for a limit |
| match | 0 | 0 / 0 | 6 / 6 | - | 1 / 2 | I1 / D2 | undrawn | step 1: fly 3 stock, 3 ours |
| ram | 2 | 3 / 4 | 3 / 3 | M3 / I3 | 0 / 0 | - | undrawn, x4 | step 3: fly 3 stock, 3 ours |
| ramhits | 0 | 96 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 0 stock, 3 ours |
| drain | 1 | 3 / 3 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| arcs | 2 | 3 / 3 | 3 / 3 | I3 / I3 | 0 / 0 | - | undrawn, x4 | step 3: fly 3 stock, 3 ours |
| arcsbot | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| evening | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| observer | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| reopen | 0 | 0 / 3 | 0 / 3 | - / I3 | 0 / 0 | - | - | step 1: fly 3 stock, 0 ours |
| leaving | 2 | 3 / 3 | 3 / 3 | M3 / M3 | 0 / 0 | - | undrawn, x4 | step 3: fly 3 stock, 3 ours; needs speed-1 halts for a limit |
| holes | 2 | 3 / 3 | 3 / 3 | M3 / M3 | 0 / 0 | - | undrawn, x4 | step 3: fly 3 stock, 3 ours; needs speed-1 halts for a limit |
| starbase | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbasefalls | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbasefires | 2 | 3 / 3 | 3 / 3 | I3 / I3 | 0 / 0 | - | undrawn, x4 | step 3: fly 3 stock, 3 ours; needs speed-1 halts for a limit |
| starbaseshared | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| cloaks | 0 | 0 / 0 | 0 / 0 | - | 6 / 8 | - | undrawn, x4 | step 1: fly 3 stock, 3 ours |
| takeover | 1 | 9 / 3 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| takeoverlate | 1 | 3 / 3 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| roundwait | 0 | 0 / 0 | 0 / 1 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| restartwreck | 2 | 3 / 3 | 3 / 3 | M3 / M3 | 0 / 0 | - | undrawn | step 3: fly 3 stock, 3 ours; needs speed-1 halts for a limit |
| starbaserestart | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbaselate | 0 | 0 / 3 | 0 / 3 | - / I3 | 0 / 0 | - | - | step 1: fly 3 stock, 0 ours |
| torpedolate | 0 | 0 / 3 | 0 / 3 | - / D3 | 0 / 0 | - | - | step 1: fly 3 stock, 0 ours |
| starbaseburning | 0 | 3 / 0 | 3 / 0 | I3 / - | 0 / 0 | - | - | step 1: fly 0 stock, 3 ours |
| starbasecloak | 2 | 3 / 3 | 3 / 3 | I3 / I3 | 0 / 0 | - | - | step 3: fly 3 stock, 3 ours; needs speed-1 halts for a limit |
| starbaseliving | 3 | 3 / 3 | 3 / 3 | I3 / M3 | 3 / 3 | I2 M1 / M3 | undrawn, x4 | at the top |
| recharge | 1 | 3 / 3 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| decloaks | 1 | 6 / 6 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| underfire | 1 | 3 / 3 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| cloakdamage | 0 | 1 / 1 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 2 stock, 2 ours |
| birdburst | 1 | 3 / 3 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| cloakorder | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| alertburst | 0 | 2 / 2 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 1 stock, 1 ours |
| cloakfire | 1 | 3 / 3 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| repairs | 1 | 3 / 3 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| reload | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbasetwo | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbaserounds | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbasedyingkill | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbasetimeup | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbaseblind | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| starbasefull | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| chatfoes | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| chatmates | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| silentflight | 1 | 3 / 3 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| results | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| matesram | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| contribleaves | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| contribdies | 0 | 0 / 0 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 3 ours |
| takeoverfire | 1 | 8 / 24 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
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
| takeoverfull | 0 | 0 / 23 | 0 / 0 | - | 0 / 0 | - | - | step 1: fly 3 stock, 0 ours |
| lowphasers | 1 | 3 / 13 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
| blindbeam | 1 | 12 / 12 | 0 / 0 | - | 0 / 0 | - | - | step 2: fly 3 stock, 3 ours |
