# REPAIR-08: what each player is told to queue for repair

Set on 1 January 2027, before any flight of scene `repairtold`.

After a hit that damages systems of a ship that lives, its owner and the other players are told
to add those systems to the repair list (event 0x008000DF). Three pairs, link tapped.

A shot is read from its fire order to the next fire order, or to the end of the run.

| A run counts if |
|---|
| Alpha lives to the end, on every screen |
| each shot lowers the condition of at least one system on Alpha's screen |

| Reading, for each shot | Ours passes if |
|---|---|
| The set of Alpha's systems named to Alpha | equal to the original's |
| The set of Alpha's systems named to Beta | equal to the original's |
| A system named twice to one player within one shot | as often as on the original |

If the systems whose condition falls on Alpha's screen differ between the two servers, that
shot is a difference in damage: it is reported as such and shows nothing about this check.
If the original's own runs name different sets, a system counts only if all three name it or
none does.
