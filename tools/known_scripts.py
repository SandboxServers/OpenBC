#!/usr/bin/env python3
"""The list of a mod's scripts the server runs, made from the mod's own archive.

    known_scripts.py LIST --add "BC Remastered 1.2.3" --archive MOD.zip --game INSTALL
                     [--start Effects --start Tactical.Projectiles]
                     [--mission Multiplayer.Episode.Mission6.Mission6]
                     [--head Multiplayer.Episode] [--below Custom/Classes]
    known_scripts.py LIST --check INSTALL

A server started with --scripts runs only files that are on this list (docs/modding). It
holds checksums, never anything of the mod's. --add takes the scripts named, or all in a
folder named, and whatever they import, from the archive as it was downloaded. A script
that makes up the names it imports, from what lies in a folder, wants that folder named too.
--mission is one whose rules the server runs from its script: it, its menus and what the
server calls beside them, without what the server gives a mission itself.
--head is a mission, or a folder of them, of which the server loads only what stands outside
any function, before the scripts of the hits: a mod may choose its ships there.
--below names a folder whose folders a script looks into by a name it makes up.
The scripts its ships fly and fight by are named in texts, so those are looked for as well,
also of the scripts below AI that --start names: a ship's own file may name what it attacks with.
Of every folder of scripts that one of them names, the list has a checksum of the names in it
(in capitals' order, small, a line each; no compiled file that has its source beside it).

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
from script_reader import Files                                 # noqa: E402

HEAD = """Scripts of the game and its mods that OpenBC's server runs. Checksums only.
Made by tools/known_scripts.py from the mods' archives; a change by hand makes it invalid.
A compiled file (.pyc) is hashed with its bytes 4 to 7 as zeros, so sha256sum gives another.
hashed\tsha256 without the time stamp
"""
IMPORT_NAME, IMPORT_FROM, WITH_ARGUMENT = 107, 108, 90
OURS = {"App", "math", "nt", "string"}      # the runner has these itself (script_files.c)
# and a mission's script is given these (MODULES in server_script_mission.c; NEEDED there too)
GIVEN = {n.lower() for n in (
    "MissionLib", "loadspacehelper", "bcdebug", "DynamicMusic", "LoadBridge", "UIHelpers", "struct",
    "Bridge.Characters", "Bridge.Characters.CommonAnimations", "Bridge.Characters.Data", "Bridge.BridgeMenus",
    "Bridge.HelmMenuHandlers", "Bridge.ScienceMenuHandlers", "Bridge.EngineerMenuHandlers",
    "Bridge.TacticalMenuHandlers", "Bridge.XOMenuHandlers", "Bridge.ScienceCharacterHandlers",
    "Bridge.EngineerCharacterHandlers", "Bridge.TacticalCharacterHandlers", "Bridge.XOCharacterHandlers",
    "Bridge.HelmCharacterHandlers",
    "Tactical.Interface.TacticalControlWindow",
    "Fixes20030217", "Bridge", "Bridge.BridgeUtils", "MainMenu", "MainMenu.mainmenu",
    "Tactical", "Tactical.Interface",
    "Tactical.Interface.ShieldPercentages", "Tactical.Interface.ShipDisplay", "AI.Compound.StarbaseAttack",
    "DedicatedServer",
    "Multiplayer.MissionMenusShared", "Multiplayer.MultiplayerMenus")}
NEEDED = ("Multiplayer.MissionShared", "Multiplayer.SpeciesToShip", "Multiplayer.Modifier")
# and beside a mission the mod's own list of its ships, a script for each (load_ship_list there)
SHIP_LIST, SHIPS = ("Foundation", "StaticDefs"), "custom/ships/"
# where the orders of a mission's ships look for a script they name in a text (FOLDERS there)
ORDERS = ("AI.Compound", "AI.PlainAI", "Conditions")


def digest(path, data):
    if path.lower().endswith(".pyc"):
        data = data[:4] + bytes(4) + data[8:]
    return hashlib.sha256(data).hexdigest()


def code_of(data):
    reader = pyc15._Reader(data)                                # pylint: disable=protected-access
    reader.at = 8
    return reader.object()


def imports(code, package, inside=True):
    """The modules a piece of code can import by name, as the server looks for them; those in
    its functions too, or only as it is loaded."""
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
    for part in code.consts if inside else ():
        if isinstance(part, pyc15.Code):
            found |= imports(part, package)
    return found


def named_orders(code):
    """The scripts in the folders of ORDERS that a function's texts name, as the server finds them
    (names_in in pyvm.c). The code of a module itself has no part in it, only what is in it."""
    found = set()
    for part in code.consts:
        if not isinstance(part, pyc15.Code):
            continue
        for word in part.consts:
            text = word.decode("latin-1") if isinstance(word, bytes) else word
            if not isinstance(text, str) or len(text) > 100:
                continue
            for folder in ORDERS:
                name = text[len(folder) + 1:] if text.startswith(folder + ".") else text
                if re.fullmatch(r"\w+", name, re.A):
                    found.add(f"{folder}.{name}")
        found |= named_orders(part)
    return found


def folders(code):
    """The folders of scripts a piece of code names, as the server finds them: a script may
    look into one and import what lies there."""
    found = set()
    for part in code.consts:
        if isinstance(part, pyc15.Code):
            found |= folders(part)
        elif isinstance(part, (bytes, str)):
            text = part.decode("latin-1") if isinstance(part, bytes) else part
            named = re.fullmatch(r"scripts[/\\]([\w -]+([/\\][\w -]+)*)[/\\]*", text, re.I | re.A)
            if named:
                found.add(named[1].replace("\\", "/").lower())
    return found


def names_digest(names):
    """One checksum of the names in a folder, as the server makes it (known_names)."""
    small = {n.lower() for n in names}
    kept = sorted((n for n in small if not (n.endswith(".pyc") and n[:-1] in small)), key=str.upper)
    return hashlib.sha256("".join(n + "\n" for n in kept).encode("latin-1")).hexdigest()


def folders_in(path):
    """{folder below scripts in small letters: the names in it} of an archive"""
    found = {}
    with zipfile.ZipFile(path) as z:
        for name in z.namelist():
            parts = name.lower().rstrip("/").split("/")
            if name.endswith("/") and parts[0] == "scripts" and len(parts) > 1:
                found.setdefault("/".join(parts[1:]), set())        # it may be empty
            for n in range(2, len(parts) if parts[0] == "scripts" else 0):
                found.setdefault("/".join(parts[1:n]), set()).add(parts[n])
    return found


def in_archive(path):
    """{path below scripts in small letters: (as it is written, bytes)} of the scripts in
    an archive. The game does not mind the case, and of two the later is unpacked last."""
    with zipfile.ZipFile(path) as z:
        return {n[8:].lower(): (n[8:], z.read(n)) for n in z.namelist()
                if n.lower().startswith("scripts/") and n.lower().endswith((".py", ".pyc"))}


def used(game, path, wanted):
    """The compiled file the game itself wrote for a source of the archive's, or None."""
    source, made = (game.path(*p.split("/")) for p in (path, path + "c"))
    if not source or not made or not os.path.isfile(source) or not os.path.isfile(made):
        return None
    with open(source, "rb") as f:
        if f.read() != wanted:
            sys.exit(f"{path} in {game.folder} is not the archive's: take a game folder made from it")
    with open(made, "rb") as f:
        data = f.read()
    same = len(data) > 8 and struct.unpack("<I", data[4:8])[0] == int(os.path.getmtime(source))
    return data if same else None


