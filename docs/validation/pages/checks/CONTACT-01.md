# CONTACT-01: Ramming and rocks hurt the same with the collision rule on and not at all with it off; projectiles not tried.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Toggle collision rule with allies, enemies, terrain and projectiles

**It passes when:** Compare actual contact response, damage, host flag and any exceptions for each pair

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene collideallyoff, collideallyon, collideoff, 3 more) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 CO1-3, 36 runs on d93e8ea4: enemies, team mates and an asteroid, rule on and off, alike.

**Test or tool:** tests/test_collision_damage.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-collideon-VB1-CONTACT-01"></a>collideon-VB1-CONTACT-01<br><a id="run-collideon-VB3-CONTACT-01"></a>collideon-VB3-CONTACT-01 | 2027-01-02 | collisions on, screening | collideon 1 023e3323 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Matched | matched, screening |
| <a id="run-collideon-VB2-CONTACT-01"></a>collideon-VB2-CONTACT-01 | 2027-01-02 | collisions on, screening | collideon 1 023e3323 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Inconclusive | screening: to be read |
| <a id="run-collideoff-VC1-CONTACT-01"></a>collideoff-VC1-CONTACT-01<br><a id="run-collideoff-VC2-CONTACT-01"></a>collideoff-VC2-CONTACT-01<br><a id="run-collideoff-VC3-CONTACT-01"></a>collideoff-VC3-CONTACT-01 | 2027-01-02 | collisions off, screening | collideoff 1 941ccb6e | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Matched | matched, screening |
| <a id="run-colliderockon-CO1-CONTACT-01"></a>colliderockon-CO1-CONTACT-01<br><a id="run-colliderockon-CO2-CONTACT-01"></a>colliderockon-CO2-CONTACT-01<br><a id="run-colliderockon-CO3-CONTACT-01"></a>colliderockon-CO3-CONTACT-01 | 2027-01-01 | asteroid, rule on | colliderockon 1 d6ff9457 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | 50.59 percent at first contact, then destroyed, on both |
| <a id="run-colliderockoff-CO1-CONTACT-01"></a>colliderockoff-CO1-CONTACT-01<br><a id="run-colliderockoff-CO2-CONTACT-01"></a>colliderockoff-CO2-CONTACT-01<br><a id="run-colliderockoff-CO3-CONTACT-01"></a>colliderockoff-CO3-CONTACT-01 | 2027-01-01 | asteroid, rule off | colliderockoff 1 961e76d1 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | flies through, nothing lost, on both |
| <a id="run-collideon-CO1-CONTACT-01"></a>collideon-CO1-CONTACT-01<br><a id="run-collideon-CO2-CONTACT-01"></a>collideon-CO2-CONTACT-01<br><a id="run-collideon-CO3-CONTACT-01"></a>collideon-CO3-CONTACT-01 | 2027-01-01 | ram, enemies, rule on | collideon 1 023e3323 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | rammer down to 67.45 percent at first contact, other ship 68.63 to 69.02, then both destroyed, on both |
| <a id="run-collideoff-CO1-CONTACT-01"></a>collideoff-CO1-CONTACT-01<br><a id="run-collideoff-CO2-CONTACT-01"></a>collideoff-CO2-CONTACT-01<br><a id="run-collideoff-CO3-CONTACT-01"></a>collideoff-CO3-CONTACT-01 | 2027-01-01 | ram, enemies, rule off | collideoff 1 941ccb6e | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | nothing lost, on both |
| <a id="run-collideallyon-CO1-CONTACT-01"></a>collideallyon-CO1-CONTACT-01<br><a id="run-collideallyon-CO2-CONTACT-01"></a>collideallyon-CO2-CONTACT-01<br><a id="run-collideallyon-CO3-CONTACT-01"></a>collideallyon-CO3-CONTACT-01 | 2027-01-01 | ram, team mates, rule on | collideallyon 1 2ee0ab63 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | rammer 67.45, team mate 68.63 to 69.02, both destroyed, no score, on both |
| <a id="run-collideallyoff-CO1-CONTACT-01"></a>collideallyoff-CO1-CONTACT-01<br><a id="run-collideallyoff-CO2-CONTACT-01"></a>collideallyoff-CO2-CONTACT-01<br><a id="run-collideallyoff-CO3-CONTACT-01"></a>collideallyoff-CO3-CONTACT-01 | 2027-01-01 | ram, team mates, rule off | collideallyoff 1 02e09d80 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Matched | nothing lost, on both |
