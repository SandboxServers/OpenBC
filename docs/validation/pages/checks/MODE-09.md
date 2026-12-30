# MODE-09: Chat to everybody reaches the same players with the same text, long and accented included. Chat from the lobby is not tried.

[All checks](../README.md) > [Rules, social play and mission scripts](../categories/rules-social-play-and-mission-scripts.md) > MODE-09

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Send global chat from lobby, alive, dead and debrief with non-ASCII and maximum UI length

**It passes when:** Match sender, self echo, ordering, recipients, text and no duplication

## Proof

Global chat with a long line (150 letters) and accented text, alive, dead and after a round: same bytes to the same players (chatfoes, chatmates 1, three pairs each). Not tried: from the lobby, the UI's own length limit.

**Test or tool:** docs/planning/gamemode-system.md
