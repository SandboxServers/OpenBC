# CONTACT-10: Not tested: after a ram the original sends a recorded position in place of the present one.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-10

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Ram another player and read the first position each client sends after the contact

**It passes when:** It is the pose at the moment of contact, sent once, before the bounce. Our copy and the observers do not jump

## Proof

CreateUpdateMessage (L3445) sends the recorded pose in place of the present one; CONTACT-02 only looks at damage and impulse

**Note:** Found by the source audit of 2026-12-27
