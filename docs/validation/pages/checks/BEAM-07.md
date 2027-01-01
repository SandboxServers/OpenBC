# BEAM-07: Fourteen ships' phasers hurt the same systems on both, but for one at the very edge of its reach; a CardHybrid does a few percent more on ours.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Hold the beam of each ship on a Sovereign from behind and from the side

**It passes when:** The same systems lose health on both hosts, among them the aft tubes and those next to the warp core

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene beamsys, beamsysakira, beamsysamb, 12 more) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Before 6e85cbf every beam hit had a radius of 0.25 and the Sovereign's aft tubes fell to 17 to 24 percent, where the original keeps them whole (k runs). Each bank now has its script's radius. To do: paired runs that look at the systems, which no scene's verdict does yet 30 December, every ship with phasers that a player can fly, each against a Sovereign without shield generator, from behind and from the side (scenes beamsys*, three pairs and more, programs of 0bf80ace): the same systems lose health, the aft torpedoes on neither. Amounts lie in or beside the original's own spread; CardHybrid's hull loses about 3 percent more on ours (2 of 6 pairs unconfirmed), and Kessok Light sits at the heavy end of a spread the original itself has (79 to 94 percent hull). Sovereign on Sovereign side on, Aft Tractor 1 is hurt on ours in 6 of 6 pairs and on the original in none: our hit point lies on the stock model, 0.400 from the tractor's damage point, which reaches 0.4, so fractions of a thousandth decide. With the side position 3 units forward (scene beamsyssovoff, 0.412 away) neither is hurt, 3 of 3 matched. Not shown: where exactly the original's own hit point lies, and why the CardHybrid does more. The starbase was not flown. The flights were handed in with --new-pilot; both records of each pair name pilot fd340aaedc77, whose proof as the reference came afterwards.

**Finding:** fixed

**Note:** Found by the source audit of 2026-12-27 Issue #219 is closed into this check (31 December): what remains of it is the Sovereign's Aft Tractor 1 under a Sovereign's beams from the side, 0.400 from our hit point where it reaches 0.4.

**Issue:** 219

