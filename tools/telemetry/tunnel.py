#!/usr/bin/env python3
"""Keeps a way to the telemetry store open: the store listens on its own machine's loopback
address only, and this brings it to ours through ssh, and opens it again when it breaks.

    python tools/telemetry/tunnel.py HOST [local_port [remote_port]]
    python tools/telemetry/tunnel.py --lend HOST [local_port [remote_port]]

--lend goes the other way: a machine that flies gets, at its own 127.0.0.1:remote_port,
what we have at local_port. HOST is a name ssh knows. Nothing is opened to the network:
both ends listen on 127.0.0.1 only. Start it with pythonw.exe on Windows to have no window."""

import os
import shutil
import subprocess
import sys
import time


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
