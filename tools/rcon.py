#!/usr/bin/env python3
"""Give a running OpenBC server one command (see docs/guides/remote-administration.md).

    python tools/rcon.py --port 22200 --secret-file rcon.secret status
    python tools/rcon.py --port 22200 say "Restart in five minutes"

The secret comes from --secret-file or the environment variable OPENBC_RCON_SECRET and
never goes over the line. Exit 0: done. 1: the server would not. 2: no answer.
"""
import argparse
import hashlib
import hmac
import os
import socket
import sys


def mac(secret, way, body):
    return hmac.new(secret, b"openbc-rcon/1 " + way + body, hashlib.sha256).digest()


class Rcon:
    """One connection; command() may be called more than once."""

    def __init__(self, secret, port, host="127.0.0.1", timeout=15):
        self.secret = secret
        self.sock = socket.create_connection((host, port), timeout)
        self.file = self.sock.makefile("rb")
        hello = self.file.readline(200).split()
        if len(hello) != 2 or hello[0] != b"openbc-rcon/1":
            raise OSError("no greeting (another program, or held off after a wrong secret)")
        self.nonce = bytes.fromhex(hello[1].decode("ascii"))

    def command(self, text):
        """(done, answer). OSError when there is no answer that is the server's."""
        line = text.encode("utf-8", "surrogateescape")
        if b"\n" in line or len(line) > 1024 - 66:
            raise ValueError("a command is one line of at most 958 bytes")
        self.sock.sendall(mac(self.secret, b"c", self.nonce + line).hex().encode("ascii")
                          + b" " + line + b"\n")
        head = self.file.readline(300).split()
        if len(head) != 4 or head[0] not in (b"ok", b"no"):
            raise OSError("no answer (a wrong secret is answered by nothing)")
        length = int(head[1])
        nonce = bytes.fromhex(head[3].decode("ascii"))
        if not 0 <= length <= 65536:
            raise OSError("an answer of an impossible length")
        answer = self.file.read(length)
        body = self.nonce + nonce + head[0] + b"\n" + answer
        if len(answer) != length or not hmac.compare_digest(
                mac(self.secret, b"s", body).hex().encode("ascii"), head[2]):
            raise OSError("the answer is not signed with the secret")
        self.nonce = nonce
        return head[0] == b"ok", answer.decode("latin-1")

    def close(self):
        self.file.close()
        self.sock.close()


def read_secret(path):
    if path:
        with open(path, "rb") as f:
            return f.read().rstrip(b"\r\n")
    return os.environ.get("OPENBC_RCON_SECRET", "").encode("utf-8", "surrogateescape")


def main():
    parser = argparse.ArgumentParser(description="One command for a running OpenBC server.")
    parser.add_argument("--port", type=int, required=True)
    parser.add_argument("--host", default="127.0.0.1", help="default 127.0.0.1: use ssh")
    parser.add_argument("--secret-file")
    parser.add_argument("command", nargs="+", help="help lists them")
    args = parser.parse_args()
    try:
        secret = read_secret(args.secret_file)
        if len(secret) < 16:
            parser.error("a secret of 16 bytes or more: --secret-file or OPENBC_RCON_SECRET")
        rcon = Rcon(secret, args.port, args.host)
        done, answer = rcon.command(" ".join(args.command))
        rcon.close()
    except (OSError, ValueError) as wrong:
        print("rcon: %s" % wrong, file=sys.stderr)
        return 2
    sys.stdout.write("".join(c if c == "\n" or c.isprintable() else "?" for c in answer))
    return 0 if done else 1


if __name__ == "__main__":
    sys.exit(main())
