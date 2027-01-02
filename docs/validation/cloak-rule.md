# CLOAK-01 to CLOAK-06: the rule for what was left open, written before the judged flights

Written on 1 January 2027, after one trial pair of each scene (`ckprobe`, they do not count) and before any judged
flight. Three pairs of each scene, undrawn, our server at `025a80d3`. Times are read from each game's own log, ten
lines a second. "Hidden" is the log's cloak state 1010, "visible" 0000. A run that crashed, stopped, lost a line of its
steps or answered anything but what the step expects does not count and is flown again.

| Check | Scene | Reading | Pass |
|---|---|---|---|
| 01 | cloakswitch | From the order on the owner's screen: shields off, hidden; after the decloak order: visible, shields on; with shields raised and lowered | The medians of ours and the original's at most 0.3 s apart, each |
| 01 | cloakswitch | The same changes on the other player's screen, counted from the owner's | At most 0.5 s apart |
| 01, 02 | cloakswitch | The other player's lock: gone after they see the ship hidden, back after they see it appear | Every one within 1.2 s on both servers (their game looks once a second). The medians are reported, not judged |
| 03 | cloakswitch | Trigger held from the decloak order on, for each of the three groups: the first shot | On both servers in every run, the medians at most 0.3 s apart |
| 03 | cloakswitch | What each of the three volleys takes from the target's shield facing | The medians at most 3 points apart |
| 04 | cloaklostin, cloaklostout | Nothing the owner sends arrives for 20 s, and in that time they cloak, or decloak. The other player sees the change after the connection is back, and never in between | Within 1 s in every run on both |
| 04 | both | The owner's state and the other player's at the end of each later step | The same on both servers |
| 05 | cloakheld | The tractor beam on a ship that hides; asked for while it is hidden; asked for when it is back | Off within 0.5 s of hidden; none; on again. In every run on both |
| 05 | cloakheld | A Sovereign runs into the hidden ship | A collision in every run on both; the hidden ship's hull loss at most 2 points from the original's range |
| 05 | cloakshot | Torpedoes the shooter sees leave at least 0.4 s before the ship is hidden | They hit, at rest and flying on, in every run on both |
| 05 | cloakedge | Torpedoes that leave within 0.4 s of hidden or later | Hits and misses counted per server, with each one's path on the original's host (that path could not be recorded, see the result). Expected from the source: the original's turn to the map's centre if its host holds the ship as hidden when they start, ours go on to the ship. Counted, no pass or fail: if it is so it is a difference to be mended or decided |
| 06 | cloakseen | A newcomer asks for the ship as a target while it is hidden, by name and with the next-target key | By name it is held for less than 1.2 s, with the key not at all, in every run on both |
| 06 | cloakseen | The same while it appears, when it is visible and while it hides | Held until the ship is hidden, in every run on both |

**Left out.** A blast while hidden: players' ships have none in multiplayer (DAMAGE-06). What a player sees of the
fade: undrawn flights do not show it.

## Result (1 January 2027, 22:45): every judged reading passes

Three pairs of each of the seven scenes, `ck1` to `ck3`, 42 flights; all counted, none crashed or stopped. "Original / ours".

| Check | Reading | Original | Ours |
|---|---|---|---|
| 01 | Hidden after the order, median of 15 | 5.29 s | 5.29 s |
| 01 | Shields off after the order | 0.29 s | 0.20 s |
| 01 | Visible, and shields on, after the decloak order | 4.89 s, 5.89 s | 4.88 s, 5.88 s |
| 01 | The same with shields lowered before, three cloaks | 5.30, 4.90, 5.89 s | 5.30, 4.89, 5.89 s |
| 01 | Other player's screen after the owner's: hidden, shields off | 0.15, 0.12 s | 0.00, 0.00 s |
| 01, 02 | Lock gone after seen hidden: median, longest of 18 | 0.14, 0.30 s | 0.20, 0.31 s |
| 01, 02 | Lock back after seen appearing: median, longest of 18 | 0.66, 1.00 s | 0.59, 0.91 s |
| 03 | First shot after the trigger: torpedoes, phasers, cannons | 0.11, 0.10, 0.09 s | 0.09, 0.11, 0.09 s |
| 03 | Shield facing lost, points: torpedoes, phasers, cannons | 51.0, 23.5, 23.5 | 51.0, 23.9, 23.5 |
| 04 | A cloak lost for 20 s, seen after the connection is back | 0.21 to 0.69 s | 0.23 to 0.61 s |
| 04 | A decloak lost for 20 s | 0.23 to 0.72 s | 0.11 to 0.54 s |
| 05 | Tractor beam: off as the ship is hidden, none to be had, on again after | 3 of 3 | 3 of 3 |
| 05 | Hull a rammed hidden ship loses | 9.8 to 10.2 % | 9.8 to 10.2 % |
| 05 | Torpedoes that left 0.4 s or more before hidden (`cloakshot`): how many, and volleys with fewer hits than that | 28, none | 29, none |
| 06 | Target by name while hidden: held for | 0.1 to 0.3 s | 0.2 to 0.3 s |
| 06 | With the next-target key while hidden; while appearing, visible or hiding | none; held until hidden | the same |

The lock: whether ours gives it back sooner (CLOAK-02's open question) shows no difference in 18 decloaks a side.

### Torpedoes at the last moment (counted, not judged)

`cloakedge` again with the packets recorded, four pairs (`edgetap1` to `edgetap4`), as only the packet says whether a
torpedo left with a lock. Counted from the owner's first "cloaked" on the wire; a ship is hidden about 5 s after that.

| Left | Original | Ours |
|---|---|---|
| With a lock, before 5.0 s | 12 of 12 hit | 14 of 14 hit |
| With a lock, 5.0 s or later | 7 of 10 hit | 10 of 10 hit |
| Without a lock | none seen | 0 of 2 hit |

Without a lock a torpedo flies straight on and misses; that is as it should be. The three that left the original's ship
with a lock and missed fit its source: a torpedo goes to where it last saw a hidden ship (`Torpedo::SteerTowardTarget`),
and that place starts as the map's centre (`lastAimPoint` in the constructor). One that the host first steers when it
already holds the ship as hidden turns away. Ours starts with the ship's own place (`bc_torpedo_spawn`) and hits.

**Shown:** the original can miss there, ours has not. **Inferred from the source:** why. Ten a side are too few to call
the difference shown by count alone (seven against ten could be chance), and the host's own copy of the torpedo was not
recorded: the pilot writes torpedoes down only in a game that has a ship. It concerns torpedoes of the last tenths of a
second before a ship is hidden. Advice: keep ours; the map's centre is no place anybody aimed at.
