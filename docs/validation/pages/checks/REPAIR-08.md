# REPAIR-08: After a hit, both players are told to queue the same damaged systems for repair as on the original, each once. Waiting for the pilot's proof.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-08

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Damage systems of a ship that lives and see what each player is told to queue for repair

**It passes when:** The owner and the others are told the same systems as by the original, each as often

## Proof

1 January, scene repairtold version 1, three drawn, tapped pairs (da1, db1, dc1), build c24bc48a, rule committed before flying (repair-told.md): shot 1 names parts 1, 6, 7, 8, 9, 13, 16 and 34 once each to owner and other, shot 2 names none, alike in all six; the shield generator the host takes out first is named once as well. Each shot lowers a system and the ship lives. The same systems fall on both; in shot 2 three of them lose 51.8 points on ours and about 37 on the original (a damage difference, held under DAMAGE-05). 2 January: waiting for the pilot's proof. Its runs flew pilot 347f5f79d2a5, never the farm's reference and with no proof found (to be proven); both servers of each pair flew the same one.

**Note:** Added 1 January: no check covered the announcements

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-j496bt-11-repairtold"></a>j496bt-11-repairtold<br><a id="run-j496bt-21-repairtold"></a>j496bt-21-repairtold<br><a id="run-j496bt-31-repairtold"></a>j496bt-31-repairtold | 2027-01-01 | two torpedo shots, shields generator taken out first | repairtold 1 a148ba36 | original 1.1 dedicated server 81d884e1922c | 67544883 18c19207a7d2 | Matched | Shot 1 names the same systems once each to both players, shot 2 names none, on both servers (repair-told.md), on main with #496; the parts lowered are now the same on both in both shots. |
| <a id="run-da1-repairtold"></a>da1-repairtold<br><a id="run-db1-repairtold"></a>db1-repairtold<br><a id="run-dc1-repairtold"></a>dc1-repairtold | 2027-01-01 | two torpedo shots, shields generator taken out first | repairtold 1 a148ba36 | original 1.1 dedicated server 81d884e1922c | c24bc48a ea4a502b98d9 | Matched | Shot 1 names the same eight systems once each to both players, shot 2 names none, on both servers. |
