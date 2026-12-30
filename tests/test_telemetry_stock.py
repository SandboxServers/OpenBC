#!/usr/bin/env python3
"""The stock pilot's log becomes the rows our own programs tell (tools/telemetry/stock.py)."""

import contextlib
import http.client
import http.server
import io
import json
import os
import sys
import shutil
import tempfile
from unittest import mock
import threading

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                                "tools", "telemetry"))

import stock                                                      # noqa: E402
import tunnel                                                     # noqa: E402
import stock_lab
import wire_view                                                  # noqa: E402
import store                                                      # noqa: E402
import bot_fight                                                  # noqa: E402
import mods                                                       # noqa: E402
import campaign_session                                           # noqa: E402


def check(name, good):
    print("  %s %s" % ("ok  " if good else "FAIL", name))
    return bool(good)


def paced():
    """The relay hands on what is within the rate and turns away what is over it."""
    class Store(http.server.BaseHTTPRequestHandler):
        def do_POST(self):
            got.append(self.rfile.read(int(self.headers["Content-Length"])))
            self.send_response(200)
            self.end_headers()

        def log_message(self, *args):
            pass

    got, now = [], [0.0]
    budget = tunnel.Budget(100, clock=lambda: now[0])
    store_end = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Store)
    relay = tunnel.pace(0, store_end.server_port, budget)
    for server in (store_end, relay):
        threading.Thread(target=server.serve_forever, daemon=True).start()

    def post(body):
        to = http.client.HTTPConnection("127.0.0.1", relay.server_port, timeout=10)
        to.request("POST", "/", body)
        status = to.getresponse().status
        to.close()
        return status

    seen = [post(b"a" * 500), post(b"b" * 500)]
    now[0] = 10.0
    seen.append(post(b"c"))
    for server in (relay, store_end):
        server.shutdown()
        server.server_close()
    return check("the relay holds what goes to the store under its rate",
                 seen == [200, 503, 200] and got == [b"a" * 500, b"c"])


