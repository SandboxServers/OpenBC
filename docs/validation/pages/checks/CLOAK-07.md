# CLOAK-07: A damaged cloaking device refuses and drops the cloak at the same condition as on the original, before cloaking and while hidden. Waiting for the pilot's proof.

[All checks](../README.md) > [Cloaking and visibility](../categories/cloaking-and-visibility.md) > CLOAK-07

> [!NOTE]
> **Prefinal**: this check matches the original in paired games, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Damage the cloaking device below its disabled threshold without destroying it, once before engaging and once while hidden, then repair it

**It passes when:** Cloak refused and dropped at the same condition on host and observers, no return to hidden while disabled, cloak possible again after repair

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 27 runs listed here (scene cloakhidden) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Device at half, set by the original host's pilot, then asked to cloak (scene cloakorder 2, enb2, packets): the player's game sends cloak on at once although the device is disabled, the original host leaves the shields up, the others see the device switched on, and the ship cloaks by itself once repair passes the threshold, with no further word from the player. Ours cloaked any device with condition left and took the shields off while the player's screen showed them up; fixed (test_registry: damaged_cloak_waits_for_repair). At first the fix could not be held against the original, since only the original's host could set a condition. Our server takes the same damage order now: farm 2026-12-29, scenes cloakorder and cloakhidden (damaged while cloaked), 3 pairs each matched; undrawn then. 30 December, scene cloakorder on 48482009, three pairs with packets (cl-48-1 to 3): the device's state on both screens the same at the same moments. Inconclusive: in two pairs the cloaking player's game sent nothing (0x0A) at the order to cloak on ours, where in all three runs of the original and one of ours it did; to be read before this half counts again. (cloakhidden drawn was flown on 31 December, below.) The message missing in ours pairs 1 and 2 of cloakorder, read by message checks over 50 recorded cloak scenes: the cloaking player's own game, on either server, sometimes never sends 0x0A for its cloaking device at all, settled before the server has answered anything about the ship (silent from the start in 8 of 27 such ships on the original and 8 of 23 on ours; why, inside the game, is not found). So that message can only be compared between runs that agree at the ship's appearance. 31 December, main 846a6f8e: cloakorder three tapped pairs (campaign/846a6f8/pk-846a6f8-*) and cloakhidden three drawn pairs (ours nd-4848200-*, flown with 846a6f8e, originals na-846a6f8-*) all matched against three runs of the original. The device was damaged to half health in both scenes: one condition below the disabled threshold, not the threshold itself. A second session (flight forensics, 31 December) re-graded the pairs and read them: stands. Reopened 31 December (review of the records): the check asks for refusal and drop at the same condition, and half health alone cannot show where each server draws the line (75 percent; as measured, refused and dropped at 600 of 800 and below, cloaking at 608). To do: scene cloakline, three drawn pairs: just below, at and just above 75 percent, for refusing and for dropping. 31 December: scene cloakline, three drawn pairs (cl846-1 to 3) matched. With the repair crews stopped, on both servers the Bird of Prey stays uncloaked when asked at 592 and at 600 of 800 and cloaks at 608; cloaked, it stays at 608 and drops at 600. Second reading (flight forensics, 31 December): stands. 2 January: waiting for the pilot's proof (c27bac03724a and 08a52318d478 are being proven against fd340aaedc77, 12 a side); without c27bac03724a the threshold pairs are only on 347f5f79d2a5, which has no proof either; six undrawn pairs of 29 December are left. If the proof fails this opens again.

**Finding:** checked

**Note:** Found by the source audit of 2026-12-27

**Fixed or seen in:** 846a6f8e

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-j496bu-11-cloakorder"></a>j496bu-11-cloakorder<br><a id="run-j496bu-21-cloakorder"></a>j496bu-21-cloakorder<br><a id="run-j496bu-31-cloakorder"></a>j496bu-31-cloakorder | 2027-01-01 | damaged before cloaking | cloakorder 2 65cefa9b | original 1.1 dedicated server 81d884e1922c | 67544883 18c19207a7d2 | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original), re-flown with the hull trace of #496 |
| <a id="run-j496b-11-cloakline"></a>j496b-11-cloakline<br><a id="run-j496b-21-cloakline"></a>j496b-21-cloakline<br><a id="run-j496b-31-cloakline"></a>j496b-31-cloakline | 2027-01-01 | at the threshold, refusing and dropping | cloakline 1 bd7a2884 | original 1.1 dedicated server 81d884e1922c | 67544883 18c19207a7d2 | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original), re-flown with the hull trace of #496 |
| <a id="run-j496b-11-cloakhidden"></a>j496b-11-cloakhidden<br><a id="run-j496b-21-cloakhidden"></a>j496b-21-cloakhidden<br><a id="run-j496b-31-cloakhidden"></a>j496b-31-cloakhidden | 2027-01-01 | damaged while cloaked | cloakhidden 1 07e4822c | original 1.1 dedicated server 81d884e1922c | 67544883 18c19207a7d2 | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original), re-flown with the hull trace of #496 |
| <a id="run-pk846-cl-1"></a>pk846-cl-1<br><a id="run-pk846-cl-2"></a>pk846-cl-2<br><a id="run-pk846-cl-3"></a>pk846-cl-3 | 2026-12-31 | damaged before cloaking | cloakorder 2 65cefa9b | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original) |
| <a id="run-na846-ch-1"></a>na846-ch-1<br><a id="run-na846-ch-2"></a>na846-ch-2<br><a id="run-na846-ch-3"></a>na846-ch-3 | 2026-12-31 | damaged while cloaked | cloakhidden 1 07e4822c | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original) |
| <a id="run-cl846-1"></a>cl846-1<br><a id="run-cl846-2"></a>cl846-2<br><a id="run-cl846-3"></a>cl846-3 | 2026-12-31 | at the threshold, refusing and dropping | cloakline 1 bd7a2884 | original 1.1 dedicated server 81d884e1922c | 846a6f8e | Matched | same on both (tools/stock_controls.py --compare --scatter, the original's runs of the same scene) |
| <a id="run-cl-48-1"></a>cl-48-1<br><a id="run-cl-48-2"></a>cl-48-2<br><a id="run-cl-48-3"></a>cl-48-3 | 2026-12-30 | damaged before it cloaks | cloakorder 2 65cefa9b | original 1.1 dedicated server 81d884e1922c | 48482009 | Inconclusive | The cloak device's state on both screens alike, at the same moments (refused, then engaging by itself after repair) |
| <a id="run-m3b1-cloakorder"></a>m3b1-cloakorder<br><a id="run-m3b2-cloakorder"></a>m3b2-cloakorder<br><a id="run-m3b3-cloakorder"></a>m3b3-cloakorder | 2026-12-29 | damaged before it cloaks | cloakorder 2 65cefa9b | original 1.1 dedicated server 81d884e1922c | e283e1d (main) 6f4edf45db97 | Matched | Refused and engaging by itself after repair, alike in every step. |
| <a id="run-m3b1-cloakhidden"></a>m3b1-cloakhidden<br><a id="run-m3b2-cloakhidden"></a>m3b2-cloakhidden<br><a id="run-m3b3-cloakhidden"></a>m3b3-cloakhidden | 2026-12-29 | damaged while cloaked | cloakhidden 1 07e4822c | original 1.1 dedicated server 81d884e1922c | e283e1d (main) 6f4edf45db97 | Matched | Dropped at once, stays off while below what it needs, cloaks again when asked after repair. |
