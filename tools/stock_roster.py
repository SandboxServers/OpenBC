#!/usr/bin/env python3
"""Who is in a game, as its players are told, on either server.

    python tools/stock_roster.py LAB --third LAB3 --launcher openbc-play.exe --bin build-win \\
        --server ours|stock --out DIR [--port PORT]
    python tools/stock_roster.py --read DIR...

Three original clients, the third under the first one's name, come one after another.
Then the second quits from the menu, the third's program is ended, and the second comes
again. With --names the three are called so and nobody leaves before the end; the third's ship
destroys itself, and steps.json has the score table as each is told it. Their
packets go through a relay into wire.tsv. --read lists, for each receiver,
every transport message about players: 0 (who is who), 4 (boot), 5 (gone). steps.json
has what the server browser is told in between. With --waiting the first comes and takes
no ship for half a minute (--alone), the second comes and flies, and only then the first takes one:
steps.json has the ships' numbers as each client is told them. LAB3 is another lab, for the third
client's copy. Addresses inside the messages are not printed: they are this PC's own.
"""
import argparse
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import read_trace                                           # noqa: E402
import slow_link                                            # noqa: E402
import stock_lab                                            # noqa: E402
from stock_queries import ask, unnumbered                   # noqa: E402
from stock_world import SOVEREIGN, VORCHA, Table            # noqa: E402
from wire_view import decrypt                               # noqa: E402

NAME, BOOT, GONE = 0x00, 0x04, 0x05


def about_players(lines, repeats=False):
    """[(seconds, receiver, kind, player number, name or "")] of a wire file, once each,
    or with repeats as often as it was sent (a resend of a lost one among them). A boot
    also gives its reason, in the name's place."""
    seen, found = set(), []
    for line in lines:
        when, way, receiver, data = line.rstrip("\n").split("\t")
        data = bytes.fromhex(data)
        if way != "S>C" or len(data) < 2 or data[0] == 0x5C:
            continue
        host = receiver.rsplit(":", 1)[0]
        for kind, number, _, _, body in read_trace.parts(decrypt(data)):
            if kind == 3:                       # let in anew: its numbers start over
                seen = {k for k in seen if k[0] != receiver}
            if kind not in (NAME, BOOT, GONE) or len(body) < 4:
                continue
            key = (receiver, kind, bytes(body))
            if key in seen and not repeats:
                continue
            seen.add(key)
            rest = body[3:] if body[0] & 0x80 else body[1:]     # [flags][number] if kept
            player, name = rest[0] if rest else -1, ""
            if kind == NAME:
                name = rest[5:].decode("utf-16-le", "replace").rstrip("\0")
            elif kind == BOOT and len(rest) > 1:    # [reason][player]
                player, name = rest[1], f"reason {rest[0]}"
            found.append((float(when), host, kind, player, name))
    return found


def browser(port):
    """What a question from nobody's address is told of who is in."""
    text = unnumbered(ask(port, "\\status\\"))[0]
    words = text.split("\\")[1:]
    return {k: v for k, v in zip(words[::2], words[1::2])
            if k == "numplayers" or k.startswith("player_")}


def rows(lines):
    """The last score table a pilot reported: the players and what each has."""
    last = {f[2]: f[3:] for f in lines if len(f) > 3 and f[2] in ("players", "scores")}
    return {"players": last.get("players"), "scores": last.get("scores")}


