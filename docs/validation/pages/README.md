# Every check, and its proof

**This is not an all-clear:** 220 of 353 checks are not closed.

0 are final and 33 are ready for the next release.

Of those ready, **3 match the original in paired games**, 10 are shown another way, 1 differ on purpose and 19 are out of reach in multiplayer.

Whether a result still holds is a **snapshot** of commit a40c3b59 of 2026-12-29, not of today. Code changed since then is not in it until `tools/validation.py standing` runs again.

There is no release yet, so nothing is final.

A result seen without a drawn screen closes no check unless its scene is proven to read the same drawn; until then it is recorded as "undrawn, not proven the same as drawn".

| State | Meaning |
|---|---|
| Final | Confirmed on the release named on its page. |
| Prefinal | Closed, and still holds. Ready for the next release. |
| To renew | Closed, but code it rests on has changed. It has to be shown again before a release. |
| Different | openbc-server differs here, or a later flight disagreed with the result. |
| Inconclusive | Tried, and the evidence does not settle it. |
| In progress | Part of it is shown. Not final. |
| Open | Not looked at yet. |

## By category

| Category | Final | Prefinal | To renew | Different | Inconclusive | In progress | Open | All |
|---|---|---|---|---|---|---|---|---|
| [Evidence and instrumentation](categories/evidence-and-instrumentation.md) |  | 7 | 2 |  |  | 2 |  | 11 |
| [Headless launch and discovery](categories/headless-launch-and-discovery.md) |  | 1 | 10 | 1 |  | 1 | 1 | 14 |
| [Admission and identity](categories/admission-and-identity.md) |  |  | 14 | 2 |  | 8 |  | 24 |
| [Rules, social play and mission scripts](categories/rules-social-play-and-mission-scripts.md) |  |  | 1 |  | 1 | 9 |  | 11 |
| [World, lifecycle and recovery](categories/world-lifecycle-and-recovery.md) |  |  | 2 |  |  | 7 | 1 | 10 |
| [Helm and host simulation](categories/helm-and-host-simulation.md) |  |  | 2 |  |  | 7 |  | 9 |
| [What each observer receives](categories/what-each-observer-receives.md) |  |  | 1 |  |  | 6 |  | 7 |
| [Sensors, tactical selection and automation](categories/sensors-tactical-selection-and-automation.md) |  |  |  |  |  | 7 |  | 7 |
| [Engineering and resource accounting](categories/engineering-and-resource-accounting.md) |  |  | 1 |  |  | 6 |  | 7 |
| [Damage control](categories/damage-control.md) |  | 1 | 1 |  |  | 6 |  | 8 |
| [Shields](categories/shields.md) |  | 1 |  |  |  | 8 | 1 | 10 |
| [Cloaking and visibility](categories/cloaking-and-visibility.md) |  | 1 | 1 |  |  | 6 |  | 8 |
| [Shared weapon controls](categories/shared-weapon-controls.md) |  |  | 1 |  |  | 4 |  | 5 |
| [Phasers and bank behavior](categories/phasers-and-bank-behavior.md) |  | 1 | 1 |  |  | 6 | 1 | 9 |
| [Torpedoes, pulse weapons and tracking](categories/torpedoes-pulse-weapons-and-tracking.md) |  |  |  |  |  | 9 | 1 | 10 |
| [Tractor beams](categories/tractor-beams.md) |  | 2 |  |  |  | 7 |  | 9 |
| [Hit resolution and destructive geometry](categories/hit-resolution-and-destructive-geometry.md) |  | 1 |  | 1 |  | 3 | 3 | 8 |
| [Ramming and environments](categories/ramming-and-environments.md) |  |  |  |  |  | 11 |  | 11 |
| [Death, scoring and next round](categories/death-scoring-and-next-round.md) |  |  | 3 |  |  | 14 |  | 17 |
| [Transport and endurance](categories/transport-and-endurance.md) |  |  | 3 | 5 |  | 6 | 1 | 15 |
| [Dedicated policies and deployment](categories/dedicated-policies-and-deployment.md) |  |  | 5 |  |  | 1 | 1 | 7 |
| [Full match acceptance](categories/full-match-acceptance.md) |  |  |  |  |  | 2 | 4 | 6 |
| [Coverage reconciliation](categories/coverage-reconciliation.md) |  | 3 | 3 |  |  |  | 1 | 7 |
| [Ship roster](categories/ship-roster.md) |  | 1 |  |  |  | 15 |  | 16 |
| [Projectile inventory](categories/projectile-inventory.md) |  | 2 |  |  |  | 13 |  | 15 |
| [System inventory](categories/system-inventory.md) |  |  |  |  |  | 9 |  | 9 |
| [Reference dispatcher](categories/reference-dispatcher.md) |  | 5 | 21 | 2 |  | 4 |  | 32 |
| [OpenBC wire inventory](categories/openbc-wire-inventory.md) |  | 7 | 28 | 4 |  | 6 |  | 45 |
| [Interactions](categories/interactions.md) |  |  |  |  |  | 5 | 1 | 6 |
| **All** |  | 33 | 100 | 15 | 1 | 188 | 16 | 353 |
