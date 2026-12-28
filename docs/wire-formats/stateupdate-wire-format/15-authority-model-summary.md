# Authority Model Summary


```
           Ship Owner (Client)                    Server
           =====================                  ======
Sends:     Position (0x01/0x02)                   Subsystem health (0x20)
           Orientation (0x04, 0x08)
           Speed (0x10)
           Power settings (0x80)
           Cloak (0x40)

Delivery:  Unreliable (0x32 flags=0x00)           Unreliable (0x32 flags=0x00)

Rate:      ~10 Hz                                 10 Hz near to 1 Hz far, for each viewer

Anti-cheat: Sends subsys hash with Position       Verifies hash, kicks on mismatch
```

