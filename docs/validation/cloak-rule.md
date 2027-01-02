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
| 05 | cloakedge | Torpedoes that leave within 0.4 s of hidden or later | Hits and misses counted per server, with each one's path on the original's host. Expected from the source: the original's turn to the map's centre if its host holds the ship as hidden when they start, ours go on to the ship. Counted, no pass or fail: if it is so it is a difference to be mended or decided |
| 06 | cloakseen | A newcomer asks for the ship as a target while it is hidden, by name and with the next-target key | By name it is held for less than 1.2 s, with the key not at all, in every run on both |
| 06 | cloakseen | The same while it appears, when it is visible and while it hides | Held until the ship is hidden, in every run on both |

**Left out.** A blast while hidden: players' ships have none in multiplayer (DAMAGE-06). What a player sees of the
fade: undrawn flights do not show it.
