# JOIN-23: Full server: the original lets a returner in half-broken; ours gives them their silent seat of the same name. Decided by the owner on 2026-12-30 (DIFF-21).

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-23

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** A player's game is killed and started again at once while their seat fills the server; and a second game comes from a playing player's address

**It passes when:** Who is let in, what each screen lists and sees; nobody who is playing loses their place

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene housemate, killback) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

2026-12-30, menu joins, all games stating one home address. Killed and back, 2 seats (scene killback), three each: original lets them in, lists 'Beta' twice and their new ship is gone from the other screen about 8 s later; ours 'Too many players'. Second game from a playing player's address (scene housemate, three runs of the original): newcomer in and the first silently thrown out; newcomer timed out and the first still thrown out; newcomer timed out, the first unharmed. That is two games on ONE computer. Two computers in one house state different addresses: not flown, and by the source not hit by the original's rule. Ours with the proposed mend (369f20e8), three each: returner in once the old seat counted as silent, which the mend allows from 15 s (in the three flights it was removed after 22 s), one 'Beta', ship stays; two games on one computer both play. With the name compared too (fff882b5, three each, fights-life/nm1-3): killed and back, in twice; once refused because the restarted game drew the same connect key as before, which the lab's games can because their clocks start alike (the original picks the key at random, seeded from its clock). Another name from the same address (scene killother): refused all three, nobody put out; once seated and sent away by name, twice at the door on the same repeated key. Two games on one computer: all three play. On work/pr-16 f35367fd, joined with DIFF-24's leaving news (three each, fights-life/pj1-3): killed and back in all three, other name refused by name all three with nobody put out, two games on one computer all play; no script errors or crashes. Scene killother version 2 (16 s after the kill, games' clocks drawn apart, refusal by name required; fights-life/qa1-3): all three refused by the name.

**Finding:** seen

**Note:** Found by the campaign matches of 2026-12-30 (21 refusals by the own old seat)

**Fixed or seen in:** 7e07c049

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-life-st1-killback-mended"></a>life-st1-killback-mended<br><a id="run-life-st2-killback-mended"></a>life-st2-killback-mended<br><a id="run-life-st3-killback-mended"></a>life-st3-killback-mended | 2026-12-30 | killed-and-back | killback 1 54275d72 | original 1.1 dedicated server 81d884e1922c | 369f20e8 | Inconclusive | Ours with the proposed mend: old seat leaves after 22 s of silence, returner in, one Beta, their ship stays on the other screen |
| <a id="run-life-ss3-housemate"></a>life-ss3-housemate | 2026-12-30 | one-computer | housemate 1 131cef90 | original 1.1 dedicated server 81d884e1922c | 7e07c049 | Different | Original: newcomer timed out; the first player unharmed. Ours: all three play and see each other |
| <a id="run-life-ss2-housemate"></a>life-ss2-housemate | 2026-12-30 | one-computer | housemate 1 131cef90 | original 1.1 dedicated server 81d884e1922c | 7e07c049 | Different | Original: newcomer timed out; the first player thrown out all the same. Ours: all three play and see each other |
| <a id="run-life-sr2-killback"></a>life-sr2-killback<br><a id="run-life-sr3-killback"></a>life-sr3-killback | 2026-12-30 | killed-and-back | killback 1 54275d72 | original 1.1 dedicated server 81d884e1922c | 7e07c049 | Different | Original: let in, list names Beta twice, returner's ship gone from the other screen about 8 s after joining. Ours: 'Too many players' |
| <a id="run-life-sq1-housemate"></a>life-sq1-housemate | 2026-12-30 | one-computer | housemate 1 131cef90 | original 1.1 dedicated server 81d884e1922c | 7e07c049 | Different | Original: newcomer in; the first player silently thrown out. Ours: all three play and see each other |
| <a id="run-life-sp1-killback"></a>life-sp1-killback | 2026-12-30 | killed-and-back | killback 1 54275d72 | original 1.1 dedicated server 81d884e1922c | 406bc7f9 | Different | Original: let in, list names Beta twice, returner's ship gone from the other screen about 8 s after joining. Ours: 'Too many players' |
