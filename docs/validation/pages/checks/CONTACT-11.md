# CONTACT-11: On Multi1 a ship behind a fixed asteroid loses nothing, as on the original. Multi6, shots at the asteroid and a torpedo that meets one in flight are untried.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-11

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** On Multi1 and Multi6 fire beams and torpedoes at a ship behind one of the fixed asteroids, and at the asteroid

**It passes when:** The asteroid stops them on the host as on both screens, the ship behind it loses nothing. Same 54 places on every machine

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene asteroidshot) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Each machine makes them from the same random seed and nothing is sent (Multi1.py:84, Multi6_S.py:45). CONTACT-07 is about asteroid fields, which these two maps do not use. Multi1, asteroid 27, three pairs (scene asteroidshot, fights-m0 RL1 to RL3, 31 December): with the rock between, phasers held and a torpedo ordered, the other ship loses nothing and the stock game launches no torpedo, on both servers; 15 off that line the same orders take the front shield to about 72 and launch four torpedoes, on both. To do: Multi6, firing at the asteroid itself, a torpedo already flying into one, and whether all 54 places are the same on every machine.

**Note:** Found by the source audit of 2026-12-27

**Issue:** 218

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-asteroidshot-VL1-CONTACT-11"></a>asteroidshot-VL1-CONTACT-11<br><a id="run-asteroidshot-VL2-CONTACT-11"></a>asteroidshot-VL2-CONTACT-11<br><a id="run-asteroidshot-VL3-CONTACT-11"></a>asteroidshot-VL3-CONTACT-11 | 2027-01-02 | a shot at an asteroid, screening | asteroidshot 1 fd4a6f16 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Matched | matched, screening |
| <a id="run-asteroidshot-RL1"></a>asteroidshot-RL1<br><a id="run-asteroidshot-RL2"></a>asteroidshot-RL2<br><a id="run-asteroidshot-RL3"></a>asteroidshot-RL3 | 2026-12-31 | Multi1, ship behind fixed asteroid 27 | asteroidshot 1 fd4a6f16 | original 1.1 dedicated server 81d884e1922c | fb9dea44 | Matched | rock between: nothing lost, no torpedo launched, on both; way clear: front shield to about 72 and four torpedoes, on both |
