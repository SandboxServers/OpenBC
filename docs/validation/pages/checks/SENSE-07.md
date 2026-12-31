# SENSE-07: The game's tactical orders and All Stop fly and fire a ship alike on both servers. Evade by hand, orbit, intercept and taking the controls back mid-order are not yet tried.

[All checks](../README.md) > [Sensors, tactical selection and automation](../categories/sensors-tactical-selection-and-automation.md) > SENSE-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Compare manual flight with tactical or helm orders, attack, evade, intercept, hold and cancel where available

**It passes when:** Match emitted steering and firing, authority, interruption and any client-only behavior

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene orders7) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

lab: fights-sweeps/sx1-orders7-stock-client, sx1-orders7-ours-client (and sx2, sx3, sy4 to sy9)

**Note:** Scene orders7 1, nine pairs (fights-sweeps sx1-3, sy4-9, build 27ce1f83): destroy, disable, tactic left, close, separate, defense, stop, destroy, All Stop, each game's own menu handler.

**Test or tool:** tools/stock_controls.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-sx1-orders7"></a>sx1-orders7<br><a id="run-sx2-orders7"></a>sx2-orders7<br><a id="run-sx3-orders7"></a>sx3-orders7<br><a id="run-sy4-orders7"></a>sy4-orders7<br><a id="run-sy5-orders7"></a>sy5-orders7<br><a id="run-sy6-orders7"></a>sy6-orders7<br><a id="run-sy7-orders7"></a>sy7-orders7<br><a id="run-sy8-orders7"></a>sy8-orders7<br><a id="run-sy9-orders7"></a>sy9-orders7 | 2026-12-30 | tactical orders and All Stop against a target at 500 | orders7 1 42d39a86 | 81d884e1922c | 27ce1f83 3e6ba8cdf7d2 | Matched | Flying, speeds, distances, phaser damage alike under every order; an aft torpedo volley at the second Destroy on each side only when the ship swung the target into the aft arc |
