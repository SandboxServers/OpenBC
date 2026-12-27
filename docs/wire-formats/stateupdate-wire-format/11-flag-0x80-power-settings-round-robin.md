# Flag 0x80 — Power Settings (Round-Robin)


Client-to-server only: where the owner's power sliders stand.

```
[repeated to the end of the message, about 6 bytes at most:]
  +0    1     u8      system_index       Place in the ship's serialization list
  +1    1     u8      power              setting / 125% * 255: 204 (CC) = 100%, 255 (FF) = 125%
```

Only a setting that has changed since it was last sent is written, so the flag is usually set with nothing after it. A new ship sends all of its settings within a second.

**Observed from a stock client**: 740 of 753 updates with the flag carried no pair. The others were `02 CC 03 CC 04 CC`, `05 CC 06 CC 07 CC`, `08 CC 0A CC` after a spawn, and `06 FF 07 FF` when sliders were pushed up.

**Effect on the server**: the shield generator, phasers, pulse weapons and torpedo tubes recharge and reload in proportion to the setting. The server passes it to the other players in the 0x20 health block, as a percentage.

**Size**: 0 to 6 bytes per update.