def main():
    species = {9: ("Testship", ["Hull", "Impulse Engines", "Port Impulse"])}
    log = ["0\t100.000\tstate\tship 9 chosen",
           "1\t101.000\tship\tAlpha\t1073741823\t2\t1\t2\t3\t0\t3\t4\t*\t100,50,*,*,*,*\t0\t0 1 0",
           "2\t101.000\tparts\t1073741823\t0\t*|",
           "3\t101.000\tparts\t1073741823\t1\t80,40",
           "4\t102.000\tshot\t7.5\t1073741843\tPhoton\t150\t1 2 3",
           "5\t103.000\tgear\tAlpha\talert=2",
           "cut off"]
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "alpha.log"), "w", newline="\n") as f:
            f.write("\n".join(log))
        with open(os.path.join(folder, "run.json"), "w") as f:
            f.write('{"scene": "controls 2 d438f5d5"}')
        rows = list(stock.rows(folder, species))
    by = {r["event"]: r for r in rows}
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "alpha.log"), "w", newline="\n") as f:
            f.write("\n".join(log))
        with open(os.path.join(folder, "run.json"), "w") as f:
            f.write('{"mod": "A Mod, 1.0"}')
        modded = list(stock.rows(folder, species))
    texts = sorted({(r["event"], k, v) for r in modded for k, v in r["s"].items()})
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "run.json"), "w") as f:
            json.dump(dict(mods.STOCK_MARKS, scene="x"), f)
        as_stock = stock.mod_of(folder)
        with open(os.path.join(folder, "run.json"), "w") as f:
            json.dump(dict(mods.STOCK_MARKS, client_scripts="0123456789ab"), f)
        other_files = stock.mod_of(folder)
    with mock.patch.dict(os.environ, {"OPENBC_MOD": "A Mod, 1.0"}), \
            tempfile.TemporaryDirectory() as folder:
        os.mkdir(os.path.join(folder, "data"))
        with open(os.path.join(folder, "data", "telemetry.on"), "w"):
            pass
        told_argv = bot_fight.telemetry_sink(folder, "rows.jsonl")[0]
    with mock.patch.dict(os.environ, {"OPENBC_MOD": ""}):
        untold_argv = mods.tag()
    keys = next(r["n"] for r in modded if r["event"] == "ship.systems")
    numbered = [r["n"].get("species") for r in rows + modded if r["event"] == "ship.state"]
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "alpha.log"), "w", newline="\n") as f:
            f.write("0\t104.000\tpower\t8.0\tAlpha\t100.0\t50.0\t900.0\t400.0\n")
        power = [r for r in stock.rows(folder, species) if r["event"] == "ship.power"]
    done = [
        check("an unlabelled flight with other game files than stock counts as modded",
              as_stock == "" and other_files == "unnamed"),
        check("OPENBC_MOD tags every program the lab starts with telemetry",
              told_argv[-2:] == ["--telemetry-tag", "mod=A Mod 1.0"] and untold_argv == []),
        check("a modded flight says the mod's name and version, and none of its texts",
              texts == [("producer.start", "from", "pilot log"), ("producer.start", "mod", "A Mod 1.0")]
              and "system1" in keys and "Impulse Engines" not in keys),
        check("a ship's state from the original says its species number, a mod's too",
              numbered == [9, 9]),
        check("the flight's record names the scene", rows[0]["scene"] == "controls"),
        check("a power line is told as ours is",
              len(power) == 1 and power[0]["n"]["main"] == 100.0
              and power[0]["n"]["dispensed"] == 400.0 and power[0]["s"]["name"] == "Alpha"),
        check("every whole line is a row, between a start and an end",
              [r["event"] for r in rows] == ["producer.start", "pilot.state", "ship.state",
                                             "ship.systems", "shot.launch", "pilot.gear",
                                             "telemetry.end"]),
        check("no hole in the numbers, and the end says how many",
              [r["seq"] for r in rows] == list(range(1, 8)) and by["telemetry.end"]["n"]["told"] == 7),
        check("a ship's place, speed and shields",
              by["ship.state"]["n"]["speed"] == 5.0 and by["ship.state"]["n"]["hull_pct"] == 100.0
              and by["ship.state"]["n"]["shield_pct.rear"] == 50.0),
        check("its systems, named as ours are",
              by["ship.systems"]["n"] == {"object": 1073741823, "Hull": 100.0,
                                          "Impulse Engines": 80.0, "Port Impulse": 40.0}),
        check("a stock host would make it server=stock; without one it is ours",
              rows[0]["server"] == "ours"),
    ]
    with tempfile.TemporaryDirectory() as folder:
        game = stock_lab.StockGame.__new__(stock_lab.StockGame)
        game.folder = os.path.join(folder, "game")
        os.mkdir(game.folder)
        with open(os.path.join(game.folder, "packets.log"), "w") as f:
            f.write("0")
        with open(os.path.join(folder, "alpha.log"), "w") as game.log:
            game.keep_traces()
        done.append(check("a traced game's file is kept beside its log, and is not there twice",
                          sorted(os.listdir(folder)) == ["alpha.log", "alpha.packets.trace", "game"]
                          and not os.listdir(game.folder)))
    with tempfile.TemporaryDirectory() as folder:
        order = []
        game = stock_lab.StockGame.__new__(stock_lab.StockGame)
        game.process = type("Ended", (), {"pid": 0, "kill": lambda s: None, "wait": lambda s: None})()
        game.lock = type("Lock", (), {"close": lambda s: order.append("folder let go")})()
        game.keep_device = game.put_back = lambda: None
        game.keep_traces = lambda: order.append("traces kept")
        game.log = game.track = io.StringIO()
        with mock.patch.object(stock_lab.subprocess, "run"):
            game.end()
        done.append(check("the trace is kept before the folder is another runner's",
                          order == ["traces kept", "folder let go"]))
    with tempfile.TemporaryDirectory() as folder:
        flight = os.path.join(folder, "job-a", "try1")
        os.makedirs(flight)
        seen = "0\t%s\tshot\t%s\t7\tPhoton\t500\t1 2 3\n"
        with open(os.path.join(flight, "alpha.log"), "w", encoding="utf-8", newline="\n") as f:
            f.write("0\t100.000\tstate\tAndr\u00e9\n" + seen % ("101.000", "1.0")
                    + seen % ("102.000", "2.0"))
        told = list(stock.rows(flight, species))
    shots = [r for r in told if r["event"].startswith("shot.")]
    done += [
        check("a farm's flight is called as our server calls it",
              told[0]["run"] == "job-a/try1"),
        check("a shot's first sighting is its launch, the rest are where it is",
              [r["event"] for r in shots] == ["shot.launch", "shot.state"]
              and shots[1]["n"]["x"] == 1.0 and shots[1]["n"]["z"] == 3.0
              and "vx" not in shots[1]["n"]),
        check("the runner's log is read as it was written",
              told[1]["s"]["text"] == "Andr\u00e9"),
    ]
    with tempfile.TemporaryDirectory() as folder:
        game = stock_lab.StockGame.__new__(stock_lab.StockGame)
        game.folder = os.path.join(folder, "game")
        os.mkdir(game.folder)
        with open(os.path.join(game.folder, "packets.log"), "w") as f:
            f.write("0")
        move, calls = shutil.move, []

        def once_held(a, b):
            calls.append(a)
            if len(calls) == 1:
                raise PermissionError
            return move(a, b)
        with open(os.path.join(folder, "alpha.log"), "w") as game.log, \
                mock.patch.object(stock_lab.shutil, "move", once_held):
            game.keep_traces()
        done.append(check("a trace renamed and not moved at once is moved on the next try",
                          os.path.exists(os.path.join(folder, "alpha.packets.trace"))
                          and not os.listdir(game.folder)))
    with tempfile.TemporaryDirectory() as folder:
        # a connect that ends in a password, then a reliable chat and its acknowledgement
        connect = bytes([0x03, 17]) + bytes(11) + b"s\0e\0"
        chat = bytes([0x32, 8, 0x80, 5, 0, 0x2C, 1, 2])
        lines = []
        for way, body in ((">", bytes([0xFF, 1]) + connect), ("<", bytes([1, 1]) + chat),
                          (">", bytes([2, 1, 0x01, 5, 0, 0x80]))):
            sealed = wire_view.decrypt(body, sealing=True)
            lines.append("1798500000000000\t100\t%s\t127.0.0.2:5\t%d\t%s\n"
                         % (way, len(sealed), sealed.hex().upper()))
        with open(os.path.join(folder, "alpha.packets.trace"), "w", newline="\n") as f:
            f.write("".join(lines))
        told = list(stock.rows(folder, species))
    msgs = [r for r in told if r["event"].startswith("msg.")]
    done += [
        check("a packet log gives each message, both ways, and each packet",
              [r["event"] for r in msgs] == ["msg.out", "msg.in", "msg.out"]
              and [r["event"] for r in told].count("net.packet.out") == 2),
        check("a message is read as ours reads it",
              msgs[1]["n"]["opcode"] == 0x2C and msgs[1]["n"]["seq"] == 5
              and msgs[1]["s"]["name"] == "ChatMessage" and msgs[1]["n"]["peer"] == 2
              and msgs[2]["s"]["kind"] == "ACK" and msgs[2]["n"]["seq"] == 5),
        check("the password is not told",
              msgs[0]["s"]["bytes"] == bytes(11).hex()),
    ]
    # A store that takes one batch and then fails, as a load broken off.
    taken, fail = [], [True]

    def post(_, query, body=b"", **__):
        if query.startswith("SELECT"):
            return "".join("%d\t%d\n" % (r["proc"], r["seq"]) for r in taken)
        if taken and fail[0]:
            raise OSError("broken off")
        taken.extend(json.loads(line) for line in body.splitlines())
        return 0
    many = [{"proc": 7, "run": "it's", "seq": i} for i in range(1, 45001)]
    with mock.patch.object(stock.store, "post", post), \
            mock.patch.object(stock.store, "config", lambda *_: None), \
            mock.patch.object(stock, "rows", lambda *_: iter(many)), \
            mock.patch.object(stock, "classes", dict), \
            tempfile.TemporaryDirectory() as folder, \
            contextlib.redirect_stdout(io.StringIO()):
        try:
            stock.main([folder])
        except OSError:
            pass
        broken, fail[0] = len(taken), False
        stock.main([folder])
        stock.main([folder])
    done.append(check("a load broken off is finished by the next, and nothing is there twice",
                      broken == 20000 and [r["seq"] for r in taken] == list(range(1, 45001))))
    with tempfile.TemporaryDirectory() as bins:
        plain = bot_fight.commands(bins, bins, 1, 1, 4, "galaxy", 10)
        os.mkdir(os.path.join(bins, "data"))
        open(os.path.join(bins, "data", "telemetry.on"), "w").close()
        told = bot_fight.commands(bins, bins, 1, 1, 4, "galaxy", 10)
        done.append(check("a bot fight tells telemetry only with data/telemetry.on",
                          all("--telemetry" not in a for a in plain)
                          and all("--telemetry" in a for a in told)))
        named = os.path.join(bins, "writer.json")
        with open(named, "w") as f:
            f.write('{"url": "http://127.0.0.1:1", "user": "writer", "password": "pw"}')
        with open(os.path.join(bins, "data", "telemetry.on"), "w") as f:
            f.write(named + "\n")
        sink, secret = bot_fight.telemetry_sink(bins, "unused")
        done.append(check("a named settings file sends to a store, its password not an argument",
                          sink == ["--telemetry", "http://127.0.0.1:1", "--telemetry-user", "writer"]
                          and secret == {"OPENBC_TELEMETRY_PASSWORD": "pw",
                                     "OPENBC_TELEMETRY_SPOOL": "unused"}))
        with open(os.path.join(bins, "data", "telemetry.on"), "w") as f:
            f.write(os.path.join(bins, "absent.json") + "\n" + named + "\n")
        second = bot_fight.telemetry_sink(bins, "unused")[0][1]
        done.append(check("a farm's run is called by its job and try",
                          bot_fight.run_name(os.path.join(bins, "c-x-1", "try2")) == "c-x-1/try2"
                          and bot_fight.run_name(os.path.join(bins, "mine")) == "mine"))
        os.remove(named)
        done.append(check("the first settings file there counts, and a file without any",
                          second == "http://127.0.0.1:1" and
                          bot_fight.telemetry_sink(bins, "here")[0] == ["--telemetry", "file:here"]))
    with tempfile.TemporaryDirectory() as bins:
        def planned():
            said = io.StringIO()
            with contextlib.redirect_stdout(said):
                campaign_session.main(["--host", "a", "--session", "2", "--bin", bins, "--plan"])
            return json.loads(said.getvalue())
        before = planned()
        os.mkdir(os.path.join(bins, "data"))
        open(os.path.join(bins, "data", "telemetry.on"), "w").close()
        after = planned()
        done.append(check("a campaign session that tells telemetry says so, as long as any",
                          "telemetry" not in before and after["telemetry"] is True
                          and after["hours"] == before["hours"]))
    # "ab" as literals, then 9 bytes from 2 back, which runs into what it writes, then "z"
    block = bytes([0x25]) + b"ab" + bytes([2, 0]) + bytes([0x10]) + b"z"
    frame = b"\x04\x22\x4d\x18\x60\x70\x73" + len(block).to_bytes(4, "little") + block + bytes(4)
    whole = store.lz4_block(block)
    cut = list(store.lz4_frames(io.BytesIO(frame + frame[:9])))
    done.append(check("the loader unpacks a block, and stops at a frame cut off",
                      whole == b"ab" + b"ababababa" + b"z" and cut == [whole]))
    done.append(paced())
    track = ["wall_ms\tsource\tkind\tship_id\tname\tclass\tx\ty\tz\tspeed\thull\tshields"
             "\tsubsystems\tdetail"]
    ship = "\tserver\t%s\t0x3FFFFFFF\tAlpha\tTestship\t1\t2\t3\t4\t%s\t100,50,9,9,9,9\t%s\t%s"
    for i, said in enumerate([("spawn", "100", "-", "-"), ("ship", "100", "100|80,40", "-"),
                              ("ship", "90", "100|80,40", "-"), ("ship", "0", "-", "wreck"),
                              ("death", "0", "-", "-")]):
        track.append(str(101000 + 200 * i) + ship % said)
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "server.tsv"), "w", newline="\n") as f:
            f.write("\n".join(track) + "\n")
        with open(os.path.join(folder, "run.json"), "w") as f:
            f.write('{"scene": "arcs 1 ab", "openbc_build": "main 1234567 0123456789ab"}')
        ours = list(stock.rows(folder, species))
        with open(os.path.join(folder, "telemetry-server-0.jsonl.zst"), "w"):
            pass
        told = list(stock.rows(folder, species))
        os.remove(os.path.join(folder, "telemetry-server-0.jsonl.zst"))
        # a campaign names its server's file without a number
        with open(os.path.join(folder, "telemetry-server.jsonl.zst"), "w"):
            pass
        campaign = list(stock.rows(folder, species))
        os.remove(os.path.join(folder, "telemetry-server.jsonl.zst"))
        # somebody else on a used number, standing as the last one did
        with open(os.path.join(folder, "server.tsv"), "a", newline="\n") as f:
            f.write(track[2].replace("101200", "102000").replace("Alpha", "Bravo") + "\n")
        second = [r for r in stock.rows(folder, species) if r["event"] == "ship.systems"]
        with open(os.path.join(folder, "server.log"), "w", newline="\n") as f:
            f.write("0\t100.000\tstate\thosting\n")
        original = [r for r in stock.rows(folder, species) if r["source"] == "server track"]
    states = [r["n"] for r in ours if r["event"] == "ship.state"]
    done.append(check("a flight our server told nothing of has its side from the track file",
                      [r["event"] for r in ours] ==
                      ["producer.start", "track.spawn", "ship.state", "ship.systems",
                       "ship.state", "ship.state", "track.death", "telemetry.end"]
                      and states[1]["hull_pct"] == 90 and states[2]["dead"] == 1
                      and states[0]["species"] == 9 and states[0]["shield_pct.rear"] == 50
                      and ours[3]["n"]["Port Impulse"] == 40 and ours[0]["build"] == "main 1234567"
                      and {r["source"] for r in ours} == {"server track"}
                      and [r["seq"] for r in ours] == list(range(1, 9))))
    done.append(check("not one that told its own, nor one the original served",
                      not told and not original))
    done.append(check("nor a campaign's match that told its own", not campaign))
    done.append(check("a new player on a used number has its systems told",
                      [r["s"]["name"] for r in second] == ["Alpha", "Bravo"]))
    # two zstd frames of one raw block each, then one cut off
    one = b"\x28\xb5\x2f\xfd\x20\x03" + (1 | 3 << 3).to_bytes(3, "little") + b"abc"
    two = b"\x28\xb5\x2f\xfd\x20\x02" + (1 | 2 << 3).to_bytes(3, "little") + b"de"
    done.append(check("the loader finds each whole zstd frame",
                      list(store.zstd_frames(io.BytesIO(one + two + one[:8]))) == [one, two]))
    print("%d/%d passed" % (sum(done), len(done)))
    return 0 if all(done) else 1


if __name__ == "__main__":
    sys.exit(main())
