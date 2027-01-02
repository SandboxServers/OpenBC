# OpenBC documentation

Pick what you want to do. To host a game tonight, go straight to your system.

**[Host on Windows](host/quickstart-windows.md)** ·
**[Host on Linux](host/quickstart-linux.md)** ·
**[Join a game](play/join-a-server.md)** ·
**[Something went wrong](host/troubleshooting.md)**

**Which version:** these pages describe the `main` branch. There are no releases yet. The program, its data files and the
pages should come from the same commit; see [Choose a compatible build](start/builds.md). Pages about plans say so, and
older design pages may describe things that aren't built.

## Use it

| You want to | Start here |
|---|---|
| find your way the first time | [Choose a path through OpenBC](start/README.md) |
| play with friends | [Play with friends](play/README.md) |
| run a server | [Host a game](host/README.md) |
| know what works | [What works on this build](start/scope.md) |
| look up a setting or rule | [Reference](reference/README.md) |

## Understand it

| Area | What's there |
|---|---|
| [How it works](how-it-works/README.md) | Short, illustrated explanations, with links to the technical papers |
| [Technical papers](papers/README.md) | How the server settles a game, one question at a time, with its evidence |
| [Protocol](protocol/README.md) | The wire protocol: [reference](protocol/protocol-reference.md), [transport](protocol/transport-layer.md), [cipher](protocol/transport-cipher.md), [GameSpy](protocol/gamespy-protocol.md) |
| [Wire formats](wire-formats/README.md) | One specification for each message |
| [Network flows](network-flows/README.md) | [Joining](network-flows/join-flow.md), [leaving](network-flows/disconnect-flow.md) and the wire format audit |
| [Game systems](game-systems/README.md) | Combat, power, repair, shields, weapons, collisions, scoring and more, including the [data registry](game-systems/data-registry/) |
| [Architecture](architecture/server-architecture.md) | Design documents: [server authority](architecture/server-authority.md), [the original engine](architecture/engine-reference.md), [shared code](architecture/shared-code.md). The first is an early proposal. |

## Check it, test it, change it

| Area | What's there |
|---|---|
| [Validation](validation/README.md) | How we compare with the original: [each check and its proof](validation/pages/README.md), [where it stands](validation/STATUS.md) |
| [Testing](testing/README.md) | [Unit and integration tests](testing/unit-and-integration-tests.md), [comparing with the original](testing/compare-with-the-original.md), [building the lab](testing/build-the-lab.md), [how we know a check is true](testing/how-we-know.md), [what "proven" means](testing/what-proven-means.md) |
| [Contributing](contribute/README.md) | [Choose a contribution](contribute/README.md), [how to write these pages](contribute/docs-style.md) |
| [Guides for contributors](guides/coding-patterns.md) | [Coding patterns](guides/coding-patterns.md), [portability](guides/cross-platform.md), [dependency pitfalls](guides/tech-stack-gotchas.md), [review process](guides/pr-review-process.md), [staged fights](guides/staged-fights.md), [test farm](guides/test-farm.md), [remote administration](guides/remote-administration.md) |
| [Lab operations](operations/README.md) | Test machines, Mission Control and stored data |
| [Telemetry](telemetry/README.md) | What can be recorded, and how to turn it on. It's off by default. |
| [Test suite](../tests/README.md) and [tools](../tools/README.md) | Notes beside the code |

## Modding

Much of this is planned and not built. Each page says what works today. See
[which modded games you can host](modding/README.md), then
[Getting started](modding/getting-started.md), then [TOML settings](modding/toml-reference.md),
[Lua scripting](modding/lua-scripting-guide.md), [C modules](modding/dll-module-guide.md) or
[total conversions](modding/total-conversion-guide.md). The design is in
[Plugin system](architecture/plugin-system.md) and [Event system](architecture/event-system.md).

## Plans and history

These record ideas and past work. They don't say what the server does today.

- [Planning](planning/gamemode-system.md): game modes, [extensibility](planning/extensibility-points-plan.md),
  [cut content](planning/cut-content-analysis.md), [ships flown by the server](planning/server-ai-ships.md),
  [how players fight](planning/how-players-fight.md)
- [Known issues and resolved incidents](bugs/README.md)
- [Archive](archive/README.md)
