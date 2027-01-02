# NET-14: A player removed for silence and heard again: the original keeps their game going, unseen by everybody; ours lets it end with a lost host. Keeping ours is proposed (DIFF-57), waiting for the owner.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-14

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** A player removed for silence speaks again, 15 s or more after the removal, without saying goodbye

**It passes when:** What each server does with its packets, and what the other players see of it

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene removedspeaks) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 RS1-3 (removedspeaks), three pairs on d93e8ea4. In those the player spoke 9 s after the removal, short of the 15 s the row asks for. fights-m0 UA1-3 (removedspeaks version 2, ebd431b4) speak 28 to 30 s after it and show the same: the original goes on sending to the player, whose game stays flying; ours answers once and that game ends its round with boot reason 1.

**Finding:** seen

**Note:** Found by the silent-client flights of 2026-12-30

**Fixed or seen in:** d93e8ea4

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-removedspeaks-RS1-NET-14"></a>removedspeaks-RS1-NET-14<br><a id="run-removedspeaks-RS2-NET-14"></a>removedspeaks-RS2-NET-14<br><a id="run-removedspeaks-RS3-NET-14"></a>removedspeaks-RS3-NET-14 | 2027-01-01 | removed for silence, then heard again | removedspeaks 1 121f2718 | original 1.1 dedicated server 81d884e1922c | d93e8ea4 | Different | both remove the player after 45 s; the original sends them its do-nothing message again and their game flies on unseen by the others; ours stays silent and their game reports the host lost about 45 s later |
