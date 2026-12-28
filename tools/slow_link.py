#!/usr/bin/env python3
"""A network that is not this PC: passes packets between players and a server on this PC,
each a little late, and not all equally so.

  with slow_link.Link(LISTEN, SERVER_PORT, 2, 40): ...    between 2 and 40 ms late

Used by stock_controls.py --link and --tap. Packets can overtake each other. With
"lose", that part of all packets is lost. With "record", every packet is written down as
it came in, for tools/wire_view.py: seconds, S>C or C>S, the player's address, hex.
"""
import heapq
import random
import select
import socket
import threading
import time

import game_clock      # a recording is stamped with the games' time


class Link:
    def __init__(self, listen, server, least, most, address="127.0.0.1", seed=1,
                 lose=0.0, record=None):
        self.server, self.least, self.most = (address, server), least / 1e3, most / 1e3
        self.front = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.front.bind((address, listen))
        self.random = random.Random(seed)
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

    def later(self, sock, data, to, way, player):
        if self.lose and self.random.random() < self.lose:
            self.lost += 1
            return
        self.passed += 1
        due = time.perf_counter() + self.random.uniform(self.least, self.most)
        heapq.heappush(self.late, (due, self.passed, sock, data, to, way, player))

    def run(self):
        while self.on:
            wait = max(0, self.late[0][0] - time.perf_counter()) if self.late else 0.05
            ready = select.select([self.front, *self.owners], [], [], min(wait, 0.05))[0]
            for sock in ready:
                try:
                    data, came_from = sock.recvfrom(65535)
                except OSError:                 # the other end has gone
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
                self.note("C>S", came_from, data)
                self.later(self.players[came_from], data, self.server, "C>S", came_from)
            while self.late and self.late[0][0] <= time.perf_counter():
                _, _, sock, data, to, way, player = heapq.heappop(self.late)
                if self.delivered:
                    self.note(way, player, data, self.delivered)
                try:
                    sock.sendto(data, to)
                except OSError:
                    pass
