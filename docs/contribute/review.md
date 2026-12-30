# Review and integrate changes

A change is merged when the online build is green on all three systems, every review comment is dealt with and a
maintainer approves it. Nothing goes to `main` without the owner's yes.

## As the author

1. Keep the pull request to one change. Read your own diff first.
2. Fill in the [template](../../.github/PULL_REQUEST_TEMPLATE.md): what changed, how you tested it, where the rules come
   from and which issue it closes.
3. Say what you didn't test, and on which systems.
4. Check what else the change touches:

| If you changed | Also do |
|---|---|
| an option, settings key, console command or environment variable | its page in [docs/reference](../reference/command-line-options.md); a test holds them together |
| behaviour a player or host notices | the guide or explanation that describes it |
| code or data a closed check rests on | see [what reopens a check](../validation/audits.md#what-reopens-a-check) |
| messages sent or passed on, or the wire-format pages | see the [audits](../validation/audits.md) that reopen |
| a difference from the original, on purpose | add it to [deliberate differences](../validation/deliberate-differences.md) |
| the validation tables | run the report and the check, and commit them with the change |

## Automatic reviews

CodeRabbit reviews each push. Copilot reviews when asked. Check each finding against the code, fix what's right, and
open an issue for what needs a larger change. Read the review's summary too: some comments are only there. When
CodeRabbit is rate limited for long, a green build and all comments so far dealt with are enough.

The loop, with commands, is in [PR review process](../guides/pr-review-process.md).

## As the reviewer

- Does the diff do only what it says?
- Is each new statement about behaviour [labelled and sourced](evidence-review.md)?
- Would the new test fail without the change?
- Does it hold on all three systems?
- Is anything in it that [must not be public](clean-room.md)?

*Applies to pull requests against `main`.*
