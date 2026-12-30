# MAP-Poseidon: Two players can join, chat and die on this map as on the original. The server list and other missions are untried.

[All checks](../README.md) > [System inventory](../categories/system-inventory.md) > MAP-Poseidon

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Poseidon — Test availability for each dedicated mission, browse, join, spawn together, visit landmarks, die, respawn and rejoin

**It passes when:** Match label, index, set, placement, hazards, obstruction, environment and restart. Attach proof for excluded combinations

## Proof

One pair (map9 1, Mission1): same map number sent, both join and see each other, chat and a death as on the original. Not tried: the browser, landmarks, the other missions.

**Test or tool:** docs/game-systems/data-registry/05-4-map-registry.md

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-ua-map9"></a>ua-map9 | 2026-12-28 | map9 | map9 1 625ca822 | 81d884e1922c | b95e7ac starbase-cloak c73f692363da | Inconclusive | Map 9: both clients told the same map number, joined, saw each other, a line said and a death scored with the same messages. One pair |
