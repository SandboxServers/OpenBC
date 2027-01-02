# MOTION-03: Speed, acceleration, braking and turning alike with engines whole, boosted, underpowered, damaged, disabled and under a tractor beam. Waiting for the pilot's proof.

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-03

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Run damaged, disabled, starved and boosted engines with tractor load

**It passes when:** Measure attainable speed, acceleration and angular response as separate quantities

## Proof

1 January, build c24bc48a, m2a (world consistency's flights; read from the recordings by evidence engineering with its own code). All undrawn and the scene is not shown to be the same undrawn, so none of it closes the check. Scene m2engines, five of each: top speeds alike for whole, 125 percent, damaged and disabled (7.16, 7.86, 4.5 to 4.9, 0). World consistency judged it missed by the rules written before the flights (docs/validation/m2-open-checks.md). Read here: the other player's screen against the owner's own runs 0.98 to 1.06 on both for those parts; on the 25 percent part the original's own top speed ran from 0.54 to 1.90, so that part measured a ramp. A new rule is proposed on that page and judges new flights only. 1 January, version 2 of the scene, three drawn flights of each server, all steps done (m2-drawn-world, world consistency's; read again by evidence engineering with its own code). By the rule written beforehand: speed 3 s after fly 100 misses for the tractor part (ours 1.53 against 2.6 to 3.9) and the damaged part (2.38 against 1.58), the 25 percent part's top speed still runs from 0.34 to 4.0 on the original, and the other screen is over 5 percent off once at 125 percent on ours. The rule proposed on 1 January is not adopted. 1 January, scene m2engines version 3 (at least 10 s after every power order), c24bc48a, drawn, all steps done, judged by the rule proposed on 1 January and adopted that day for flights made after it (m2-open-checks.md; it was written after version 1 had flown). Originals wx2, wx3 and wz4, ours wx1 to wx3: every reading the same. An exception, said openly: the original run wx1 did all its steps, and the page's rule does not provide for replacing such a run; the orchestrator ordered wz4 in its place after it had been seen (the orchestrator's mistake, not world consistency's). In wx1's 25 percent part the speed fell from 1.90 to 0.64 at second 11, before the turn was ordered at 16: its top speed reads 1.50 (others 1.90), the other screen's share 0.38 (others 0.995), and braking cannot be read. With wx1 counted, in wz4's place or beside it, braking at 25 percent is 'not told' and every other reading is the same; counting it only widens the original's ranges, and ours pass inside either. Disabled: speed 0 and the heading does not turn, on both. 'Starved' is read as 25 percent power asked for, as the page set before flying; an empty battery is POWER-03's. Also: flown on c24bc48a, which is later than the frozen build the page names; 'angular response' is judged as the steady rate of turn, not how fast the turn builds up; one ship type. Second reading, 1 January, ship sweeps: holds as Matched with the above written; the rule was committed at 10:32 and unchanged, the first flight began 10:45, and their own count of top speed and screen share from the raw rows agrees. Renewal on d93e8ea4, 1 January, drawn, not counted: ev-m3brk (scene v3) matched five parts, but the 25 percent part rammed the parked ship on both servers; ev-m3v4 (v4) matched every part but the tractor part, where ours was 7.07 units/s in 2 of 3 and the originals 7.60. A ship is that much slower whenever its own screen shows the beam firing: 4 of 18 original flights of this scene, 6 of 12 drawn and 1 of 5 undrawn of ours (c24bc48a and d93e8ea4). Cause of when it is shown is not known. Not renewed. 2 January: waiting for the pilot's proof. Its runs flew pilot 734562, never the farm's reference and with no proof found (to be proven); both servers of each pair flew the same one.

**Test or tool:** tests/test_world_convergence.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-wx1-m2engines"></a>wx1-m2engines<br><a id="run-wx2-m2engines"></a>wx2-m2engines<br><a id="run-wx3-m2engines"></a>wx3-m2engines | 2027-01-01 | six engine states | m2engines 3 e49155e1 | original 1.1 dedicated server 81d884e1922c | c24bc48a ea4a502b98d9 | Matched | Top speed, speed gained and lost a second, turn rate and the other screen alike for all six engine states. |
| <a id="run-wx1-original-m2engines"></a>wx1-original-m2engines | 2027-01-01 | six engine states | m2engines 3 e49155e1 | original 1.1 dedicated server 81d884e1922c | c24bc48a ea4a502b98d9 | Inconclusive | The original's run alone, replaced by wz4 outside the rule: in its 25 percent part the speed fell before the turn, so braking cannot be read. |