def reached(files, game, start, given=(), orders=False, inside=True):
    """{path: (bytes, where from)} of the scripts named and all they import, the folders
    they name, and the sources the game has not used yet: of those named, and of the rest.
    With orders also those that a function names in a text, for the ships of a mission;
    without inside not what a function imports."""
    found, todo, seen, unused, named = {}, [], set(), [], set()
    game = Files(os.path.join(game, "scripts"))
    for name in start:                              # a folder: its sources as well
        within = {p.rpartition(".")[0] for p in files
                  if p.startswith(name.lower().replace(".", "/") + "/")}
        todo += [p.replace("/", ".") for p in sorted(within)] or [name]
    wanted, late = {name.lower() for name in todo}, []
    while todo:
        name = todo.pop()
        if name.lower() in seen or name.lower() in given or name.split(".")[0] in OURS or not re.fullmatch(
                r"[\w -]+(\.[\w -]+)*", name, re.A):
            continue
        seen.add(name.lower())
        parts = name.split(".")
        todo += [".".join(parts[:n]) for n in range(1, len(parts))]
        base = "/".join(parts).lower()
        for path in (base + ".py", base + "/__init__.py"):
            compiled, made = files.get(path + "c", (None, None))
            where = "archive"
            if path in files:
                path, source = files[path]
                found[path] = (source, "archive")
                wrote = used(game, path, source)
                if not wrote:
                    del found[path]
                    (unused if name.lower() in wanted else late).append(path)
                    continue
                if not made or digest(path + "c", wrote) != digest(path + "c", made):
                    where = "written by the original game from the source above"
                compiled, made = compiled or path + "c", wrote
            if made:
                found[compiled] = (made, where)
                package = compiled.rpartition("/")[0].replace("/", ".")
                code = code_of(made)
                todo += imports(code, package, inside)
                if orders:
                    todo += named_orders(code)
                named |= folders(code)
    return found, named, unused, late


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
    start = a.start or ["Effects", "Tactical.Projectiles"]
    fights = [name for name in start if name.lower().startswith("ai.")]
    found, named, unused, late = reached(files, a.game, [name for name in start if name not in fights])
    if fights:
        more = reached(files, a.game, fights, GIVEN, True)
        found.update(more[0])
        named |= more[1]
        unused += [p for p in more[2] if p not in unused]
        late += [p for p in more[3] if p not in late]
    ships = [p.rpartition(".")[0].replace("/", ".") for p in sorted(files)
             if p.startswith(SHIPS) and "/" not in p[len(SHIPS):]] if "foundation.py" in files else []
    for mission in a.mission or []:
        more = reached(files, a.game, [mission, mission + "Menus", *NEEDED], GIVEN, True)
        if ships:
            own = reached(files, a.game, [*SHIP_LIST, *ships], GIVEN)
            more = tuple({**x, **y} if isinstance(x, dict) else type(x)([*x, *y]) for x, y in zip(more, own))
        found.update(more[0])
        named |= more[1]
        unused += [p for p in more[2] if p not in unused]
        late += [p for p in more[3] if p not in late]
    for head in a.head or []:
        within = head.lower().replace(".", "/") + "/"
        heads = [p.rpartition(".")[0].replace("/", ".") for p in sorted(files) if p.startswith(within)
                 and re.fullmatch(r"(\w+)/\1\.pyc?", p[len(within):])] or [head]
        more = reached(files, a.game, heads, GIVEN, inside=False)
        found.update(more[0])
        named |= more[1]
        unused += [p for p in more[2] if p not in unused]
        late += [p for p in more[3] if p not in late]
    if unused:
        sys.exit("The game has not used these in " + a.game + " yet, so what it makes of them "
                 "is not known:\n  " + "\n  ".join(sorted(unused)))
    if not found:
        sys.exit("nothing found")
    if late:
        print("Left out, as the game has not used them there; a server that needs one says so:\n  "
              + "\n  ".join(sorted(late)))
    whole = hashlib.sha256()                # in pieces: a mod is several gigabytes
    with open(a.archive, "rb") as f:
        while piece := f.read(1 << 20):
            whole.update(piece)
    mods = read_list(a.list)
    mods[a.add] = [f"mod\t{a.add}", f"archive\t{whole.hexdigest()}"] + [
        f"file\t{digest(p, data)}\t{len(data)}\t{p}" +
        ("" if where == "archive" else f"\nfrom\t{where}")
        for p, (data, where) in sorted(found.items())]
    inside = folders_in(a.archive)
    for below in a.below or []:
        under = below.lower().strip("/") + "/"
        named |= {n for n in inside if n.startswith(under)}
    mods[a.add] += [f"folder\t{names_digest(inside[n])}\t{n}" for n in sorted(named) if n in inside]
    write_list(a.list, mods)
    print(f"{a.add}: {len(found)} files, {sum(w != 'archive' for _, w in found.values())} of them "
          "written by the game")


