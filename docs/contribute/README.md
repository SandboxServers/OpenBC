# Choose a contribution

A first pull request can be small: one page made clearer, one test, one comparison scene or one fix. Pick the row that
fits what you have.

| You want to | You need | Start here | Done when |
|---|---|---|---|
| Report what's wrong | a server and a game | [Report a bug](../host/report-a-bug.md) | someone else can make it happen |
| Fix a guide | a text editor | [How to write OpenBC documentation](docs-style.md) | each statement is checked against the code, `--help`, a test or a record |
| Add a test | a C compiler or Python 3 | [Unit and integration tests](../testing/unit-and-integration-tests.md) | it fails without the behaviour and passes with it |
| Add a comparison scene or run | the original game and the lab | [Compare OpenBC with the original](../testing/compare-with-the-original.md) | the runs are in [the records](../validation/README.md), whatever came out |
| Change the server | a C compiler | [Find the implementing component](layout.md) | tests pass, pages are updated, the source of the rule is named |

## Before your first pull request

1. [Set up a development tree](setup.md).
2. Read [Handle evidence and contributed data](clean-room.md). It says what must never be committed.
3. Read [Review and integrate changes](review.md), so you know what happens next.

## The rest of this section

- [Code and test across platforms](portability.md)
- [Review a behavioral claim](evidence-review.md)
- [What parallel Codex tasks bought OpenBC](container-maxxing.md)
- [Decision record index](decisions.md)
- [Prepare and support a release](release.md)
- [Build the documentation website](site.md)
- [Changes the pages wait for](revisit.md)

*Applies to the main branch. There are no releases yet.*
