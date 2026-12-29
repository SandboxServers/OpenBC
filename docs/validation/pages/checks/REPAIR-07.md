# REPAIR-07: The order in which hull and systems are repaired was fixed. A longer wait after damage still needs repeating.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Hurt a hull a little, stop firing and watch it for a minute, with and without other damaged systems

**It passes when:** Same order of repair and same gain a second on both

## Proof

Before bd6f8d6 the hull came before most systems in the list of repairs; nacelles could not be hurt before 6e85cbf. To do: repeat the shield scene's last minute, where ours recovered from 92.2 to 93.3 percent and the original ended at 91.4 to 92.2

**Finding:** fixed

**Note:** Astra's review of 6683ce6

**Fixed or seen in:** bd6f8d6