def check(a):
    """Hold an installed game against the list."""
    results, game = {}, Files(os.path.join(a.check, "scripts"))
    for mod, lines in read_list(a.list).items():
        same, other, late = 0, [], 0
        for line in lines:
            for part in line.split("\n"):
                f = part.split("\t")
                if f[0] == "folder":
                    path = game.path(*f[2].split("/"))
                    if path and names_digest(os.listdir(path)) != f[1]:
                        other.append(f[2] + " has other files in it")
                if f[0] != "file":
                    continue
                path = game.path(*f[3].split("/"))
                data = b""
                if path and os.path.isfile(path):
                    with open(path, "rb") as h:
                        data = h.read()
                source = game.path(*f[3][:-1].split("/")) if f[3].endswith(".pyc") else None
                stamp = struct.unpack("<I", data[4:8])[0] if len(data) > 8 else None
                if digest(f[3], data) == f[1]:
                    same += 1
                elif source and stamp != int(os.path.getmtime(source)):
                    late += 1               # the game makes it when it uses the script
                else:
                    other.append(f[3] + (" is another" if data else " is not there"))
        results[mod] = (same, other, late)
    # One that is all there before one that has as many and more that are not
    mod = max(results, key=lambda m: (bool(results[m][0]) and not results[m][1], results[m][0]),
              default=None)
    if not mod or not results[mod][0]:
        print("none of the known mods")
        return 1
    same, other, late = results[mod]
    print(f"{mod}: {same} files as known, {len(other)} things not" + (
        f"; the game has not used {late} scripts yet" if late else ""))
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
    parser.add_argument("--mission", action="append", metavar="MODULE")
    parser.add_argument("--head", action="append", metavar="MODULE")
    parser.add_argument("--below", action="append", metavar="FOLDER")
    a = parser.parse_args()
    if a.check:
        return check(a)
    if not a.archive or not a.game:
        parser.error("--add wants --archive and --game")
    return add(a)


if __name__ == "__main__":
    sys.exit(main())
