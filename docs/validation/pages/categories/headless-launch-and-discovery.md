# Headless launch and discovery

[All checks](../README.md) > Headless launch and discovery

| Category | Final | Prefinal | To renew | Different | Inconclusive | In progress | Open | All |
|---|---|---|---|---|---|---|---|---|
| Headless launch and discovery |  |  | 10 | 1 |  | 2 |  | 13 |

| Check | State | How it is known | What it says |
|---|---|---|---|
| [HOST-01](../checks/HOST-01.md) | To renew | Measured in paired games | With nothing to do and set to the same map, both servers advertise the same and stay up; ours uses far less processor, and names the mode and map in two extra fields, on purpose. |
| [HOST-02](../checks/HOST-02.md) | To renew | Measured in paired games | Both servers are listed and joined on the default port, on another port and after a restart. A taken port: ours stops with an error, on purpose. |
| [HOST-05](../checks/HOST-05.md) | To renew | Measured in paired games | A server answers the server browser as the original does, but for two added fields and staying open after a round, both on purpose. |
| [HOST-06](../checks/HOST-06.md) | To renew | Measured in paired games | The server browser lists players as the original does, with graphics. |
| [HOST-07](../checks/HOST-07.md) | To renew | Measured in paired games | The server browser shows the same as the original, on every map and in all four game types, words a game's limits the same, and joining from the list works, also with a password. |
| [HOST-08](../checks/HOST-08.md) | To renew | Measured in paired games | The limits are told to clients and worded in the server list as by the original, and rounds end at a limit of 2, by kills and by points, as on the original. |
| [HOST-09](../checks/HOST-09.md) | To renew | Measured in paired games | The server list is alike until a round ends. Kept on purpose (the owner, 2026-12-31): ours reopens after a reset, and a newcomer at a full server during the results is told why. |
| [HOST-10](../checks/HOST-10.md) | To renew | Measured in paired games | Player and server names show the same on both servers, spaces and accents included, also at their longest. |
| [HOST-11](../checks/HOST-11.md) | To renew | Measured in paired games | A missing or wrong password is refused and the right one accepted, as on the original; through the server list a right and a wrong word were tried, not a missing one. |
| [HOST-13](../checks/HOST-13.md) | To renew | Measured: the messages of both servers compared | Unusual server browser questions get the same answers as from the original; answers too long for one packet are split the same way. |
| [HOST-12](../checks/HOST-12.md) | Different | Measured in paired games, not complete | Booting a player looks the same, in combat and in the lobby. On rejoining, ours keeps the score and clears the old ship; one of those choices still awaits the owner. |
| [HOST-03](../checks/HOST-03.md) | In progress | Recorded notes, no paired runs | Players find both servers by LAN search and by address. The internet server list is not tried with the original. |
| [HOST-04](../checks/HOST-04.md) | In progress | Recorded notes, no paired runs | Both tell the master server every five minutes; ours also retries while unanswered and says goodbye. Play goes on without a master. |
