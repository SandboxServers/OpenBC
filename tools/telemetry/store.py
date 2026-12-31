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
import time
import urllib.error
import urllib.parse
import urllib.request

BATCH = 8 * 1024 * 1024         # bytes of rows in one insert
PACKED_BATCH = 1024 * 1024      # bytes of zstd frames in one insert
BUSY_TRIES = 150                # two seconds apart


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


def post(store, query, body=b"", encoding=None, **settings):
    """The answer's text; for a body already packed (encoding), the rows the store wrote."""
    url = store["url"].rstrip("/") + "/?" + urllib.parse.urlencode(dict(settings, query=query))
    head = {"X-ClickHouse-User": store.get("user", "default"),
            "X-ClickHouse-Key": store.get("password", "")}
    if encoding:
        head["Content-Encoding"] = encoding
    elif len(body) > 4096:
        body, head["Content-Encoding"] = gzip.compress(body, 1), "gzip"
    request = urllib.request.Request(url, data=body, headers=head, method="POST")
    for again in range(BUSY_TRIES, -1, -1):
        try:
            with OPENER.open(request, timeout=120) as answer:
                said = answer.read().decode("utf-8", "replace")
                if encoding:
                    told = json.loads(answer.headers.get("X-ClickHouse-Summary") or "{}")
                    return int(told.get("written_rows", 0))
                return said
        except urllib.error.HTTPError as error:
            why = error.read().decode("utf-8", "replace")
            # 503: a paced relay (tunnel.py) says not yet. 202: the store has too much at once.
            if (error.code == 503 or "Code: 202." in why) and again:
                time.sleep(2)
                continue
            raise SystemExit(f"the store refused ({error.code}): {why[:800]}")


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


ZSTD_MAGIC = b"\x28\xb5\x2f\xfd"


def zstd_frames(f):
    """Each whole zstd frame of a file, still packed (RFC 8878 tells its length without
    unpacking it). A frame cut off at the end, as a killed program leaves it, ends the
    reading."""
    while True:
        head = f.read(5)
        if len(head) < 5:
            return
        if head[:4] != ZSTD_MAGIC:
            raise ValueError("not a telemetry zstd file")
        flags, frame = head[4], bytearray(head)

        def take(n):
            got = f.read(n)
            frame.extend(got)
            return got if len(got) == n else None

        single = flags >> 5 & 1
        rest = (0 if single else 1) + (0, 1, 2, 4)[flags & 3] + (single, 2, 4, 8)[flags >> 6]
        if take(rest) is None:
            return
        while True:
            block = take(3)
            if block is None:
                return
            block = int.from_bytes(block, "little")
            if take(1 if block >> 1 & 3 == 1 else block >> 3) is None:     # 1: one byte, repeated
                return
            if block & 1:
                break
        if flags & 4 and take(4) is None:
            return
        yield bytes(frame)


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


def joined(frames):
    """Frames put end to end, which reads as one zstd stream, a megabyte at a time."""
    out, size = [], 0
    for frame in frames:
        out.append(frame)
        size += len(frame)
        if size >= PACKED_BATCH:
            yield b"".join(out)
            out, size = [], 0
    if out:
        yield b"".join(out)


def packed(path):
    with open(path, "rb") as f:
        return f.read(4) == ZSTD_MAGIC


def load(store, path, given=None, table="openbc.events"):
    """Rows loaded. A zstd file goes to the store as it is packed, a frame at a time, and the
    store says how many rows each held."""
    total = 0
    if packed(path):
        if given:
            raise SystemExit("--set cannot change the rows of a packed file: give the run, "
                             "scene and so on when the program flies")
        with open(path, "rb") as f:
            for part in joined(zstd_frames(f)):
                total += post(store, f"INSERT INTO {table} FORMAT JSONEachRow", part,
                              encoding="zstd", input_format_skip_unknown_fields=1,
                              wait_end_of_query=1, async_insert=0)
        return total
    for body, count in batches(path, given or {}):
        post(store, f"INSERT INTO {table} FORMAT JSONEachRow", body,
             input_format_skip_unknown_fields=1)
        total += count
    return total


SLICE = 8_000_000       # rows told apart in one query: more do not fit the store's memory limit


def slices(store, table, run):
    """The conditions that cut a run's rows into parts small enough; none if it has no rows.
    A part is a stretch of one program's row numbers: rows that are the same fall into the
    same part, and the store finds a stretch without reading the whole run for it."""
    spans = post(store, f"SELECT proc, min(seq), max(seq) FROM {table} "
                        "WHERE run = {run:String} GROUP BY proc ORDER BY proc FORMAT TSVRaw",
                 param_run=run)
    return [f"run = {{run:String}} AND proc = {proc} AND seq >= {at} AND seq < {at + SLICE}"
            for proc, low, high in (map(int, line.split()) for line in spans.splitlines())
            for at in range(low, high + 1, SLICE)]


def stored(store, run):
    """How many rows of this flight's own programs the store holds, each counted once."""
    return sum(int(post(store, "SELECT uniqExact(proc, seq, ts) FROM openbc.events "
                               f"WHERE {part} AND source IN ('server', 'bot')",
                        param_run=run) or 0)
               for part in slices(store, "openbc.events", run))


def lines_in(store, paths):
    """The rows of these packed files, counted by the store (it unpacks what we need not)."""
    total = 0
    for path in paths:
        with open(path, "rb") as f:
            for part in joined(zstd_frames(f)):
                total += post(store, "INSERT INTO openbc.counting FORMAT LineAsString", part,
                              encoding="zstd", wait_end_of_query=1, async_insert=0)
    return total


def hand_in(store, paths, run, lines=None, **settings):
    """Gets the rows of one flight's packed files into the store, none twice, however often it
    is asked. lines: how many the files hold, if known; with that many there, nothing is sent.
    Returns how many the store then holds."""
    have = stored(store, run)
    if lines is not None and have >= lines:
        return have
    def send(table):
        for path in paths:
            with open(path, "rb") as f:
                for part in joined(zstd_frames(f)):
                    post(store, f"INSERT INTO {table} FORMAT JSONEachRow", part, encoding="zstd",
                         input_format_skip_unknown_fields=1, wait_end_of_query=1,
                         async_insert=0, **settings)
    if not have:        # nothing there to tell apart: as the files are
        send("openbc.events")
    else:               # a load that was cut off: only what is not there yet
        send("openbc.incoming")
        names = ", ".join(
            row.split("\t")[0]
            for row in post(store, "DESCRIBE TABLE openbc.events FORMAT TSVRaw").splitlines()
            if not row.startswith("tier\t"))
        for part in slices(store, "openbc.incoming", run):
            post(store, f"INSERT INTO openbc.events ({names}) SELECT {names} FROM openbc.incoming "
                        f"WHERE {part} AND (proc, seq, ts) NOT IN (SELECT proc, seq, ts "
                        f"FROM openbc.events WHERE {part}) LIMIT 1 BY proc, seq, ts",
                 param_run=run, **settings)
    return stored(store, run)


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
