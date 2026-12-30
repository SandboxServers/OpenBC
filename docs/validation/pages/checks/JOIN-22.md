# JOIN-22: A returning player keeps the old score on ours and starts at zero on the original, which is a decided difference.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-22

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Get points, leave, and join again under the same name

**It passes when:** Known and wanted: a returning player gets the old score back

## Proof

The original keeps scores by player number and gives a returning player a new one, so the score starts at zero. Its scripts say it was meant to be kept. Ours keeps it by name. Decided 2026-12-27. The kept score counts toward the round's limit, so a round can end sooner than on the original (evening 3, undrawn, score limit: kept points ended 7 of 8 rounds on ours one kill sooner and 1 two kills sooner). A damager who returns before the victim dies is credited under the new number on ours and the old one on the original (contribreturns 1, three pairs). Caveat (M0, 2026-12-28): the lab's clients join again with the same connect key, a real player with a new one, so results on rejoining are not yet proof of real play.

**Finding:** seen

**Issue:** 216

**Fixed or seen in:** cbeb244

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-contribreturns1-damager-returns"></a>contribreturns1-damager-returns<br><a id="run-contribreturns2-damager-returns"></a>contribreturns2-damager-returns<br><a id="run-contribreturns3-damager-returns"></a>contribreturns3-damager-returns | 2026-12-28 | damager-returns | contribreturns 1 a312f2a6 | 81d884e1922c | cbeb244 leaver-wreck 9201df1490ad | Inconclusive | A damager back before the victim dies: the original credits the old number (3), ours the new one (4), by the deliberate keeping of scores (JOIN-22); the same points |
