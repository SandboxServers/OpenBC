# Changes the pages wait for

A page that describes today's behaviour, and will be wrong after a coming change, carries a hidden comment:
`<!-- to revisit when in main: <change> -->`. [revisit.csv](revisit.csv) says for each change who updates the pages and
what in the code shows that the change has arrived.

`tests/test_docs_pages.py` fails when:

- a comment names a change that isn't in the table, or
- the change has arrived and a page still waits for it.

To close one, update each page it names, remove its comments and then its row.

## Find pages whose code changed

```bash
python tools/docs_report.py
```

It lists each page that links to a source file changed since the page was last committed. It's a list to look through,
not a list of faults.
