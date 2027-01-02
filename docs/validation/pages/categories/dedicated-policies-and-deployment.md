# Dedicated policies and deployment

[All checks](../README.md) > Dedicated policies and deployment

| Category | Final | Prefinal | To renew | Different | Inconclusive | In progress | Open | All |
|---|---|---|---|---|---|---|---|---|
| Dedicated policies and deployment |  |  |  |  |  | 3 | 4 | 7 |

| Check | State | How it is known | What it says |
|---|---|---|---|
| [OPS-02](../checks/OPS-02.md) | In progress | Recorded notes, no paired runs | Our own test shows unfitting data is refused. Missing or incomplete data is not tried. |
| [OPS-04](../checks/OPS-04.md) | In progress | Recorded notes, no paired runs | Automatic restart works with a short delay. The default delay, switched off and early restart are untried. |
| [OPS-06](../checks/OPS-06.md) | In progress | Recorded notes, no paired runs | Every logging and recording mode wrote what it should and ended cleanly on Linux and Windows; in two sets of runs the rule written beforehand was missed, the second time on Windows only. |
| [OPS-01](../checks/OPS-01.md) | Open | Not looked at | Cross CLI, configuration and defaults for name, port, mission, system, capacity, limits, collision and master settings |
| [OPS-03](../checks/OPS-03.md) | Open | Not looked at | Compare verified stock startup with explicitly unchecked private test profile |
| [OPS-05](../checks/OPS-05.md) | Open | Not looked at | Repeat stock timing with legacy friendly-fire flags, custom kill mode, modules and extensions disabled |
| [OPS-07](../checks/OPS-07.md) | Open | Not looked at | Repeat decisive smoke tests on native Windows, Linux and supported macOS builds |
