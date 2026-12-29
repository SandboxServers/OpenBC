#!/usr/bin/env python3
"""Keeps a way to the telemetry store open: the store listens on its own machine's loopback
address only, and this brings it to ours through ssh, and opens it again when it breaks.

    python tools/telemetry/tunnel.py HOST [local_port [remote_port]]
    python tools/telemetry/tunnel.py --lend HOST [local_port [remote_port]]

--lend goes the other way: a machine that flies gets, at its own 127.0.0.1:remote_port,
what we have at local_port. HOST is a name ssh knows. Nothing is opened to the network:
both ends listen on 127.0.0.1 only.

pace() is a relay in front of the store's tunnel that holds what goes through under a
rate, for a line that is used for other things too: what is over it is answered with 503,
and the sender keeps that in its file (OPENBC_TELEMETRY_SPOOL). Start it with pythonw.exe on Windows to have no window."""

import http.client
import http.server
import os
import shutil
import subprocess
import sys
import threading
import time


class Budget:
    """Bytes that may pass, filled at `rate` a second, two seconds' worth at most. One
    request may take it below nothing; none passes until that is paid off."""

    def __init__(self, rate, clock=time.monotonic):
        self.rate, self.clock = rate, clock
        self.level, self.filled = 2 * rate, clock()
        self.passed = self.refused = 0
        self.lock = threading.Lock()

    def take(self, n):
        with self.lock:
            now = self.clock()
            self.level = min(2 * self.rate, self.level + (now - self.filled) * self.rate)
            self.filled = now
            if self.level <= 0:
                self.refused += n
                return False
            self.level -= n
            self.passed += n
            return True


def pace(listen, store, budget):
    """A server on 127.0.0.1:listen that hands on to 127.0.0.1:store what the budget lets
    through. serve_forever() is the caller's to call."""

    class Relay(http.server.BaseHTTPRequestHandler):
        timeout = 60

        def relay(self):
            body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
            if body and not budget.take(len(body)):
                return self.answer(503, b"")
            to = http.client.HTTPConnection("127.0.0.1", store, timeout=60)
            try:
                to.request(self.command, self.path, body or None, dict(self.headers))
                got = to.getresponse()
                # the store says in this how many rows it wrote
                return self.answer(got.status, got.read(),
                                   got.getheader("X-ClickHouse-Summary"))
            except (OSError, http.client.HTTPException):
                return self.answer(502, b"")
            finally:
                to.close()

        def answer(self, status, body, summary=None):
            self.send_response(status)
            if summary:
                self.send_header("X-ClickHouse-Summary", summary)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        do_GET = do_POST = relay

        def log_message(self, *args):
            pass

    server = http.server.ThreadingHTTPServer(("127.0.0.1", listen), Relay)
    server.daemon_threads = True
    return server


def ssh():
    """ssh, also for a 32-bit Python on Windows, which is shown another System32."""
    native = os.path.join(os.environ.get("SystemRoot", ""), "Sysnative", "OpenSSH", "ssh.exe")
    return shutil.which("ssh") or (native if os.path.exists(native) else "ssh")


def command(host, local, remote, lend=False):
    return [ssh(), "-N", "-o", "BatchMode=yes", "-o", "ExitOnForwardFailure=yes",
            "-o", "ServerAliveInterval=15", "-o", "ServerAliveCountMax=3",
            "-o", "ConnectTimeout=15",
            "-R" if lend else "-L",
            f"127.0.0.1:{remote if lend else local}:127.0.0.1:{local if lend else remote}", host]


def main(argv):
    lend = argv[:1] == ["--lend"]
    argv = argv[1:] if lend else argv
    if not argv:
        print(__doc__)
        return 2
    host = argv[0]
    local = int(argv[1]) if len(argv) > 1 else 18123
    remote = int(argv[2]) if len(argv) > 2 else 18123
    while True:
        subprocess.run(command(host, local, remote, lend), check=False, stdin=subprocess.DEVNULL,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                       creationflags=0x08000000 if os.name == "nt" else 0)
        time.sleep(5)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
