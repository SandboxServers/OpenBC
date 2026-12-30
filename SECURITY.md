# Report a sensitive problem

**Report it privately through GitHub, not in an issue.** Only the project's maintainers and you can see such a report.

## How to report

1. Open [a private report](https://github.com/SandboxServers/OpenBC/security/advisories/new). You need a GitHub account.
2. Say what happens, which version or commit you run, and on which system.
3. Add the steps, a log or a file if you have them. Take out what you don't want the maintainers to see.
4. Please keep it to yourself until there's a fix.

We don't promise a response time.

## What to report this way

- A way to crash or stall the server, or to run code on its machine, by sending it data.
- A way around a password, a ban or a seat limit.
- A way to make the server or telemetry send out something its host didn't ask for.
- A secret or somebody's personal data that's in the repository, an issue or a published page. Don't repeat it.

A behaviour that differs from the original game, or a fault with no security side, goes in a normal
[bug report](docs/host/report-a-bug.md).

## Which versions get fixes

There are no releases yet. Fixes go into the `main` branch.

## Known limits

These follow from speaking the game's protocol or from how the server is built. You don't need to report them.

| Limit | What it means for a host |
|---|---|
| Game traffic is only scrambled, with a [fixed, published key](docs/protocol/transport-cipher.md). | Anyone who can capture the traffic can read it, the server password and chat included. Don't reuse a password. |
| A game states its own address, and a player's address can change. | A [ban](docs/host/passwords-and-bans.md) isn't a lock. |
| The server answers queries about its name, settings and player names. | See [Privacy and telemetry](docs/host/privacy-and-telemetry.md). |
| A module is a native library that runs as part of the server. | Load only modules you trust as much as the server. |
| The log and a `--record` file hold what players typed; the log also holds their addresses. | Clean them before you share them. |
