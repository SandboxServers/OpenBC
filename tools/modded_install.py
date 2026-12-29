#!/usr/bin/env python3
"""Make a lab with a mod from a clean game and the mod's own archives.

    python -I tools/modded_install.py LAB/dedi REMASTERED.zip OUT [--orion ORION.zip]

The first argument is a lab seat's game folder that runs (not a bare install: the game
asks for its CD then). All of it is taken but what the mod replaces and what the last
game left. OUT must not exist. It becomes a lab for stock_lab.py with the folders "dedi",
"client" and "client2"; the clients share the data and sounds by hard links. Nothing of the seat is
changed.

The mods' own steps: the data, scripts and sfx of the game are replaced, not laid
over, and the program is marked large address aware. Orion goes over Remastered
without Remastered's scripts. Two things differ on purpose: masterserver.txt names
this PC (the mod's names a public master server), and UptimeFaker32.asi is set
aside, because the lab's clock helper does that job.

The archives are the mod makers' work: what is made here stays on this machine.
"""
import argparse
import hashlib
import os
import re
import shutil
import struct
import sys
import zipfile

# The archives this was written for.
REMASTERED = "bfbfa402b49f1dce51fe88aa"             # v1.2.3, the hash's beginning
ORION = "91d27748191ad559c3fdf009e83337ae71efe51b727a97d8b535883afa90bb9b"
# What the mod replaces, and what belongs to a lab seat's last game.
NOT_TAKEN = ("data", "scripts", "sfx", "pilot.cfg", "orders.cfg", "lab.lock", "stbc.rpt",
             "screen shots", "masterserver.original.txt")
KEPT_OUT = ("masterserver.txt", "options.cfg", "test mode.lnk")
SHARED = ("data", "sfx", "py")                      # never written to by the game
LARGE_ADDRESS_AWARE = 0x20


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while block := f.read(1 << 20):
            h.update(block)
    return h.hexdigest()


def large_address(exe):
    """Set the mark in the program's PE header that lets it use more than 2 GB."""
    with open(exe, "r+b") as f:
        f.seek(0x3C)
        pe = struct.unpack("<I", f.read(4))[0]
        f.seek(pe)
        if f.read(4) != b"PE\0\0":
            raise ValueError(f"{exe}: not a Windows program")
        f.seek(pe + 22)
        flags = struct.unpack("<H", f.read(2))[0]
        f.seek(pe + 22)
        f.write(struct.pack("<H", flags | LARGE_ADDRESS_AWARE))


def own_path(game):
    """options.cfg names the folder of the game it was taken from: name this one."""
    path = os.path.join(game, "options.cfg")
    with open(path, "rb") as f:
        options = f.read()
    here = b"Game Path=" + os.path.abspath(game).encode("mbcs" if os.name == "nt" else "utf-8")
    options = re.sub(rb"(?m)^Game Path=[^\r\n]*", lambda _: here, options)
    with open(path, "wb") as f:
        f.write(options)


def unpack(archive, game, skip=()):
    """Lay an archive over a game folder. A name already there keeps its spelling."""
    seen = {}

    def inside(folder, name):
        if folder not in seen:
            seen[folder] = {n.lower(): n for n in os.listdir(folder)}
        return os.path.join(folder, seen[folder].setdefault(name.lower(), name))

    count = 0
    with zipfile.ZipFile(archive) as z:
        for entry in z.infolist():
            parts = entry.filename.split("/")
            if entry.is_dir() or parts[0].lower() in skip or entry.filename.lower() in KEPT_OUT:
                continue
            if any(p in ("", ".", "..") or "\\" in p or ":" in p for p in parts):
                raise ValueError(f"{archive}: {entry.filename} points outside")
            target = game
            for part in parts[:-1]:
                target = inside(target, part)
                os.makedirs(target, exist_ok=True)
            with z.open(entry) as source, open(inside(target, parts[-1]), "wb") as f:
                shutil.copyfileobj(source, f, 1 << 20)
            count += 1
    return count


def share(dedi, client):
    for path, _, files in os.walk(dedi):
        inside = os.path.relpath(path, dedi)
        top = "" if inside == "." else inside.split(os.sep)[0].lower()
        target = os.path.normpath(os.path.join(client, inside))
        os.makedirs(target, exist_ok=True)
        for name in files:
            (os.link if top in SHARED else shutil.copy2)(os.path.join(path, name),
                                                         os.path.join(target, name))


def make(clean, remastered, out, orion=None):
    if os.path.exists(out):
        raise FileExistsError(f"{out} is there already")
    seat = os.path.normcase(os.path.join(os.path.realpath(clean), ""))
    if os.path.normcase(os.path.join(os.path.realpath(out), "")).startswith(seat):
        raise ValueError(f"{out} is inside the seat that is to be copied")
    for archive, known in ((remastered, REMASTERED), (orion, ORION)):
        if archive and not sha256(archive).startswith(known):
            raise ValueError(f"{archive}: not the archive this was written for")
    dedi = os.path.join(out, "dedi")
    os.makedirs(dedi)
    for name in os.listdir(clean):
        source = os.path.join(clean, name)
        if name.lower() not in NOT_TAKEN:
            (shutil.copytree if os.path.isdir(source) else shutil.copy2)(
                source, os.path.join(dedi, name))
    print("remastered:", unpack(remastered, dedi, ("scripts",) if orion else ()), "files")
    if orion:
        print("orion:", unpack(orion, dedi), "files")
    with open(os.path.join(dedi, "masterserver.txt"), "w", encoding="ascii") as f:
        f.write("127.0.0.1\n")
    faker = os.path.join(dedi, "UptimeFaker32.asi")
    if os.path.exists(faker):
        os.replace(faker, faker + ".off")
    large_address(os.path.join(dedi, "stbc.exe"))
    for game in ("client", "client2"):
        share(dedi, os.path.join(out, game))
    for game in ("dedi", "client", "client2"):
        own_path(os.path.join(out, game))
    print("stbc.exe", sha256(os.path.join(dedi, "stbc.exe")))


def main():
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("clean")
    p.add_argument("remastered")
    p.add_argument("out")
    p.add_argument("--orion")
    a = p.parse_args()
    make(a.clean, a.remastered, a.out, a.orion)


if __name__ == "__main__":
    sys.exit(main())
