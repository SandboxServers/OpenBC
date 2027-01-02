# CONTACT-10: Positions sent right after a ram fall in the same ranges on both servers; not yet held against each ship's own position.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-10

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Ram another player and read the first position each client sends after the contact

**It passes when:** It is the pose at the moment of contact, sent once, before the bounce. Our copy and the observers do not jump

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene ramwire) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 SA1-3 (ramwire, ebd431b4), undrawn, with the packets recorded.

**Note:** Found by the source audit of 2026-12-27

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-ramwire-VK1-CONTACT-10"></a>ramwire-VK1-CONTACT-10<br><a id="run-ramwire-VK2-CONTACT-10"></a>ramwire-VK2-CONTACT-10<br><a id="run-ramwire-VK3-CONTACT-10"></a>ramwire-VK3-CONTACT-10 | 2027-01-02 | after a ram, screening | ramwire 1 24e16266 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Inconclusive | paths after the ram differ within what the original's own runs nearly cover |
| <a id="run-ramwire-SA1-CONTACT-10"></a>ramwire-SA1-CONTACT-10<br><a id="run-ramwire-SA2-CONTACT-10"></a>ramwire-SA2-CONTACT-10<br><a id="run-ramwire-SA3-CONTACT-10"></a>ramwire-SA3-CONTACT-10 | 2027-01-01 | first position sent after a ram | ramwire 1 24e16266 | original 1.1 dedicated server 81d884e1922c | ebd431b4 | Inconclusive | first positions after the contact report lie in the same ranges (rammer 23.4 to 23.5 original, 23.5 to 24.2 ours; rammed 30.0 to 32.1 and 30.0 to 31.7); the rule's comparison with the sender's own game is not done, the clocks do not line up |
