#!/usr/bin/env python3
"""The list of a mod's scripts the server runs, made from the mod's own archive.

    known_scripts.py LIST --add "BC Remastered 1.2.3" --archive MOD.zip --game INSTALL
                     [--start Effects --start Tactical.Projectiles]
    known_scripts.py LIST --check INSTALL

A server started with --scripts runs only files that are on this list (docs/modding). It
holds checksums, never anything of the mod's. --add takes the scripts named, or all in a
folder named, and whatever they import, from the archive as it was downloaded.

Where a script comes as source too, the game runs that and writes the compiled file itself.
Then the one the game wrote in INSTALL is taken, a game folder made from this archive in
which the script has been used; the list says so. The source must be the archive's.

A compiled file is hashed with the bytes 4 to 7 as zeros: the game writes the time of the
source there, so they differ from one PC to the next, and nothing ever runs them.
"""
import argparse
import hashlib
import os
import re
import struct
import sys
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pyc15                                                    # noqa: E402

HEAD = """Scripts of the game and its mods that OpenBC's server runs. Checksums only.
Made by tools/known_scripts.py from the mods' archives; a change by hand makes it invalid.
A compiled file (.pyc) is hashed with its bytes 4 to 7 as zeros, so sha256sum gives another.
hashed\tsha256 without the time stamp
"""
IMPORT_NAME, IMPORT_FROM, WITH_ARGUMENT = 107, 108, 90
OURS = {"App", "math", "nt", "string"}      # the runner has these itself (script_files.c)


def digest(path, data):
    if path.lower().endswith(".pyc"):
        data = data[:4] + bytes(4) + data[8:]
    return hashlib.sha256(data).hexdigest()


def code_of(data):
    reader = pyc15._Reader(data)                                # pylint: disable=protected-access
    reader.at = 8
    return reader.object()


def imports(code, package):
    """The modules a piece of code can import by name, as the server looks for them."""
    raw, at, last, found = code.code, 0, "", set()
    while at < len(raw):
        if raw[at] in (IMPORT_NAME, IMPORT_FROM):
            name = code.names[raw[at + 1] | raw[at + 2] << 8]
            if raw[at] == IMPORT_NAME:
                last = whole = name
            else:
                whole = f"{last}.{name}"
            found |= {whole, f"{package}.{whole}" if package else whole}
        at += 3 if raw[at] >= WITH_ARGUMENT else 1
    for part in code.consts:
        if isinstance(part, pyc15.Code):
            found |= imports(part, package)
    return found


def in_archive(path):
    """{path below scripts: bytes} of the scripts in an archive."""
    with zipfile.ZipFile(path) as z:
        return {n[8:]: z.read(n) for n in z.namelist()
                if n.lower().startswith("scripts/") and n.lower().endswith((".py", ".pyc"))}


def used(game, path, wanted):
    """The compiled file the game itself wrote for a source of the archive's, or None."""
    source, made = (os.path.join(game, "scripts", *p.split("/")) for p in (path, path + "c"))
    if not os.path.isfile(source) or not os.path.isfile(made):
        return None
    with open(source, "rb") as f:
        if f.read() != wanted:
            sys.exit(f"{path} in {game} is not the archive's: take a game folder made from it")
    with open(made, "rb") as f:
        data = f.read()
    same = len(data) > 8 and struct.unpack("<I", data[4:8])[0] == int(os.path.getmtime(source))
    return data if same else None


