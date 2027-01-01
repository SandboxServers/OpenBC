#!/usr/bin/env python3
"""Puts a built server into one archive for this machine's system, with a SHA-256 beside
it: make package.

    python3 tools/package.py [--build build] [--out build/package]

It takes the server and openbc-bot (the server's captains) from the build folder, and the
ship data, the file lists, the example settings and the licences from the source tree.
Nothing else goes in, and nothing is published."""
import argparse
import hashlib
import io
import os
import platform
import re
import subprocess
import sys
import tarfile
import time
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PROGRAMS = ("openbc-server", "openbc-bot")
FOLDERS = ("data", "manifests")             # of these, only what the server reads
READ_BY_SERVER = (".json", ".txt")
FILES = ("server.toml", "LICENSE", "LICENSE-THIRD-PARTY", "tools/rcon.py")

README = """OpenBC server {version}, commit {commit}

A multiplayer server for Star Trek: Bridge Commander 1.1. Nothing of the game is in here,
and the server does not need it installed.

Start it from this folder, so that it finds data, manifests and server.toml:

    Windows:        openbc-server.exe --console
    Linux, macOS:   ./openbc-server --console

It is ready when it says "Listening on port 22101". Windows asks the first time whether
to let it through the firewall: allow it on private networks, or nobody else can join.
Friends join from the game's multiplayer menu; from outside your home your router has to
forward UDP port 22101. Ctrl+C stops the server.

Add --no-master to stay off the public server lists, and --captains 2 for two computer
captains. Settings are in server.toml.

Remote administration (to message or throw out players from a script): take the # off
[rcon], port and secret_file in server.toml, put a secret of 16 to 256 characters in
the file rcon.secret (on Linux and macOS: chmod 600 rcon.secret) and start the server. It
keeps that window for itself, so open a second terminal in this folder; there, with Python 3:

    python3 tools/rcon.py --port 22200 --secret-file rcon.secret status     (Linux, macOS)
    python tools/rcon.py --port 22200 --secret-file rcon.secret status      (Windows)

"help" in place of "status" lists the commands.

The hosting guide, step by step: https://github.com/SandboxServers/OpenBC/tree/main/docs/host
"""


def system_of(binary):
    """("windows", "x86"), ("linux", "x86_64") and so on, of the program that was built."""
    if binary.endswith(".exe"):
        return "windows", "x86"             # MinGW 32-bit, on whatever it was built
    name = {"Darwin": "macos", "Linux": "linux"}.get(platform.system(), platform.system().lower())
    return name, platform.machine().lower() or "unknown"


def which_build(server):
    """(version, commit) as the built server says them: what is in the archive."""
    said = subprocess.run([os.path.abspath(server), "--version"], capture_output=True,
                          text=True, timeout=60, check=True).stdout
    found = re.search(r"OpenBC Server (\S+) \((.*)\)", said)
    if not found:
        raise SystemExit(f"{server} --version said no version: {said!r}")
    words = found[2].split()
    commit = words[0] if re.fullmatch(r"[0-9a-f]{6,40}\+?", words[0]) else "unknown"
    if words[-1].endswith("+") and not commit.endswith("+"):
        commit += "+"                       # after the date: built with changes of its own
    return found[1], commit


def contents(build):
    """(path in the archive, file on disk, whether it is a program), in a fixed order."""
    ending = ".exe" if os.path.isfile(os.path.join(build, PROGRAMS[0] + ".exe")) else ""
    found = [(name + ending, os.path.join(build, name + ending), True) for name in PROGRAMS]
    for name, path, _ in found:
        if not os.path.isfile(path):
            raise SystemExit(f"{path} is not built: make server bot")
    found += [(name, os.path.join(ROOT, name), False) for name in FILES]
    system, _ = system_of(found[0][0])
    ext = {"windows": "dll", "macos": "dylib"}.get(system, "so")
    for module in ("protocol", "chat"):
        path = f"modules/{module}.{ext}"
        found.append((path, os.path.join(build, path), False))
    for mode in ("deathmatch", "team-deathmatch", "faction-deathmatch"):
        path = f"modes/{mode}.toml"
        found.append((path, os.path.join(ROOT, path), False))
    for folder in FOLDERS:
        for here, folders, names in os.walk(os.path.join(ROOT, folder)):
            folders.sort()
            for name in sorted(names):
                if name.endswith(READ_BY_SERVER):
                    path = os.path.join(here, name)
                    found.append((os.path.relpath(path, ROOT).replace(os.sep, "/"), path, False))
    return found


def read(path):
    with open(path, "rb") as f:
        return f.read()


def package(build, out):
    """Writes the archive and its .sha256 into out, and returns the archive's path."""
    files = contents(build)
    version, commit = which_build(files[0][1])
    system, machine = system_of(files[0][0])
    name = f"openbc-{version}-{commit.replace('+', '-changed')}-{system}-{machine}"
    members = [(path, read(source), program) for path, source, program in files]
    members.append(("README.txt", README.format(version=version, commit=commit).encode(), False))
    members.append(("VERSION.txt", f"{version}\n{commit}\n".encode(), False))
    os.makedirs(out, exist_ok=True)
    now = int(time.time())
    if system == "windows":
        archive = os.path.join(out, name + ".zip")
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:
            for path, data, _ in members:
                z.writestr(zipfile.ZipInfo(f"{name}/{path}", time.gmtime(now)[:6]), data,
                           compress_type=zipfile.ZIP_DEFLATED)
    else:
        archive = os.path.join(out, name + ".tar.gz")
        with tarfile.open(archive, "w:gz") as t:
            for path, data, program in members:
                # Not the file's own entry: it would name the user who built this.
                entry = tarfile.TarInfo(f"{name}/{path}")
                entry.size, entry.mtime = len(data), now
                entry.mode = 0o755 if program else 0o644
                t.addfile(entry, io.BytesIO(data))
    with open(archive + ".sha256", "w", encoding="ascii", newline="\n") as f:
        f.write(f"{hashlib.sha256(read(archive)).hexdigest()}  {os.path.basename(archive)}\n")
    return archive


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", default="build")
    ap.add_argument("--out", help="default: <build>/package")
    a = ap.parse_args(argv)
    archive = package(a.build, a.out or os.path.join(a.build, "package"))
    print(f"{archive}\n{archive}.sha256")
    return 0


if __name__ == "__main__":
    sys.exit(main())
