# AUDIT-06: The documents and printed names name every message, event and direction as it was found; what stays unknown is listed with what would settle it.

[All checks](../README.md) > [Coverage reconciliation](../categories/coverage-reconciliation.md) > AUDIT-06

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** By audit of sources or records.

## What is checked

**Do:** Correct the documents and names the message and event comparison found wrong

**It passes when:** No document names a message, an event or a direction otherwise than it was found; what stays unknown is listed

## Proof

Shown by `audit`: audit-06.md with audit-02-messages.csv (61) and audit-02-events.csv (24); renames in #510 and #524. Second reading by evidence engineering: holds

Split from AUDIT-02 on 2026-12-28, whose inventory is done 1 January: closed on audit-06.md (documentation), with AUDIT-02's message and event lists now in the repository and the renames in the code (#510, #524). Second reading by evidence engineering: the table covers the list's findings about documents, every protocol and wire-format page is named with what it was compared against, the unknowns are listed in protocol/coverage.md, and the printed opcode names were read. Old names remaining in code comments and one log line are a follow-up.

**Test or tool:** docs/protocol/protocol-reference.md
