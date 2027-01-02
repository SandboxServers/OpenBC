# Transport and endurance

[All checks](../README.md) > Transport and endurance

| Category | Final | Prefinal | To renew | Different | Inconclusive | In progress | Open | All |
|---|---|---|---|---|---|---|---|---|
| Transport and endurance |  |  | 2 | 2 |  | 5 | 5 | 14 |

| Check | State | How it is known | What it says |
|---|---|---|---|
| [NET-11](../checks/NET-11.md) | To renew | Measured: the messages of both servers compared | An idle player's line is kept the same way: one small message every five seconds, each way. |
| [NET-13](../checks/NET-13.md) | To renew | Measured: the messages of both servers compared | The two unused message types never appear in any recorded game traffic. |
| [NET-09](../checks/NET-09.md) | Different | Measured in paired games, not complete | A player whose router changes their port mid-match is dropped by our server; the original carries on. |
| [NET-14](../checks/NET-14.md) | Different | Measured in paired games, not complete | A player removed for silence and heard again: the original keeps their game going, unseen by everybody; ours lets it end with a lost host. Keeping ours is proposed (DIFF-57), waiting for Steve. |
| [NET-01](../checks/NET-01.md) | In progress | Recorded notes, no paired runs | How the servers pack messages into datagrams was measured on both; the rest of the check has not been. |
| [NET-02](../checks/NET-02.md) | In progress | Recorded notes, no paired runs | With lost packets ours now delivers new ships as fast as the original. Duplicates and reordering are not tried. |
| [NET-08](../checks/NET-08.md) | In progress | Measured in paired games, not complete | Dropped after 45 s on both. A client whose game stood still 60 s is told 'timed out' by both; ours left it standing 15 s first, now mended. |
| [NET-10](../checks/NET-10.md) | In progress | Measured in paired games, not complete | Stopping the server during a game looks alike. In the lobby, at the results and with packet loss it is untried. |
| [NET-12](../checks/NET-12.md) | In progress | Recorded notes, no paired runs | The four repair and explosion messages have the same shape and receivers; how many copies go out is not settled. |
| [NET-03](../checks/NET-03.md) | Open | Not looked at | Exercise large valid join and death bursts with fragment loss and reorder |
| [NET-04](../checks/NET-04.md) | Open | Not looked at | Pause one receiver while newer unreliable samples and reliable actions accumulate |
| [NET-05](../checks/NET-05.md) | Open | Not looked at | At maximum humans cause two deaths during join while one peer lags |
| [NET-06](../checks/NET-06.md) | Open | Not looked at | Repeat duel and respawn with 80 and 180 ms RTT, jitter, 1 and 3 percent loss, then short outage |
| [NET-07](../checks/NET-07.md) | Open | Not looked at | Soak multiple rounds through wrap, long empty interval, mass reconnect and shutdown |
