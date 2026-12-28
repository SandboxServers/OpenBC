#!/usr/bin/env python3
"""Who is let in: the password and the ban list, on either server.

    python tools/stock_access.py LAB --launcher openbc-play.exe --bin build-win \\
        --server ours|stock --scene password|ban --out DIR [--port PORT]

password: a server with a password, and one original client after another: without one,
with a wrong one, with the right one in other letters. ban: first a list naming nobody's
address, and from that client's connect message the address a client says it has (one of
this PC's own on its networks); then a list naming the address the next client's packets
come from, the one it says, and that one's pattern with 255. The said address is not
written into steps.json or printed; it is in the wire file and ours' ban list is removed.
takeover: a player is in a server with a password, and the connect message of a client
that had a wrong one is sent again from that player's own address and port, with another
connect key (every start of a lab client gives the same one). What each client says,
and how long after its start, goes to steps.json; the packets of the clients that go
through the relay, to wire-NAME.tsv for tools/wire_view.py. The server browser's answer
is noted too. Loopback only.
"""

import argparse
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import slow_link                                            # noqa: E402
import stock_lab                                            # noqa: E402
from stock_door import news                                 # noqa: E402
from stock_queries import ask, unnumbered                   # noqa: E402
from stock_world import VORCHA, Table                       # noqa: E402
from wire_view import decrypt                               # noqa: E402

PASSWORD = "Secret"


class Door(Table):
    """A server with a password or a ban list."""

    def banlist(self, text):
        """The original reads the file where it runs, ours the one it is given."""
        if self.a.server == "stock":
            path = os.path.join(self.a.lab, "dedi", "banlist.txt")
        else:
            path = self.path("banlist.txt")
        with open(path, "w", encoding="ascii", newline="\r\n") as f:
            f.write(text)
        return path

    def __enter__(self):
        a = self.a
        password = PASSWORD if a.scene != "ban" else None
        if a.scene == "ban":
            path = os.path.join(a.lab, "dedi", "banlist.txt")
            if a.server == "stock" and os.path.exists(path):
                raise SystemExit(f"{path} is there already: not mine to change")
            self.made = self.banlist("192.0.2.1\n")             # nobody's, for a start
        try:
            return self.start_server(password)
        except BaseException:
            self.remove_banlist()       # no __exit__ follows a failed __enter__
            raise

    def start_server(self, password):
        a = self.a
        if a.server == "stock":
            self.dedi = self.start(stock_lab.dedi(a.lab, self.path("server.log"),
                                                  a.launcher, self.system,
                                                  password=password))
            if not self.dedi.state("hosting", 60):
                self.__exit__()
                raise SystemExit("the original server did not start")
            return self
        self.start_ours(*(["--password", password] if password else
                          ["--banlist", self.made]))
        return self

    def __exit__(self, *exc):
        try:
            super().__exit__(*exc)
        finally:
            self.remove_banlist()

    def remove_banlist(self):
        """Only the one this run made."""
        if getattr(self, "made", None):
            os.remove(self.made)
            self.made = None


def try_to_join(table, name, own="127.0.0.1", copy="client", password=None, relay=False):
    """One client's attempt: what it said, with the seconds from its start."""
    a = table.a
    link = None
    if relay:
        link = slow_link.Link(a.port + 500, a.port, 0, 0,
                              record=table.path(f"wire-{name}.tsv")).__enter__()
        os.environ["OPENBC_GAME_PORT"] = str(a.port + 500)
    try:
        began = time.time()
        game = table.start(stock_lab.client(
            a.lab, table.path(name + ".log"), a.launcher, "127.0.0.1", name, copy,
            password=password, ship=VORCHA, at="0 0 0", do="hold", team=0), own)
        game.wait(lambda f: f[2] == "state" and f[3] in ("no game", "flying"), 45)
        table.watch(20)             # a refused one takes up to 15 s to go
        said = news(game, began)
        if game.in_state("flying"):
            game.act("quit", 3)
            table.watch(3)
        game.__exit__()
        table.games.remove(game)
    finally:
        os.environ["OPENBC_GAME_PORT"] = str(a.port)
        if link:
            link.__exit__()
    table.found[name] = said
    table.watch(3)


