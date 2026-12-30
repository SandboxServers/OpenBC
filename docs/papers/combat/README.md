# Combat reading path

These papers answer one question: how a button press turns into damage, a lost ship and a wreck.

Read them in this order.

1. [Trigger and target lifecycle](commands.md): what the game tells the server when you fire.
2. [Hit geometry](geometry.md): where a shot meets a ship.
3. [Phaser bank selection and damage](phasers.md).
4. [Torpedoes and pulse weapons](ordnance.md).
5. [Damage propagation and ship loss](systems-hit.md).
6. [Ramming and contacts](collisions.md).
7. [Death, explosion and wreck removal](wrecks.md).

For shield leakage and overflow, read [How much damage reaches the hull](../shield-settlement.md). Ship systems are in [engineering](../engineering/README.md).

## Open cases to keep in view

- Torpedo tube readiness and ammunition are not enforced by the server: see [ordnance](ordnance.md).
- The server's hull is a measured approximation of the original's: see [geometry](geometry.md).
- The starbase's explosion does damage on the original and not on ours: see [wrecks](wrecks.md).
