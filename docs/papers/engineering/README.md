# Engineering reading path

These papers answer one question: what decides what your ship can still do once you start using and losing its systems.

Read them in this order, because each one builds on the one before.

1. [Subsystem identity and hierarchy](systems.md): what a "system" is, and how the server and the players name it.
2. [Reactor, reserves and allocation](power.md): where power comes from and who goes without.
3. [Charging and shield states](shields.md): how facings fill and when weapons meet them.
4. [Cloaking as a state machine](cloak.md): the timers and what a cloak switches off.
5. [Repair scheduling](repair.md): which damaged system gets worked on.

For how one hit is split between shield and hull, read [How much damage reaches the hull](../shield-settlement.md).

## Open cases to keep in view

- Damaged shield generators, damaged repair and cloaking devices, and the extreme power sliders are mostly untried against the original.
- The server's copy of a player's ship is never starved of power. The player's own game decides what an empty battery means. See [power](power.md).
