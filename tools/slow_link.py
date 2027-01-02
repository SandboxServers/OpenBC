#!/usr/bin/env python3
"""A network that is not this PC: passes packets between players and a server on this PC,
each a little late, and not all equally so.

  with slow_link.Link(LISTEN, SERVER_PORT, 2, 40): ...    between 2 and 40 ms late

Used by stock_controls.py --link and --tap. Packets can overtake each other. With
"lose", that part of all packets is lost; with "burst", in runs of that many on
average instead of one by one. With "dup", that part arrives twice. With "cut",
(AT, SECONDS), nothing gets through for so long, so long after the start. The same
"seed" gives the same chances again: 1, the fixed control, is one stream of them for
both directions; a pair (towards the server, towards the players) is one for each.
With "version", the players at that
address send another game version: the hash in their first checksum answer is changed.
With "record", every packet is written down as
it came in, for tools/wire_view.py: seconds, S>C or C>S, the player's address, hex.
"""
import heapq
import random
import select
import socket
import threading
import time

import game_clock      # a recording is stamped with the games' time
import wire_view       # the stream cipher


# Recorded, so that a run can be flown again: 0 is the control every run had before.
SEEDS = [1, (101, 201), (102, 202), (103, 203), (104, 204), (105, 205), (106, 206),
         (107, 207), (108, 208), (109, 209)]


def possible(lose, burst):
    """Whether so much can be lost in runs of that length: a run would have to start more
    often than there are packets between two of them."""
    return burst <= 1 or lose >= 1 or lose <= burst * (1 - lose) + 1e-9


def other_version(data):
    """A player's packet; if it holds the answer to the first file check, [0x21][round 0]
    and the hash of the game version, with that hash changed."""
    if len(data) < 2:
        return data
    plain = bytearray(wire_view.decrypt(data))
    at = plain.find(b"\x21\x00", 2)
    if at < 0 or at + 6 > len(plain):
        return data
    plain[at + 2] ^= 0x55
    return wire_view.decrypt(bytes(plain), sealing=True)


class Link:
    def __init__(self, listen, server, least, most, address="127.0.0.1", seed=1,
                 lose=0.0, record=None, dup=0.0, burst=1.0, cut=None, version=None,
                 rebind=None):
        if not possible(lose, burst):
            raise ValueError(f"{lose:.0%} lost cannot come in runs of {burst:g} packets")
        self.server, self.least, self.most = (address, server), least / 1e3, most / 1e3
        self.front = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.front.bind((address, listen))
        if isinstance(seed, int):
            one = random.Random(seed)
            self.random = {"C>S": one, "S>C": one}
        else:
            self.random = {way: random.Random(s) for way, s in zip(("C>S", "S>C"), seed)}
        self.dup, self.burst, self.cut = dup, max(1.0, burst), cut
        self.losing = {"C>S": False, "S>C": False}
        self.began = time.perf_counter()
        self.version = version
        # (address, seconds): from then on that player's packets leave from another port,
        # as when a router changes it. What is still sent to the old one is lost.
        self.rebind, self.left = rebind, set()
        self.players = {}                       # where a player is -> the socket we use for it
        self.owners = {}
        self.late = []
        self.passed = self.lost = 0
        self.lose = lose
        # line by line: a run that is cut short keeps what was seen up to then
        self.record = open(record, "w", buffering=1, encoding="ascii",
                           newline="\n") if record else None
        # and what comes out at the other end, when it does: the same lines
        self.delivered = open(record + ".delivered", "w", buffering=1, encoding="ascii",
                              newline="\n") if record else None
        self.on = True
        self.thread = threading.Thread(target=self.run, daemon=True)

    def __enter__(self):
        self.thread.start()
        return self

    def __exit__(self, *_):
        self.on = False
        self.thread.join(2)
        for s in [self.front, *self.owners]:
            s.close()
        if self.record:
            self.record.close()
            self.delivered.close()

    def note(self, way, player, data, into=None):
        into = into or self.record
        if into:
            into.write(f"{game_clock.now():.3f}\t{way}\t{player[0]}:{player[1]}\t"
                       f"{data.hex()}\n")

    def cutting(self, way=None, player=None):
        """Whether the break is on for this packet. A third part of cut names the one
        address whose packets to the server are lost, the rest going on."""
        if not self.cut or not 0 <= time.perf_counter() - self.began - self.cut[0] < self.cut[1]:
            return False
        if len(self.cut) < 3:
            return True
        return way == "C>S" and player is not None and player[0] == self.cut[2]

    def drops(self, way, player=None):
        """Whether the next packet that way is lost."""
        if self.cutting(way, player):
            return True
        if not self.lose:
            return False
        if self.lose >= 1:
            return True
        if self.burst == 1:
            return self.random[way].random() < self.lose
        # A run of losses ends with 1/burst, and starts so often that lose stays the part
        if self.losing[way]:
            self.losing[way] = self.random[way].random() >= 1 / self.burst
        else:
            start = self.lose / (self.burst * (1 - self.lose))
            self.losing[way] = self.random[way].random() < start
        return self.losing[way]

    def later(self, sock, data, to, way, player):
        if self.drops(way, player):
            self.lost += 1
            return
        twice = self.dup and self.random[way].random() < self.dup
        for _ in range(2 if twice else 1):
            self.passed += 1
            due = time.perf_counter() + self.random[way].uniform(self.least, self.most)
            heapq.heappush(self.late, (due, self.passed, sock, data, to, way, player))

    def move(self):
        """Change the port of the player named by rebind, once its time has come."""
        if not self.rebind or time.perf_counter() - self.began < self.rebind[1]:
            return                              # (address, seconds[, seconds again...])
        for player, old in list(self.players.items()):
            if player[0] == self.rebind[0]:
                own = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                own.bind((player[0], 0))
                self.left.add(old)
                self.players[player] = own
                self.owners[own] = player
                later = self.rebind[2:]
                self.rebind = (self.rebind[0], *later) if later else None

    def run(self):
        while self.on:
            self.move()
            wait = max(0, self.late[0][0] - time.perf_counter()) if self.late else 0.05
            ready = select.select([self.front, *self.owners], [], [], min(wait, 0.05))[0]
            for sock in ready:
                try:
                    data, came_from = sock.recvfrom(65535)
                except OSError:                 # the other end has gone
                    continue
                if sock in self.left:           # written down, and lost like a router would
                    self.note("S>C-old", self.owners[sock], data)
                    continue
                if sock is not self.front:
                    self.note("S>C", self.owners[sock], data)
                    self.later(self.front, data, self.owners[sock], "S>C", self.owners[sock])
                    continue
                if came_from not in self.players:
                    own = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                    own.bind((came_from[0], 0))     # the server tells players by address
                    self.players[came_from] = own
                    self.owners[own] = came_from
                if came_from[0] == self.version:
                    data = other_version(data)
                self.note("C>S", came_from, data)
                self.later(self.players[came_from], data, self.server, "C>S", came_from)
            self.deliver()

    def deliver(self):
        """Send on what is due. What is still on its way when the break is on is lost."""
        while self.late and self.late[0][0] <= time.perf_counter():
            _, _, sock, data, to, way, player = heapq.heappop(self.late)
            if self.cutting(way, player):
                self.lost += 1
                continue
            if self.delivered:
                self.note(way, player, data, self.delivered)
            try:
                sock.sendto(data, to)
            except OSError:
                pass