def scene(table, a):
    def come(name, own, lab, copy, ship, at):
        game = table.start(stock_lab.client(
            lab, table.path(f"{own[-1]}-{len(table.found)}.log"), a.launcher, "127.0.0.1",
            name, copy, ship=ship, at=at, do="hold", team=0), own)
        if not game.state("flying", 60):
            table.found[f"{own} did not get in"] = True
        table.watch(5)
        return game

    def note(what):
        table.found[what] = browser(a.port)

    with slow_link.Link(a.port + 500, a.port, 0, 0, record=table.path("wire.tsv")):
        os.environ["OPENBC_GAME_PORT"] = str(a.port + 500)
        first, second, third = a.names.split(",") if a.names else ("Alpha", "Beta", "Alpha")
        first_game = come(first, "127.0.0.1", a.lab, "client", VORCHA, "0 0 0")
        beta = come(second, "127.0.0.2", a.lab, "client2", SOVEREIGN, "0 15 0")
        gamma = come(third, "127.0.0.3", a.third, "client", VORCHA, "0 -15 0")
        note("all three")
        if a.names:
            gamma.act("selfdestruct")   # a death on the renamed player's row
            table.watch(10)
            # by seat: two that asked for one name have one title
            for seat, game in enumerate((first_game, beta, gamma), 1):
                table.found[f"score rows as player {seat} ({game.what}) is told"] = rows(game.lines)
            end(table)
            return
        beta.act("quit", 3)
        table.watch(8)
        beta.__exit__()
        table.games.remove(beta)
        note("after the second quit")
        gamma.__exit__()                        # the program ends, no word to the server
        table.games.remove(gamma)
        table.watch(60)
        note("after the third was killed")
        come("Beta", "127.0.0.2", a.lab, "client2", SOVEREIGN, "0 15 0")
        note("after the second came again")
        end(table)


def waiting(table, a):
    """Alpha in the lobby alone, Beta flying, then Alpha's ship."""
    def client(name, own, copy, ship, at):
        return table.start(stock_lab.client(
            a.lab, table.path(f"{name}.log"), a.launcher, "127.0.0.1", name, copy,
            ship=ship, at=at, do="hold", team=0), own)

    alpha = client("Alpha", "127.0.0.1", "client", 0, "0 0 0")
    if not alpha.state("choosing", 60):
        table.found["Alpha did not get in"] = True
    table.found["alone from"] = time.time()
    table.watch(a.alone)
    alpha.poll()
    table.found["alone to"] = time.time()
    table.found["Alpha still in ship selection"] = alpha.in_state("choosing")
    table.found["browser after the wait"] = browser(a.port)
    beta = client("Beta", "127.0.0.2", "client2", SOVEREIGN, "0 15 0")
    if not beta.state("flying", 60):
        table.found["Beta did not get in"] = True
    table.watch(10)
    alpha.order(ship=VORCHA)
    if not alpha.state("flying", 30):
        table.found["Alpha got no ship"] = True
    table.watch(10)
    for game in (alpha, beta):
        ships = {f[4]: f[3] for f in game.lines if len(f) > 4 and f[2] == "ship"}
        table.found[f"ships as {game.what} is told"] = ships
    end(table)


def end(table):
    """The clients go before the relay does."""
    for game in [g for g in table.games if g.role != "dedi"]:
        game.__exit__()
        table.games.remove(game)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("lab", nargs="?")
    ap.add_argument("--third")
    ap.add_argument("--launcher")
    ap.add_argument("--bin", default="build-win")
    ap.add_argument("--server", choices=("ours", "stock"))
    ap.add_argument("--port", type=int, default=22101)
    ap.add_argument("--lane", type=int, default=0)
    ap.add_argument("--out")
    ap.add_argument("--names", help="of the three, with commas")
    ap.add_argument("--waiting", action="store_true")
    ap.add_argument("--alone", type=float, default=30, help="seconds of --waiting alone")
    ap.add_argument("--read", nargs="+")
    ap.add_argument("--repeats", action="store_true",
                    help="with --read: every time it was sent, not once")
    a = ap.parse_args()
    if a.read:
        for run in a.read:
            print(run)
            with open(os.path.join(run, "wire.tsv"), encoding="ascii") as f:
                found = about_players(f, a.repeats)
            start = found[0][0] if found else 0
            for when, receiver, kind, number, name in found:
                print(f"  {when - start:6.1f}  to {receiver}: {kind} about {number} {name}")
        return
    if not (a.lab and (a.third or a.waiting) and a.launcher and a.server and a.out):
        ap.error("needs LAB --third --launcher --server --out, or --read")
    with Table(a, 3) as table:
        if a.waiting:
            with slow_link.Link(a.port + 500, a.port, 0, 0, record=table.path("wire.tsv")):
                os.environ["OPENBC_GAME_PORT"] = str(a.port + 500)
                waiting(table, a)
            return
        scene(table, a)


if __name__ == "__main__":
    main()
