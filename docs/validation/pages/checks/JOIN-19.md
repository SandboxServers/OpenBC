# JOIN-19: A changed game program file and a different game version are refused alike.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-19

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Join with another App.pyc and with another game version. Read the client's text

**It passes when:** Match message, name or version in it, text on the screen and the disconnect

## Proof

**Undrawn, not proven the same as drawn:** 6 of the 9 runs listed here (scene otherversion) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Another App.pyc: refused alike with the file's name, three pairs (fights-m1-files, app). Another game version: refused alike, three pairs (fights-m0, VM1 to VM3, scene otherversion, 31 December): the same text (Your version of the game is different than the host's version: 60), the same two messages before it, no game, about 1.3 s after starting, and the player already in stays. The other version is made on the wire: the test link changes the version hash in the joiner's first checksum answer, so no second game version was run. The message bytes themselves were not compared.

**Note:** Found by the source audit of 2026-12-27

**Issue:** 220

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-otherversion-VT1-JOIN-19"></a>otherversion-VT1-JOIN-19<br><a id="run-otherversion-VT2-JOIN-19"></a>otherversion-VT2-JOIN-19<br><a id="run-otherversion-VT3-JOIN-19"></a>otherversion-VT3-JOIN-19 | 2027-01-02 | another version joins, screening | otherversion 1 292053b8 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Matched | matched, screening |
| <a id="run-otherversion-VM1"></a>otherversion-VM1<br><a id="run-otherversion-VM2"></a>otherversion-VM2<br><a id="run-otherversion-VM3"></a>otherversion-VM3 | 2026-12-31 | another game version | otherversion 1 292053b8 | original 1.1 dedicated server 81d884e1922c | fb9dea44 | Matched | turned away on both with the same text about 1.3 s after starting; the player already in stays |
| <a id="run-files-app1"></a>files-app1<br><a id="run-files-app2"></a>files-app2<br><a id="run-files-app3"></a>files-app3 | 2026-12-28 | another App.pyc |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 4b2a0b3 | Matched | refused with the same text naming the same file; let in once the file is as it was |
