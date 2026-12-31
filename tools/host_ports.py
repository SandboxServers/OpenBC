#!/usr/bin/env python3
"""Our server's half of HOST-02, run on a build: it answers on the port it is given and on
its own (22101), not once ended, again when started at once; with the port taken it ends
with exit code 1. The original's half is tools/stock_host.py --scene ports.

    python tools/host_ports.py SERVER [--data FOLDER] [--wildcard]

On loopback only. --wildcard leaves out --bind, for a machine cut off from every network
(WSL: unshare -rn), and takes the port with a holder of every address. Exit 0 if every
line says ok."""
import argparse
import os
import socket
import subprocess
import sys
import time

OWN, OTHER = 22101, 22187


def answers(port, seconds=1.0):
    """Whether something at this port answers a server list's question."""
    end = time.time() + seconds
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.settimeout(0.2)
        while time.time() < end:
            try:
                s.sendto(b"\\status\\", ("127.0.0.1", port))
                data, _ = s.recvfrom(2048)
                if b"\\" in data:
                    return True
            except OSError:
                time.sleep(0.1)
    return False


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("server")
    ap.add_argument("--data")
    ap.add_argument("--wildcard", action="store_true")
    a = ap.parse_args()
    bad = 0

    def say(what, ok):
        nonlocal bad
        bad += not ok
        print(f"{'ok  ' if ok else 'BAD '} {what}")

    base = [os.path.abspath(a.server), "--no-master", "--no-log-file", "--no-checksum"]
    base += [] if a.wildcard else ["--bind", "127.0.0.1"]
    base += ["--data", a.data] if a.data else []

    def start(words):
        return subprocess.Popen(base + words, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                                text=True, errors="replace")

    def end(server):
        server.kill()
        server.communicate()

    for port, words, name in ((OWN, [], "its own port"), (OTHER, ["-p", str(OTHER)],
                                                          "a given port")):
        if answers(port, 0.5):
            say(f"{name} {port}: something answers there already, not tried", False)
            continue
        for turn in ("started", "started again at once"):
            server = start(words)
            try:
                say(f"{name} {port}: {turn}, answers", answers(port, 10))
            finally:
                end(server)
            say(f"{name} {port}: ended, no answer", not answers(port))
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as holder:
            holder.bind(("" if a.wildcard else "127.0.0.1", port))
            server = start(words)
            try:
                said = server.communicate(timeout=15)[0]
                say(f"{name} {port}: taken, exit code {server.returncode}, says "
                    "it cannot bind", server.returncode == 1 and "Failed to bind" in said)
            except subprocess.TimeoutExpired:
                end(server)
                say(f"{name} {port}: taken, and it runs on", False)
    print(f"{'ALL OK' if not bad else str(bad) + ' BAD'}")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
