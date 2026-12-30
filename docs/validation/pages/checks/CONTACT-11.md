# CONTACT-11: Not tested: shots blocked by the fixed asteroids on two maps, which each machine places by itself.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-11

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** On Multi1 and Multi6 fire beams and torpedoes at a ship behind one of the fixed asteroids, and at the asteroid

**It passes when:** The asteroid stops them on the host as on both screens, the ship behind it loses nothing. Same 54 places on every machine

## Proof

Each machine makes them from the same random seed and nothing is sent (Multi1.py:84, Multi6_S.py:45). CONTACT-07 is about asteroid fields, which these two maps do not use

**Note:** Found by the source audit of 2026-12-27

**Issue:** 218
