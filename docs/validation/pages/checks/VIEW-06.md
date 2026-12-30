# VIEW-06: With a tenth of all packets lost, every screen still agrees; only the number of torpedo hits varies, as on the original. Losing one kind of news alone is not tried.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Drop short streaks of absolute, health and cloak updates separately

**It passes when:** Record recovery time, final position, cloak, health, owner correction and no permanent drift

## Proof

Scene cloakdamage with 10% of packets lost in bursts of about 8 (10 ms link), 3 runs a server: what every screen holds of hull, systems, cloak and position matched at every step but one, a torpedo volley where the number of hits that arrived differs from run to run (Alpha's shield 58.8 to 86.3 on the original, 72.6 on ours each time). Not flown: dropping only positions, only health or only the cloak; a drop of seconds; recovery time and the owner's correction measured by themselves (docs/validation/world-consistency.md)

**Test or tool:** tests/test_state_authority.c
