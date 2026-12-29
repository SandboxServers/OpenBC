#!/usr/bin/env python3
"""Our server and a master server that comes late: what it sends, and whether it goes on
serving. Linux, and only where nothing but loopback exists:

    unshare -rn bash -c "ip link set lo up; python3 tools/host_master.py SERVER_BINARY"

The master is away for --away seconds, then answers every heartbeat with the question a
333networks master asks. The server is then ended as an operator ends it, started again,
and ended without warning. Prints JSON: every datagram the master got, with its time, and
whether the browser was answered meanwhile.
"""

import argparse
import json
import os
import signal
import socket
import subprocess
import sys
import time

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
MASTER, GAME = ("127.0.0.1", 27900), 22655
# The browser asks from an address of its own: our server takes anything that comes from
# a master's address for the master.
BROWSER = "127.0.0.9"


def isolated(names):
    """Whether these network interfaces lead nowhere."""
    return set(names) <= {"lo"}


def start(binary):
    return subprocess.Popen(
        [os.path.abspath(binary), "-p", str(GAME), "--master", "%s:%d" % MASTER,
         "--data", os.path.join(ROOT, "data", "vanilla-1.1"),
         "--manifest", os.path.join(ROOT, "manifests", "vanilla-1.1.json")],
        cwd=ROOT, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL)


def answered():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind((BROWSER, 0))
        s.settimeout(1.0)
        s.sendto(b"\\status\\", ("127.0.0.1", GAME))
        try:
            return b"hostname" in s.recv(4096)
        except OSError:
            return False


def watch(master, seconds, began, heard, serving):
    """Listen (as the master, if there is one) and keep asking the server."""
    end = time.time() + seconds
    asked = 0.0
    while time.time() < end:
        if time.time() - asked > 5:
            serving.append(answered())
            asked = time.time()
        if master is None:
            time.sleep(0.2)
            continue
        try:
            data, sender = master.recvfrom(4096)
        except socket.timeout:
            continue
        heard.append([round(time.time() - began, 1), data.decode("latin-1")])
        if b"heartbeat" in data:
            master.sendto(b"\\basic\\\\secure\\ABCDEF", sender)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("binary")
    ap.add_argument("--away", type=float, default=100)
    ap.add_argument("--there", type=float, default=620)
    a = ap.parse_args()
    if not isolated(name for _, name in socket.if_nameindex()):
        raise SystemExit("not run: this machine has a network that leads somewhere")
    began, heard, serving = time.time(), [], []
    server = start(a.binary)
    try:
        time.sleep(1)
        watch(None, a.away, began, heard, serving)
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as master:
            master.bind(MASTER)
            master.settimeout(0.2)
            back = round(time.time() - began, 1)
            watch(master, a.there, began, heard, serving)
            ended = round(time.time() - began, 1)
            server.send_signal(signal.SIGTERM)
            watch(master, 5, began, heard, [])
            code = server.wait(10)
            again = round(time.time() - began, 1)
            server = start(a.binary)
            watch(master, 10, began, heard, [])
            killed = round(time.time() - began, 1)
            server.kill()
            server.wait()
            watch(master, 40, began, heard, [])
    finally:
        if server.poll() is None:
            server.kill()
    print(json.dumps({"master there at": back, "ended by the operator at": ended,
                      "exit code": code, "started again at": again, "killed at": killed,
                      "browser answered": "%d of %d" % (sum(serving), len(serving)),
                      "heard": heard}, indent=1))


if __name__ == "__main__":
    sys.exit(main())
