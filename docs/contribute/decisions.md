# Decision record index

This page lists the choices that shape the server, what each one costs and what would reopen it. It's an index: the
linked record says more.

**Reason** says where the reason comes from. *Recorded* means a project record states it. *Inference* means we read it
from the code or its consequences. A blank option or trigger would be a guess, so those say "not recorded".

| Decision | Instead of | Costs | Reason | Reopen when | Record |
|---|---|---|---|---|---|
| Speak the stock game's protocol over raw UDP | ENet | We maintain transport, cipher and reliability ourselves | Recorded: stock games must connect unchanged | the project stops supporting stock games | [DD-01](../architecture/design-decisions.md) |
| A standalone C server | Embedding Python to run the game's scripts | Script behaviour has to be rebuilt; scripted mods don't run | Recorded | mod support needs their scripts run | [DD-02](../architecture/design-decisions.md) |
| Check files against manifests | Hashing game files on the server | The server can't offer a player a changed script; it refuses | Recorded | not recorded | [DD-03](../architecture/design-decisions.md), DIFF-03 in [deliberate differences](../validation/deliberate-differences.md) |
| Ship and map figures live in data files | Figures in code | Data has to be taken or measured and kept right | Recorded | not recorded | [DD-04](../architecture/design-decisions.md) |
| The server judges hits on its own copy of each ship, while each game flies its own | The server flying the players' ships | A player's screen can trail the server | Recorded | a comparison shows the original decides differently | [Why the server works this way](../how-it-works/design-decisions.md) |
| Run unattended: the next round starts by itself, late players wait for it | Waiting for someone at the host | Differs from the original | Recorded: the owner, DIFF-04 | a stock game shows trouble with it | [Deliberate differences](../validation/deliberate-differences.md) |
| Refuse a file the player lacks | Comparing only files both have | A player the original lets in is turned away | Recorded: the owner, DIFF-02 | not recorded | [Deliberate differences](../validation/deliberate-differences.md) |
| Don't copy every defect of the original | Full imitation | Each one needs a decision and a record | Recorded per case | players rely on the old behaviour | [Original defects](../validation/original-defects.md) |

Some differences are still marked **Open** in [deliberate differences](../validation/deliberate-differences.md): no
decision was found for them. Don't treat them as decided.

[The older design decisions](../architecture/design-decisions.md) include plans, such as collision by model mesh and the
phases, that don't describe today's server. Check the code before you rely on one.

## Add a decision

State the choice, what was rejected, what it costs, who decided and when, why, and what would change it. If nobody knows
why, write "unknown". A difference in behaviour goes in
[deliberate-differences.md](../validation/deliberate-differences.md) first.

*Applies to the main branch. There are no releases yet.*
