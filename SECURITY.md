# Report a sensitive problem

**This repository has no private reporting channel yet, so don't put any details in an issue.** Open an issue that only
asks for a private contact.

## How to report

1. Open [a new issue](https://github.com/SandboxServers/OpenBC/issues/new/choose). Issues are public.
2. Title it `Security: please give me a private contact`.
3. Write nothing about the problem: no steps, no affected part, no log, no file, no proof of concept.
4. Wait for a maintainer to say how to send the details privately.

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
