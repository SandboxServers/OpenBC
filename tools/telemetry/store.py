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


def lz4_block(data):
    """One LZ4 block unpacked (doc/lz4_Block_format.md of the LZ4 project)."""
    out, at, end = bytearray(), 0, len(data)

    def longer(length):
        nonlocal at
        if length == 15:
            while True:
                more = data[at]
                at += 1
                length += more
                if more != 255:
                    break
        return length

    while at < end:
        token = data[at]
        at += 1
        literal = longer(token >> 4)
        out += data[at:at + literal]
        at += literal
        if at >= end:       # the last sequence has no match
            break
        back = data[at] | data[at + 1] << 8
        at += 2
        length = longer(token & 15) + 4
        start = len(out) - back
        if start < 0 or not back:
            raise ValueError("not an LZ4 block")
        if back >= length:
            out += out[start:start + length]
        else:               # runs into what it writes: the pattern repeats
            out += (out[start:] * (length // back + 1))[:length]
    return bytes(out)


def lz4_frames(f):
    """The unpacked bytes of each block of the LZ4 frames in a file, as the sender writes
    them (no checksums). A frame cut off at the end, as a killed program leaves it, ends
    the reading."""
    while True:
        head = f.read(7)
        if len(head) < 7:
            return
        if head[:4] != b"\x04\x22\x4d\x18" or head[4] != 0x60:
            raise ValueError("not a telemetry LZ4 file")
        while True:
            size = f.read(4)
            if len(size) < 4:
                return
            n = int.from_bytes(size, "little")
            if not n:
                break
            data = f.read(n & 0x7FFFFFFF)
            if len(data) < n & 0x7FFFFFFF:
                return
            yield data if n >> 31 else lz4_block(data)


def lines(f, path):
    """A file's lines, packed or not."""
    if not path.endswith(".lz4"):
        yield from f
        return
    rest = b""
    for block in lz4_frames(f):
        parts = (rest + block).split(b"\n")
        rest = parts.pop()
        for part in parts:
            yield part + b"\n"
    if rest:
        yield rest


def batches(path, given):
    """Whole rows, a few megabytes at a time. A last line cut off, as a killed program
    leaves it, is left out."""
    rows, size = [], 0
    opener = gzip.open if path.endswith(".gz") else open
    with opener(path, "rb") as f:
        for line in lines(f, path):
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
