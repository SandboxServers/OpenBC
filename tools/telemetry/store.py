#!/usr/bin/env python3
"""Talks to the telemetry store: loads the files that servers wrote, and asks questions.
Standard library only.

    python tools/telemetry/store.py load FILE... [--set run=NAME] [--set scene=NAME] ...
    python tools/telemetry/store.py ask "SELECT event, count() FROM openbc.events GROUP BY event"

Who to talk to is in a JSON file {"url", "user", "password"}, kept outside the repository:
--config, or OPENBC_TELEMETRY_STORE. Loading needs a user that may insert."""

import argparse
import gzip
import json
import os
import sys
import urllib.error
import urllib.parse
import urllib.request

BATCH = 8 * 1024 * 1024         # bytes of rows in one insert


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args):      # the password goes to the store and nowhere else
        return None


OPENER = urllib.request.build_opener(NoRedirect)


def config(path):
    path = path or os.environ.get("OPENBC_TELEMETRY_STORE")
    if not path:
        raise SystemExit("say where the store is: --config or OPENBC_TELEMETRY_STORE")
    with open(path, encoding="utf-8-sig") as f:
        return json.load(f)


def post(store, query, body=b"", **settings):
    url = store["url"].rstrip("/") + "/?" + urllib.parse.urlencode(dict(settings, query=query))
    head = {"X-ClickHouse-User": store.get("user", "default"),
            "X-ClickHouse-Key": store.get("password", "")}
    if len(body) > 4096:
        body, head["Content-Encoding"] = gzip.compress(body, 1), "gzip"
    request = urllib.request.Request(url, data=body, headers=head, method="POST")
    try:
        with OPENER.open(request, timeout=120) as answer:
            return answer.read().decode("utf-8", "replace")
    except urllib.error.HTTPError as error:
        raise SystemExit(f"the store refused: {error.read().decode('utf-8', 'replace')[:800]}")


def batches(path, given):
    """Whole rows, a few megabytes at a time. A last line cut off, as a killed program
    leaves it, is left out."""
    rows, size = [], 0
    opener = gzip.open if path.endswith(".gz") else open
    with opener(path, "rb") as f:
        for line in f:
            if not line.endswith(b"}\n"):
                continue
            if given:
                row = json.loads(line)
                row.update(given)
                line = json.dumps(row).encode() + b"\n"
            rows.append(line)
            size += len(line)
            if size >= BATCH:
                yield b"".join(rows), len(rows)
                rows, size = [], 0
    if rows:
        yield b"".join(rows), len(rows)


def load(store, path, given=None, table="openbc.events"):
    total = 0
    for body, count in batches(path, given or {}):
        post(store, f"INSERT INTO {table} FORMAT JSONEachRow", body,
             input_format_skip_unknown_fields=1)
        total += count
    return total


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--config")
    commands = parser.add_subparsers(dest="command", required=True)
    one = commands.add_parser("load")
    one.add_argument("files", nargs="+")
    one.add_argument("--set", action="append", default=[], metavar="COLUMN=VALUE")
    one.add_argument("--table", default="openbc.events")
    two = commands.add_parser("ask")
    two.add_argument("query")
    args = parser.parse_args(argv)

    store = config(args.config)
    if args.command == "ask":
        print(post(store, args.query, default_format="PrettyCompactMonoBlock",
                   wait_end_of_query=1), end="")       # a query that fails part way fails
        return 0
    given = dict(x.split("=", 1) for x in args.set)
    for path in args.files:
        print(f"{path}: {load(store, path, given, args.table)} rows")
    return 0


if __name__ == "__main__":
    sys.exit(main())
