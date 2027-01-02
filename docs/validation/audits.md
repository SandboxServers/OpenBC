# The source audits, and when they reopen

The four AUDIT checks look for behaviour that no check covers. An audit is never finished
for good: it has an inventory, which is done once, and rules that open it again. M0 takes
the inventory, and is closed by it; what is left open has checks of its own in M6.

| Audit | Inventory, and what it rests on | Still open | Reopens when |
|---|---|---|---|
| AUDIT-01 source index | [source-index.csv](source-index.csv): all 1,598 functions of the reference at `778bb71` have a disposition; 33 gaps became checks | AUDIT-05: the paths the functions left open, their callees, event registrations, role guards and timers | The reference is moved to another commit (diff it, give new and changed functions a disposition); a check is Excluded or a proof named there turns out wrong; a new mission or mode is supported |
| AUDIT-02 messages and events | 61 messages and 24 forwarded events held against our server, the checks and the documents | AUDIT-06: correct the documents and names found wrong | A capture or lab log has a message or event type that is not on the list; a change to `src/shared/protocol/opcodes.c`, to what the server sends or relays, or to docs/wire-formats; support for mods that add messages |
| AUDIT-03 defects of the original | 63 marked defects read, those that touch a match in [original-defects.md](original-defects.md) | AUDIT-07, done 1 January 2027: [defects-open.md](defects-open.md) | The reference moves; a lab run shows the original doing what its source would not; we decide to deviate or to stop deviating |
| AUDIT-04 before a release | Not taken: it is the last pass before a release | All of it | Every release: diff reference, server, `data/`, menus and tests since the last pass, and reopen the checks that depend on what changed |

## What reopens a check

A `Matched` check holds for the build its pairs were flown with. Set it to `In progress`
again, and say why in its evidence, when since that build:

- code or `data/` on the path it tests has changed (`git log BUILD.. -- paths`);
- the scene, the pilot or the grading has changed in a way that could have failed it;
- an audit above finds a path of it that no pair went through.

A change that touches what a check measures sets it back on the day it is in main, unless the
check has been flown again by then; code that changes on its path without touching what it
measures leaves it `Matched`, counted as closed and listed as not current.

`make test` covers our own behaviour between paired runs; it does not keep a check closed.

## Who

The session or person that changes a listed thing reopens the audit, in the same commit.
Before a release, whoever makes the release does AUDIT-04.
