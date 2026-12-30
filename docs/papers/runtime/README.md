# Runtime reading path

How does the running server behave: what it is made of, how it starts and stops, what it remembers, and where it can
fall behind?

Read at commit `b1a00877`. Numbers and order checked against ed287389.

Read in this order. Each paper leans on those above it.

| Paper | Question |
|---|---|
| [Boundaries of the running system](processes.md) | What runs, and what talks to what? |
| [Boot, validation and shutdown](startup.md) | What can stop a start, and what happens at the end? |
| [Where authoritative data lives](state.md) | What is kept, and for how long? |
| [Limits and resource budgets](capacity.md) | Where are the ceilings? |
| [Logging, recording and backpressure](writers.md) | What happens when output cannot keep up? |
| [Timing and representation across platforms](portability.md) | What differs between systems? |

## Unresolved

- No small computer, long session or internet line has been measured ([capacity](capacity.md)).
- What a full queue or table does at its exact limit has mostly not been exercised ([capacity](capacity.md)).
- The macOS build has not been run by hand ([portability](portability.md)).
- Missing or incomplete data at start is not tried ([OPS-02](../../validation/pages/checks/OPS-02.md),
  [startup](startup.md)).

The order of events inside a tick is in [simulation time and ordering](../tick-order.md).
