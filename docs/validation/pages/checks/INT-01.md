# INT-01: A cloak running out of power under torpedo fire showed the same order of events on both servers in two of three undrawn pairs; drawn runs still owed.

[All checks](../README.md) > [Interactions](../categories/interactions.md) > INT-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** A cloaked ship runs out of battery while a torpedo tracks it

**It passes when:** Power, cloak, guidance and what each observer sees agree in order and time

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene cloakdry) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 TG1-3 (cloakdry, ebd431b4), undrawn. Rule: order of cloak falling, torpedoes arriving and damage on each screen.

**Test or tool:** tools/staged_fights.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-cloakdry-TG1-INT-01"></a>cloakdry-TG1-INT-01<br><a id="run-cloakdry-TG2-INT-01"></a>cloakdry-TG2-INT-01<br><a id="run-cloakdry-TG3-INT-01"></a>cloakdry-TG3-INT-01 | 2027-01-01 | cloak runs dry under torpedoes | cloakdry 3 815efaf7 | original 1.1 dedicated server 81d884e1922c | ebd431b4 | Inconclusive | two pairs match through cloak, dry battery, cloak falling and the torpedoes' damage; the first differs only in how soon the cloak shows one second after the order |
