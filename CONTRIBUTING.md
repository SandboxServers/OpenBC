# Contribute to OpenBC

You can help by playing on a server and reporting what differs, or by sending a change to the docs, the tests or the
server. Start with [Choose a contribution](docs/contribute/README.md).

OpenBC is a replacement dedicated server for Bridge Commander 1.1 multiplayer. The game client in `src/client` isn't
usable yet.

## Before you start

- **Report first, then build big.** For a large change, open an
  [issue](https://github.com/SandboxServers/OpenBC/issues/new/choose) and discuss it before you write it.
- **Security problem?** Don't describe it in an issue. Follow [SECURITY.md](SECURITY.md).
- **Using an AI coding agent?** It must also follow [AGENTS.md](AGENTS.md).

## Rules every change meets

| Rule | Where it's explained |
|---|---|
| Write your own code. Never paste original or decompiled code, or game or mod files. | [Handle evidence and contributed data](docs/contribute/clean-room.md) |
| Say where each protocol or game rule comes from, and what isn't known. | [Review a behavioral claim](docs/contribute/evidence-review.md) |
| It builds and runs on Windows, Linux and macOS, without compiler warnings. | [Code and test across platforms](docs/contribute/portability.md) |
| Tests pass, and a change in behaviour comes with a test. | [Set up a development tree](docs/contribute/setup.md) |
| Pages that describe the changed behaviour change with it. | [Review and integrate changes](docs/contribute/review.md) |

## Send a change

1. Fork the repository, or branch if you have write access. Don't commit to `main`.
2. Make one change per pull request.
3. Build and test it, as in [Set up a development tree](docs/contribute/setup.md).
4. Open a pull request against `main` and fill in every section of the template.
5. Answer the [review](docs/contribute/review.md). A maintainer merges.

## License

Contributions are accepted under the project's license, the GNU General Public License, version 3: see
[LICENSE](LICENSE). Code from other projects keeps its own license and is listed in
[LICENSE-THIRD-PARTY](LICENSE-THIRD-PARTY).
