# Operate the lab and Mission Control

These pages are for whoever runs the test machines and reads their figures. To host a game for friends you need none
of it: see [Host a game](../host/README.md).

| Page | Answers |
|---|---|
| [Read the dashboard](dashboard.md) | What does a number or an alarm on Mission Control mean? |
| [Read a recorded battle](battle-map.md) | What does the drawn battle show, and what can't it show? |
| [Follow telemetry to storage](collector.md) | Where do rows go, and where can they get lost? |
| [Manage storage and deletion](retention.md) | What is kept, what is deleted, and by what? |

## Roles

| Part | Does | Where it's described |
|---|---|---|
| Scheduler and workers | fly fights | [Run the test farm](../testing/test-farm.md) |
| Telemetry store | holds rows from programs that were told to send | [Telemetry](../telemetry/README.md) |
| Mission Control | one page over sessions, flights, machines and records; a fixed list of actions when signed in | [its README](../../tools/mission_control/README.md) |
| Public page | a second server that only shows | the same README |

## Data boundaries

- Without a sign-in, Mission Control shows numbers and states, not what sessions or people wrote. It answers this PC
  and the configured home networks.
- It is plain HTTP. Don't forward its port to the internet.
- The public page has no sign-in and no action. It gets what a viewer without sign-in sees, less some details, and
  reads battles from the store itself.
- Addresses, names and passwords belong in the configuration files outside the repository.

*Applies to: `tools/mission_control/`, `tools/farm/` and `tools/telemetry/`.*
