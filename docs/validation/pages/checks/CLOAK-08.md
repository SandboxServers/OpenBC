# CLOAK-08: After uncloaking, shield power is restored the same way as on the original. Waiting for the pilot's proof.

[All checks](../README.md) > [Cloaking and visibility](../categories/cloaking-and-visibility.md) > CLOAK-08

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Set shield power to 0, cloak, decloak and wait 2 s

**It passes when:** Shields come up with power at 100 percent on owner, host and observers alike

## Proof

The end of a decloak changes a power setting of 0 to 100 percent (L896). CLOAK-03 and POWER-04 do not combine the two. Shield power 0, cloak, decloak, 12 s watched: shield power is 100 percent afterwards on the owner's screen and the observer's, in three pairs (scene cloaks 3, cn1-cloaks to cn3-cloaks). The dedicated host has no screen; what it holds shows only through what the others see. In the logs of those six runs, on all twelve screens, the shields' power returns (off) as the decloak ends and the shields switch on 0.99 to 1.01 s later 2 January: waiting for the pilot's proof. Its runs flew pilot cd7798, never the farm's reference and with no proof found (no proof; to be flown anew); both servers of each pair flew the same one.

**Note:** Found by the source audit of 2026-12-27

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-cn1-cloaks"></a>cn1-cloaks<br><a id="run-cn2-cloaks"></a>cn2-cloaks<br><a id="run-cn3-cloaks"></a>cn3-cloaks | 2026-12-28 | shield power 0, cloak, decloak, 12 s watched | cloaks 3 853399bb | original 1.1 dedicated server 81d884e1922c | work/combat-damage 15a6f8f (combat8) a477528773c3 | Matched | Shield power is 100 percent afterwards on the owner's screen and the observer's |

## What changed since

- 0fb96c0 Hits, engines, bots and joining as in the original, with the runs that show it
- 4752018 Remove a wreck that keeps others from seeing the next ship right
- --keep-wrecks leaves it
- 0af0f25 Wreck trial: a removal once begun reaches a viewer who had no room for it
- 2bc7627 Wreck trial: owed removals outlive the next loss, late checks still send them, and they never take a creation's place or number
