# Dedicated policies and deployment

[All checks](../README.md) > Dedicated policies and deployment

| Category | Final | Prefinal | To renew | Different | Inconclusive | In progress | Open | All |
|---|---|---|---|---|---|---|---|---|
| Dedicated policies and deployment |  |  | 4 |  |  | 2 | 1 | 7 |

| Check | State | How it is known | What it says |
|---|---|---|---|
| [OPS-01](../checks/OPS-01.md) | To renew | By test | The command line beats the settings file, which beats the default; a wrong value stops the server instead of being guessed at. |
| [OPS-03](../checks/OPS-03.md) | To renew | By test | The start banner says whether files are checked; turning it off lasts only for that start. |
| [OPS-04](../checks/OPS-04.md) | To renew | By test | One new round starts on time, or none when switched off; the original never starts one by itself. |
| [OPS-05](../checks/OPS-05.md) | To renew | By test | Switching our extras off leaves the game rules and the messages as they were. |
| [OPS-02](../checks/OPS-02.md) | In progress | Recorded notes, no paired runs | Our own test shows unfitting data is refused. Missing or incomplete data is not tried. |
| [OPS-06](../checks/OPS-06.md) | In progress | Recorded notes, no paired runs | Every logging and recording mode wrote what it should and ended cleanly on Linux and Windows; in two sets of runs the rule written beforehand was missed, the second time on Windows only. |
| [OPS-07](../checks/OPS-07.md) | Open | Not looked at | Repeat decisive smoke tests on native Windows, Linux and supported macOS builds |
