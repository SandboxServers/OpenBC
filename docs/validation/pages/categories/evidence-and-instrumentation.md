# Evidence and instrumentation

[All checks](../README.md) > Evidence and instrumentation

| Category | Final | Prefinal | To renew | Different | Inconclusive | In progress | Open | All |
|---|---|---|---|---|---|---|---|---|
| Evidence and instrumentation |  | 7 | 2 |  |  | 2 |  | 11 |

| Check | State | How it is known | What it says |
|---|---|---|---|
| [LAB-01](../checks/LAB-01.md) | Prefinal | By test | The original has been run against itself, so we know how much its own results vary from run to run. |
| [LAB-02](../checks/LAB-02.md) | Prefinal | By audit of sources or records | The first seven test scenes match the original, apart from points that vary on the original too. |
| [LAB-03](../checks/LAB-03.md) | Prefinal | By test | Automated tests show that broken or incomplete test runs cannot pass. |
| [LAB-07](../checks/LAB-07.md) | Prefinal | By test | Each test scene grades its own evidence, and a deliberately broken server was caught by the scene that exercises the break. |
| [LAB-08](../checks/LAB-08.md) | Prefinal | By test | Results only add up when every run was made under the same conditions, and our tests check that. |
| [LAB-09](../checks/LAB-09.md) | Prefinal | By test | One command runs all the tool tests and the record check on Windows; Linux and macOS still to do. |
| [LAB-10](../checks/LAB-10.md) | Prefinal | By test | Tests leave no servers running behind, checked on Windows, Linux and macOS. |
| [LAB-05](../checks/LAB-05.md) | To renew | Measured: counted over many runs | A difference in a recorded fight can be replayed from the start into both servers and compared. |
| [LAB-11](../checks/LAB-11.md) | To renew | Measured: counted over many runs | Game windows can be minimised and several fights run at once without changing the results. |
| [LAB-04](../checks/LAB-04.md) | In progress | Seen without a run of the original to compare with | The lab's helper is needed on a PC that has been on for days; a comparison with a person at the controls has not been done. |
| [LAB-06](../checks/LAB-06.md) | In progress | Recorded notes, no paired runs | Joining through the game's own menus works alike on both. The host's menus and the results screen have not been recorded. |