def reached(files, game, start):
    """{path: (bytes, where from)} of the scripts named and all they import."""
    found, todo, seen, unused = {}, [], set(), []
    for name in start:
        inside = [p[:-4] for p in files if p.endswith(".pyc") and
                  p.startswith(name.replace(".", "/") + "/")]
        todo += [p.replace("/", ".") for p in inside] or [name]
    while todo:
        name = todo.pop()
        if name in seen or name.split(".")[0] in OURS or not re.fullmatch(
                r"[\w -]+(\.[\w -]+)*", name, re.A):
            continue
        seen.add(name)
        parts = name.split(".")
        todo += [".".join(parts[:n]) for n in range(1, len(parts))]
        base = "/".join(parts)
        for path in (base + ".py", base + "/__init__.py"):
            made, where = files.get(path + "c"), "archive"
            if path in files:
                found[path] = (files[path], "archive")
                wrote = used(game, path, files[path])
                if not wrote:
                    unused.append(path)
                    continue
                if not made or digest(path + "c", wrote) != digest(path + "c", made):
                    where = "written by the original game from the source above"
                made = wrote
            if made:
                found[path + "c"] = (made, where)
                package = path.rpartition("/")[0].replace("/", ".")
                todo += imports(code_of(made), package)
    return found, unused


def read_list(path):
    """{mod: its lines}; a list that is not there is an empty one."""
    mods, lines = {}, None
    if os.path.exists(path):
        with open(path, encoding="utf-8", newline="") as f:
            text = f.read().replace("\r\n", "\n")
        body, _, end = text.rpartition("end\t")
        if hashlib.sha256(body.encode()).hexdigest() != end.strip():
            sys.exit(f"{path} is damaged")
        for line in body.splitlines()[len(HEAD.splitlines()):]:
            if line.startswith("mod\t"):
                lines = mods.setdefault(line.split("\t")[1], [])
            lines.append(line)
    return mods


def write_list(path, mods):
    body = HEAD + "".join(line + "\n" for _, lines in sorted(mods.items()) for line in lines)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(f"{body}end\t{hashlib.sha256(body.encode()).hexdigest()}\n")


def add(a):
    files = in_archive(a.archive)
    found, unused = reached(files, a.game, a.start or ["Effects", "Tactical.Projectiles"])
    if unused:
        sys.exit("The game has not used these in " + a.game + " yet, so what it makes of them "
                 "is not known:\n  " + "\n  ".join(sorted(unused)))
    if not found:
        sys.exit("nothing found")
    with open(a.archive, "rb") as f:
        whole = hashlib.file_digest(f, "sha256").hexdigest()
    mods = read_list(a.list)
    mods[a.add] = [f"mod\t{a.add}", f"archive\t{whole}\t{os.path.basename(a.archive)}"] + [
        f"file\t{digest(p, data)}\t{len(data)}\t{p}" +
        ("" if where == "archive" else f"\nfrom\t{where}")
        for p, (data, where) in sorted(found.items())]
    write_list(a.list, mods)
    print(f"{a.add}: {len(found)} files, {sum(w != 'archive' for _, w in found.values())} of them "
          "written by the game")


def check(a):
    """Hold an installed game against the list."""
    results = {}
    for mod, lines in read_list(a.list).items():
        same, other = 0, []
        for line in lines:
            for part in line.split("\n"):
                f = part.split("\t")
                if f[0] != "file":
                    continue
                path = os.path.join(a.check, "scripts", *f[3].split("/"))
                data = b""
                if os.path.isfile(path):
                    with open(path, "rb") as h:
                        data = h.read()
                if digest(f[3], data) == f[1]:
                    same += 1
                else:
                    other.append(f[3] + (" is another" if data else " is not there"))
        results[mod] = (same, other)
    mod = max(results, key=lambda m: results[m][0], default=None)
    if not mod or not results[mod][0]:
        print("none of the known mods")
        return 1
    same, other = results[mod]
    print(f"{mod}: {same} files as known, {len(other)} not")
    print("".join(f"  {o}\n" for o in other), end="")
    return 1 if other else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("list", metavar="LIST")
    what = parser.add_mutually_exclusive_group(required=True)
    what.add_argument("--add", metavar="MOD AND VERSION")
    what.add_argument("--check", metavar="INSTALL")
    parser.add_argument("--archive")
    parser.add_argument("--game", metavar="INSTALL")
    parser.add_argument("--start", action="append", metavar="MODULE")
    a = parser.parse_args()
    if a.check:
        return check(a)
    if not a.archive or not a.game:
        parser.error("--add wants --archive and --game")
    return add(a)


if __name__ == "__main__":
    sys.exit(main())
