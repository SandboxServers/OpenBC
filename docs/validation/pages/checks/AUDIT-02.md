# AUDIT-02: All messages and events seen were compared with our server, the checks and the documents.

[All checks](../README.md) > [Coverage reconciliation](../categories/coverage-reconciliation.md) > AUDIT-02

> [!NOTE]
> **Prefinal**: this check is shown another way, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** By audit of sources or records.

## What is checked

**Do:** Diff every observed message and script event against wire rows and engine dispatch, including generic event subtypes

**It passes when:** Every message and event is listed with what differs or is unknown. Putting names and directions right is AUDIT-06

## Proof

Shown by `audit`: 61 messages and 24 forwarded events held against our server, the checks and the documents (audits.md). The corrections are AUDIT-06

61 messages and 24 forwarded events compared with our server, the checks and the documents. What is left of it is AUDIT-06

**Test or tool:** docs/protocol/protocol-reference.md