**Fixed or seen in:** 6e85cbf

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-UC1-beamsyssovoff"></a>UC1-beamsyssovoff<br><a id="run-UC2-beamsyssovoff"></a>UC2-beamsyssovoff<br><a id="run-UC3-beamsyssovoff"></a>UC3-beamsyssovoff | 2026-12-30 | Sovereign, side position 3 units forward | beamsyssovoff 1 cb7729e4 | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamoff) 55508a5d4a9a | Matched | Verdict of the pair: matched, against all the original runs of the scene. |
| <a id="run-TZ1-beamsyssov"></a>TZ1-beamsyssov<br><a id="run-TZ2-beamsyssov"></a>TZ2-beamsyssov<br><a id="run-TZ3-beamsyssov"></a>TZ3-beamsyssov<br><a id="run-UA1-beamsyssov"></a>UA1-beamsyssov<br><a id="run-UA2-beamsyssov"></a>UA2-beamsyssov<br><a id="run-UA3-beamsyssov"></a>UA3-beamsyssov | 2026-12-30 | Sovereign | beamsyssov 1 2f2e920a | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Different | The same systems but one, at the very edge of its reach. |
| <a id="run-TZ2-beamsysklight"></a>TZ2-beamsysklight<br><a id="run-TZ3-beamsysklight"></a>TZ3-beamsysklight<br><a id="run-UA3-beamsysklight"></a>UA3-beamsysklight | 2026-12-30 | Kessok Light | beamsysklight 1 fe8b7e08 | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Matched | Verdict of the pair: matched, against all the original runs of the scene. |
| <a id="run-TZ1-beamsyskeldon"></a>TZ1-beamsyskeldon<br><a id="run-TZ2-beamsyskeldon"></a>TZ2-beamsyskeldon<br><a id="run-TZ3-beamsyskeldon"></a>TZ3-beamsyskeldon<br><a id="run-UA1-beamsyskeldon"></a>UA1-beamsyskeldon<br><a id="run-UA2-beamsyskeldon"></a>UA2-beamsyskeldon<br><a id="run-UA3-beamsyskeldon"></a>UA3-beamsyskeldon | 2026-12-30 | Keldon | beamsyskeldon 1 8298acba | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Matched | Verdict of the pair: matched, against all the original runs of the scene. |
| <a id="run-TZ2-beamsyshybrid"></a>TZ2-beamsyshybrid<br><a id="run-UA1-beamsyshybrid"></a>UA1-beamsyshybrid<br><a id="run-UA2-beamsyshybrid"></a>UA2-beamsyshybrid<br><a id="run-UA3-beamsyshybrid"></a>UA3-beamsyshybrid | 2026-12-30 | CardHybrid | beamsyshybrid 1 12c5b18e | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Matched | Verdict of the pair: matched, against all the original runs of the scene. |
| <a id="run-TZ1-beamsysklight"></a>TZ1-beamsysklight<br><a id="run-UA1-beamsysklight"></a>UA1-beamsysklight<br><a id="run-UA2-beamsysklight"></a>UA2-beamsysklight | 2026-12-30 | Kessok Light | beamsysklight 1 fe8b7e08 | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Inconclusive | Verdict of the pair: inconclusive, against all the original runs of the scene. |
| <a id="run-TZ1-beamsyswarbird"></a>TZ1-beamsyswarbird<br><a id="run-TZ2-beamsyswarbird"></a>TZ2-beamsyswarbird<br><a id="run-TZ3-beamsyswarbird"></a>TZ3-beamsyswarbird | 2026-12-30 | Warbird | beamsyswarbird 1 90bb2d53 | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Matched | Verdict of the pair: matched, against all the original runs of the scene. |
| <a id="run-TZ1-beamsysshuttle"></a>TZ1-beamsysshuttle<br><a id="run-TZ3-beamsysshuttle"></a>TZ3-beamsysshuttle | 2026-12-30 | Shuttle | beamsysshuttle 1 98f16fa0 | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Matched | Verdict of the pair: matched, against all the original runs of the scene. |
| <a id="run-TZ1-beamsysnebula"></a>TZ1-beamsysnebula<br><a id="run-TZ2-beamsysnebula"></a>TZ2-beamsysnebula<br><a id="run-TZ3-beamsysnebula"></a>TZ3-beamsysnebula | 2026-12-30 | Nebula | beamsysnebula 1 811b891f | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Matched | Verdict of the pair: matched, against all the original runs of the scene. |
| <a id="run-TZ1-beamsysmarauder"></a>TZ1-beamsysmarauder<br><a id="run-TZ2-beamsysmarauder"></a>TZ2-beamsysmarauder<br><a id="run-TZ3-beamsysmarauder"></a>TZ3-beamsysmarauder | 2026-12-30 | Marauder | beamsysmarauder 1 6308f2ed | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Matched | Verdict of the pair: matched, against all the original runs of the scene. |
| <a id="run-TZ1-beamsyskheavy"></a>TZ1-beamsyskheavy<br><a id="run-TZ2-beamsyskheavy"></a>TZ2-beamsyskheavy<br><a id="run-TZ3-beamsyskheavy"></a>TZ3-beamsyskheavy | 2026-12-30 | Kessok Heavy | beamsyskheavy 1 b22f84aa | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Matched | Verdict of the pair: matched, against all the original runs of the scene. |
| <a id="run-TZ1-beamsyshybrid"></a>TZ1-beamsyshybrid<br><a id="run-TZ3-beamsyshybrid"></a>TZ3-beamsyshybrid | 2026-12-30 | CardHybrid | beamsyshybrid 1 12c5b18e | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Inconclusive | Verdict of the pair: to be confirmed, against all the original runs of the scene. |
| <a id="run-TZ1-beamsysgalor"></a>TZ1-beamsysgalor<br><a id="run-TZ2-beamsysgalor"></a>TZ2-beamsysgalor<br><a id="run-TZ3-beamsysgalor"></a>TZ3-beamsysgalor | 2026-12-30 | Galor | beamsysgalor 1 f734b601 | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Matched | Verdict of the pair: matched, against all the original runs of the scene. |
| <a id="run-TZ1-beamsysamb"></a>TZ1-beamsysamb<br><a id="run-TZ2-beamsysamb"></a>TZ2-beamsysamb<br><a id="run-TZ3-beamsysamb"></a>TZ3-beamsysamb | 2026-12-30 | Ambassador | beamsysamb 1 74d667c0 | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Matched | Verdict of the pair: matched, against all the original runs of the scene. |
| <a id="run-TZ1-beamsysakira"></a>TZ1-beamsysakira<br><a id="run-TZ2-beamsysakira"></a>TZ2-beamsysakira<br><a id="run-TZ3-beamsysakira"></a>TZ3-beamsysakira | 2026-12-30 | Akira | beamsysakira 1 5959ce95 | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Matched | Verdict of the pair: matched, against all the original runs of the scene. |
| <a id="run-TZ2-beamsysshuttle"></a>TZ2-beamsysshuttle | 2026-12-30 | Shuttle | beamsysshuttle 1 98f16fa0 | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Inconclusive | Verdict of the pair: to be confirmed, against all the original runs of the scene. |
| <a id="run-TW1-beamsysvor"></a>TW1-beamsysvor<br><a id="run-TW2-beamsysvor"></a>TW2-beamsysvor<br><a id="run-TW3-beamsysvor"></a>TW3-beamsysvor<br><a id="run-TY1-beamsysvor"></a>TY1-beamsysvor<br><a id="run-TY2-beamsysvor"></a>TY2-beamsysvor<br><a id="run-TY3-beamsysvor"></a>TY3-beamsysvor<br><a id="run-TY4-beamsysvor"></a>TY4-beamsysvor | 2026-12-30 | Vor'cha | beamsysvor 1 a65a757f | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Matched | Verdict of the pair: matched, against all the original runs of the scene. |
| <a id="run-TW2-beamsys"></a>TW2-beamsys<br><a id="run-TW3-beamsys"></a>TW3-beamsys | 2026-12-30 | Galaxy | beamsys 1 bd1d1c98 | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Inconclusive | Verdict of the pair: inconclusive, against all the original runs of the scene. |
| <a id="run-TW1-beamsys"></a>TW1-beamsys | 2026-12-30 | Galaxy | beamsys 1 bd1d1c98 | original 1.1 dedicated server 81d884e1922c | 0bf80ace (beamsys) 55508a5d4a9a | Matched | Verdict of the pair: matched, against all the original runs of the scene. |
