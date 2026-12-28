#!/usr/bin/env python3
"""A network that is not this PC: passes packets between players and a server on this PC,
each a little late, and not all equally so.

  with slow_link.Link(LISTEN, SERVER_PORT, 2, 40): ...    between 2 and 40 ms late

Used by stock_controls.py --link. Packets can overtake each other, none are lost.
"""
import heapq
import random
import select
import socket
import threading
import time


class Link:
    def __init__(self, listen, server, least, most, address="127.0.0.1", seed=1):
        self.server, self.least, self.most = (address, server), least / 1e3, most / 1e3
        self.front = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.front.bind((address, listen))
        self.random = random.Random(seed)
        self.players = {}                       # where a player is -> the socket we use for it
        self.owners = {}
        self.late = []
        self.passed = 0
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

    def later(self, sock, data, to):
        self.passed += 1
        due = time.perf_counter() + self.random.uniform(self.least, self.most)
        heapq.heappush(self.late, (due, self.passed, sock, data, to))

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
                    self.later(self.front, data, self.owners[sock])
                    continue
                if came_from not in self.players:
                    own = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                    own.bind((came_from[0], 0))     # the server tells players by address
                    self.players[came_from] = own
                    self.owners[own] = came_from
                self.later(self.players[came_from], data, self.server)
            while self.late and self.late[0][0] <= time.perf_counter():
                _, _, sock, data, to = heapq.heappop(self.late)
                try:
                    sock.sendto(data, to)
                except OSError:
                    pass
