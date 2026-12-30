# Commission and retire a worker

A new farm machine's fights count only after it has flown known scenes with the known verdicts. Trust is for that
machine, that speed or drawn mode, and that game copy.

Bot-only jobs need no game and no qualification.

## Commission

1. Join it, as in [Run the test farm](test-farm.md#add-a-worker). Until it qualifies it takes only jobs addressed to
   it.
2. On the scheduler's PC:

   ```powershell
   python tools\farm\farm.py qualify <name> --state <farm> --bin <bin-folder> --out <new-folder> --reference <original-runs>
   ```

   Add `--speed <n>` or `--drawn` to qualify it for those.

It flies the scenes `controls`, `deaths` and `ram` on both servers, 12 runs of each, and holds them as a group against
reference runs of the original made on the scheduler's PC. The reference needs 30 runs of each scene from at least
three sittings. A first try that didn't fly counts against the machine; a later try isn't put in its place.

| Result | Then |
|---|---|
| now trusted | its fights of that kind count |
| NOT trusted | ordinary jobs of that kind don't go to it |
| could not be judged | its trust is left as it was. Nothing was shown either way |

If the programs or game copy don't match the reference, nothing is flown.

## Limits of the trust

It records how many fights the machine ran at once while qualifying. A fight flown with more beside it says
`machine trusted: false`. If the machine is later judged good with more, `farm.py release <name> --state <farm>`
(try `--dry-run` first) trusts the earlier runs that were within their scene's halt limit.
After a change of the machine's Windows or hardware, add `--since "<date> <time>"` with the time of the change, such
as `"2026-12-29 05:05"`: without it, runs flown on the old setup are trusted too.

## Quarantine

```bash
python tools/farm/farm.py pause <name> --state <farm> --why "<reason>"
```

It takes nothing new, and what flies ends. Keep its recordings and note which runs you doubt. A job pinned to a
machine with `--machine` runs there whatever its trust, so read `machine trusted` in `run.json` before you record a
run.

## Qualify again

- after its Windows or hardware changes;
- after the game copy changes;
- after it joins anew, which ends its old trust;
- for a mod, note that no modded run is evidence of the stock game.

## Retire

1. Run `stop-worker.cmd` on the machine, or close its window.
2. Delete its folder there, with the game copy in it.
3. On the scheduler's PC: `python tools\farm\farm.py forget <name> --state <farm>`. Its key stops working.

## Related

- [When headless or accelerated evidence counts](rendering.md)

*Applies to: `tools/farm/` and `tools/group_judge.py`, on Windows.*
