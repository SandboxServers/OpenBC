# RUN-03, an engineering duel: result (build d93e8ea4, undrawn, 2027-01-02)

Rule: `run03-rule.md`. Scene `run03`, 3 runs per server, graded with `run03-grade.py`.

**Ours did as the original in 3 of 3.**

| | Ours (3) | Original (3) |
|---|---|---|
| Speed with the engines low | 0 | 0 |
| Alpha moves again after the repair order, s | 138.4, 139.2, 137.2 | 137.3, 139.2, 139.1 |
| Beta, joined midway, sees it move, s | 138.3, 140.6, 138.6 | 138.3, 139.7, 140.6 |
| Beta's view of Alpha's systems at the end, largest difference, percent | 0.0, 0.0, 0.39 | 0.0, 0.0, 0.40 |
| Main battery at the four readings | 196863, 168627 to 169412, 155294, 139608 to 140392 | 196863 to 197647, 168627 to 170980, 155294 to 156078, 140392 to 141176 |

No crash, hang or drop. The repair order was given for the engines only, and engines and shield generator were mended
side by side; a reordering that changes which one goes first was not separately shown. "Escape" is Alpha moving off at 9
percent speed once the engines work; nobody was shooting at it.