def takeover(table, a):
    """Does a connect with another key and a wrong password cost the player who is in
    its place? The server's count of players, before and after."""
    try_to_join(table, "wrong", password="nope", relay=True)
    with open(table.path("wire-wrong.tsv"), encoding="ascii") as f:
        connect = next(bytes.fromhex(x[3]) for x in (line.rstrip("\n").split("\t") for line in f)
                       if x[1] == "C>S" and not x[3].startswith("5c"))
    said = bytearray(decrypt(connect))
    if said[2] != 3:
        raise SystemExit("the first packet was not a connect")
    said[11] ^= 1                       # [sender][count][3][len:2][number:2][ip:4][key:4]
    connect = decrypt(bytes(said), sealing=True)
    with slow_link.Link(a.port + 500, a.port, 0, 0, record=table.path("wire-in.tsv")) as link:
        os.environ["OPENBC_GAME_PORT"] = str(a.port + 500)
        try:
            game = table.start(stock_lab.client(
                a.lab, table.path("in.log"), a.launcher, "127.0.0.1", "in", "client",
                password=PASSWORD, ship=VORCHA, at="0 0 0", do="hold", team=0), "127.0.0.1")
        finally:
            os.environ["OPENBC_GAME_PORT"] = str(a.port)
        if not game.state("flying", 45):
            raise SystemExit("the player did not get in")
        table.watch(10)
        table.found["before"] = players(a.port)
        began = time.time()
        next(iter(link.players.values())).sendto(connect, link.server)
        table.watch(20)
        table.found["after"] = players(a.port)
        table.found["in"] = news(game, began)


def players(port):
    """What the server browser is told of who is in."""
    return [x for x in re.findall(r"\\(?:numplayers|player_\d+)\\[^\\]*",
                                  unnumbered(ask(port, "\\status\\"))[0])]


def said_address(wire):
    """The address a client states of itself, from the connect message in its packets."""
    with open(wire, encoding="ascii") as f:
        for line in f:
            _, way, _, data = line.rstrip("\n").split("\t")
            data = bytes.fromhex(data)
            if way != "C>S" or data[0] == 0x5C:
                continue
            data = decrypt(data)
            if len(data) >= 11 and data[2] == 3:    # a connect: its first four bytes
                return ".".join(map(str, data[7:11]))
    raise SystemExit(f"{wire} holds no connect message")


def scene(table, a):
    if a.scene == "takeover":
        takeover(table, a)
    elif a.scene == "password":
        table.found["browser"] = unnumbered(ask(a.port, "\\status\\"))
        try_to_join(table, "none", relay=True)
        try_to_join(table, "wrong", password="nope", relay=True)
        try_to_join(table, "right", password="sECRET", relay=True)
    else:
        try_to_join(table, "not-listed", "127.0.0.5", relay=True)
        said = said_address(table.path("wire-not-listed.tsv"))
        table.banlist("127.0.0.2\n")
        try_to_join(table, "source-listed", "127.0.0.2", "client2")
        table.banlist(said + "\n")
        try_to_join(table, "said-listed", "127.0.0.3")
        table.banlist(said.rsplit(".", 2)[0] + ".255.255\n")
        try_to_join(table, "said-pattern", "127.0.0.4", "client2", relay=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("lab")
    ap.add_argument("--launcher", required=True)
    ap.add_argument("--bin", default="build-win")
    ap.add_argument("--server", choices=("ours", "stock"), required=True)
    ap.add_argument("--scene", choices=("password", "ban", "takeover"), required=True)
    ap.add_argument("--port", type=int, default=22101)
    ap.add_argument("--lane", type=int, default=0)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    with Door(a, 3) as table:
        scene(table, a)


if __name__ == "__main__":
    main()
