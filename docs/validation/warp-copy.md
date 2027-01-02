# The other player's copy of a warped ship (DIFF-58)

A player waiting where a ship warps in sees it, on the original, appear far off and slide into place
for about 5 seconds; ours shows it at its place at once. Ours is kept for now; Steve's to decide.

**Cause.** After the warp order the original's host goes on sending every other player the ship's
positions for about 3 s, two of them at warp speed. Their games run the copy on with that speed.
Ours stops at the order, because the ship counts as in warp from then on.

Build `f18ad5a3`, Mission1 map 8, packet record, 2 January 2027 (UTC). The farthest the copy was
from the region's middle along y in the 9 s after the ship arrived, in game units:

| Where the watcher is | Runs | Original | Ours |
|---|---|---|---|
| waiting in the arrival region (`warpcopyahead`, `B:/openbc/farm/warpcopyahead`) | 3 pairs | 2,889, 3,607, 9,044 | 76, 150, 238 |
| in the departure region, so does not see it (`warpcopy`, `B:/openbc/farm/warpcopy`) | 3 pairs | 67,572, 78,321, 78,770 | 58, 104, 678 |

Left out: `a31` of the waiting scene, where the watcher's ship was destroyed and was not waiting.
In the fourth counted waiting run (`a41`, original) the arriving ship was destroyed 3.5 s after
arriving; its first seconds are counted. Not measured: what the pictures look like on a drawn screen.
