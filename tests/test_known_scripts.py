#!/usr/bin/env python3
"""tools/known_scripts.py on an archive and a game folder made up here."""
import contextlib
import hashlib
import io
import os
import re
import struct
import sys
import tempfile
import zipfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import known_scripts                                            # noqa: E402
from test_pyc15 import op, pyc                                  # noqa: E402

WHEN = 1000000000


def script(*imports, when=0):
    """A compiled script that imports these and does nothing else."""
    ops = [part for i in range(len(imports)) for part in (op(107, i), op(1))]
    data = pyc(ops + [op(100, 0), op(83)], (None,), imports)
    return data[:4] + struct.pack("<I", when) + data[8:]


def naming(*texts):
    """A compiled script with a function that has these texts in it and does nothing."""
    ops = [op(100, 0), op(83)]
    inner = pyc(ops, (None, *texts), ())[8:]
    # the function's code is put in where the text stands
    mark = "the function goes here"
    whole = pyc(ops, (None, mark), ())
    return whole.replace(b"s" + struct.pack("<i", len(mark)) + mark.encode(), inner)


def write(path, data, when=WHEN):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)
    os.utime(path, (when, when))


class Place:
    """An archive, the game folder it was put in, and a list."""

    def __init__(self, folder, files):
        self.list, self.zip = (os.path.join(folder, n) for n in ("list.txt", "mod.zip"))
        self.game = os.path.join(folder, "game")
        with zipfile.ZipFile(self.zip, "w") as z:
            for path, data in files.items():
                z.writestr("scripts/" + path, data)
                self.put(path, data)

    def put(self, path, data):
        where = os.path.join(self.game, "scripts", *path.split("/"))
        if path.endswith("/"):
            os.makedirs(where)
        else:
            write(where, data)

    def run(self, *words):
        """(what it returns or says as it gives up, what it prints)"""
        said, before = io.StringIO(), sys.argv
        sys.argv = ["known_scripts.py", self.list, *words]
        try:
            with contextlib.redirect_stdout(said):
                result = known_scripts.main() or 0
        except SystemExit as e:
            result = e.code
        finally:
            sys.argv = before
        return result, said.getvalue()

    def add(self, name="Pebbles 1.0"):
        return self.run("--add", name, "--archive", self.zip, "--game", self.game,
                        "--start", "Weapons")

    def paths(self):
        with open(self.list, encoding="utf-8") as f:
            return [line.rstrip("\n").split("\t")[3] for line in f if line.startswith("file\t")]


FILES = {"Weapons/__init__.pyc": script(), "Weapons/Pebble.pyc": script("Sparks", "App"),
         "Sparks.pyc": script(), "Menu.pyc": script(), "App.pyc": script()}


def in_place(test):
    with tempfile.TemporaryDirectory() as folder:
        test(folder)


def test_a_script_and_what_it_imports_are_listed():
    def go(folder):
        place = Place(folder, FILES)
        assert place.add()[0] == 0
        assert place.paths() == ["Sparks.pyc", "Weapons/Pebble.pyc", "Weapons/__init__.pyc"]
        assert place.run("--check", place.game)[0] == 0
    in_place(go)


def test_a_changed_script_is_named_and_another_time_stamp_is_not():
    def go(folder):
        place = Place(folder, FILES)
        place.add()
        place.put("Sparks.pyc", script(when=77))
        assert place.run("--check", place.game)[0] == 0
        place.put("Sparks.pyc", script("Menu"))
        result, said = place.run("--check", place.game)
        assert result == 1 and "Sparks.pyc is another" in said, said
        os.remove(os.path.join(place.game, "scripts", "Sparks.pyc"))
        assert "Sparks.pyc is not there" in place.run("--check", place.game)[1]
    in_place(go)


def test_a_source_counts_as_the_game_compiled_it():
    def go(folder):
        place = Place(folder, {**FILES, "Sparks.py": b"pass\n"})
        result, said = place.add()                  # only imported: left out, and said
        assert result == 0 and "Left out" in said and "  Sparks.py\n" in said, (result, said)
        assert not {"Sparks.py", "Sparks.pyc"} & set(place.paths())
        place.put("Sparks.pyc", script("Menu", when=WHEN))      # now the game has used it
        assert place.add()[0] == 0
        assert {"Sparks.py", "Sparks.pyc", "Menu.pyc"} < set(place.paths())
        place.put("Sparks.pyc", script(when=5))                 # the archive's, from before
        result, said = place.run("--check", place.game)
        assert result == 0 and "has not used 1 scripts" in said, said
        with open(place.list, encoding="utf-8") as f:
            assert f.read().count("from\twritten by the original game") == 1
    in_place(go)


def test_a_source_that_is_not_the_archives_is_refused():
    def go(folder):
        place = Place(folder, {**FILES, "Sparks.py": b"pass\n"})
        place.put("Sparks.py", b"import Menu\n")
        place.put("Sparks.pyc", script("Menu", when=WHEN))
        result, _ = place.add()
        assert "Sparks.py" in str(result) and "not the archive's" in str(result), result
        assert not os.path.exists(place.list)
    in_place(go)


def test_a_weapon_that_comes_as_source_only_is_not_left_out():
    def go(folder):
        place = Place(folder, {**FILES, "Weapons/Stone.py": b"import Menu\n"})
        result, _ = place.add()
        assert "Weapons/Stone.py" in str(result) and "not used" in str(result), result
        place.put("Weapons/Stone.pyc", script("Menu", when=WHEN))
        assert place.add()[0] == 0
        assert {"Weapons/Stone.py", "Weapons/Stone.pyc", "Menu.pyc"} < set(place.paths())
    in_place(go)


def test_the_case_of_a_name_is_nothing():
    def go(folder):
        files = {("sparks.pyc" if p == "Sparks.pyc" else p.replace("Weapons/P", "weapons/p").replace("W", "w")): d
                 for p, d in FILES.items()}
        place = Place(folder, files)
        assert place.add()[0] == 0
        assert place.paths() == ["sparks.pyc", "weapons/__init__.pyc", "weapons/pebble.pyc"]
        assert place.run("--check", place.game)[0] == 0
        os.rename(os.path.join(place.game, "scripts", "sparks.pyc"),
                  os.path.join(place.game, "scripts", "SPARKS.pyc"))
        assert place.run("--check", place.game)[0] == 0
    in_place(go)


def test_the_mod_that_is_all_there_is_named():
    def go(folder):
        more = {**FILES, "Weapons/Stone.pyc": script()}
        place = Place(folder, more)
        assert place.add("Above 1.0")[0] == 0           # the same and one more
        os.remove(os.path.join(place.game, "scripts", "Weapons", "Stone.pyc"))
        assert place.run("--check", place.game)[0] == 1
        with zipfile.ZipFile(place.zip, "w") as z:
            for path, data in FILES.items():
                z.writestr("scripts/" + path, data)
        assert place.add()[0] == 0
        result, said = place.run("--check", place.game)
        assert result == 0 and said.startswith("Pebbles 1.0: "), said
    in_place(go)


def test_the_list_that_is_shipped_is_whole_and_holds_checksums_only():
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "manifests",
                        "known-scripts.txt")
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    body, _, last = text.rpartition("end\t")
    assert last == hashlib.sha256(body.encode()).hexdigest() + "\n", "changed by hand"
    mods = known_scripts.read_list(path)
    assert set(mods) == {"BC Remastered 1.2.3", "BC Remastered 1.2.3 with Orion Delta RC4.1"}
    for line in body.split("hashed\t")[1].splitlines()[1:]:
        assert re.fullmatch(r"mod\t[\w. ]+|archive\t[0-9a-f]{64}|from\t[\w ]+|"
                            r"folder\t[0-9a-f]{64}\t[\w/ -]+|file\t[0-9a-f]{64}\t\d+\t[\w./ -]+\.pyc?", line, re.A), line


def test_the_names_in_a_folder_a_script_looks_into_are_listed():
    def go(folder):
        looks = pyc([op(100, 0), op(83)], (None, b"scripts\\more/Extra/", b"scripts/../Menu"), ())
        place = Place(folder, {**FILES, "Sparks.pyc": looks, "More/Extra/15.pyc": script("Menu"),
                               "More/Extra/Deep/16.pyc": script(), "More/Other.pyc": script()})
        assert place.add()[0] == 0
        assert "More/Extra/15.pyc" not in place.paths(), place.paths()
        with open(place.list, encoding="utf-8") as f:
            assert [line.split("\t")[2] for line in f if line.startswith("folder")] == ["more/extra\n"]
        assert place.run("--check", place.game)[0] == 0
        place.put("More/Extra/99.pyc", script())
        result, said = place.run("--check", place.game)
        assert result == 1 and "more/extra has other files" in said, said
        os.remove(os.path.join(place.game, "scripts", "More", "Extra", "99.pyc"))
        place.put("More/Extra/15.py", b"")                  # compiled beside its source: another
        assert place.run("--check", place.game)[0] == 1
        # and named as well: the scripts in it, and what they import
        assert place.run("--add", "Pebbles 1.0", "--archive", place.zip, "--game", place.game,
                         "--start", "Weapons", "--start", "More.Extra")[0] == 0
        assert {"More/Extra/15.pyc", "Menu.pyc"} < set(place.paths())
    in_place(go)


def test_a_second_mod_leaves_the_first_and_a_damaged_list_is_refused():
    def go(folder):
        place = Place(folder, FILES)
        place.add()
        assert place.add("Stones 2")[0] == 0
        with open(place.list, encoding="utf-8") as f:
            text = f.read()
        assert text.count("mod\t") == 2 and len(place.paths()) == 6
        with open(place.list, "w", encoding="utf-8") as f:
            f.write(text.replace("Stones", "Sticks"))
        assert "is damaged" in str(place.run("--check", place.game)[0])
        assert "is damaged" in str(place.add("Pebbles 1.1")[0])
    in_place(go)


def test_a_mission_is_listed_without_what_the_server_gives_it():
    files = {**FILES, "Multiplayer/__init__.pyc": script(), "Multiplayer/Waves.pyc":
             script("Orders", "MissionLib", "AI.Compound.StarbaseAttack", "MainMenu.mainmenu", "Sparks"),
             "Multiplayer/WavesMenus.pyc": script("Multiplayer.MissionMenusShared"),
             "Multiplayer/Orders.pyc": naming("Circle", "Conditions.Timer", "Sparks", "no such"), "Multiplayer/MissionShared.pyc": script(),
             "Multiplayer/Modifier.pyc": script(), "Multiplayer/SpeciesToShip.pyc": script(),
             "Multiplayer/MissionMenusShared.pyc": script("Menu"), "MissionLib.pyc": script("Menu"),
             "AI/__init__.pyc": script(), "AI/Compound/__init__.pyc": script(),
             "AI/Compound/StarbaseAttack.pyc": script(), "AI/PlainAI/__init__.pyc": script(),
             "AI/PlainAI/Circle.pyc": naming("Straight"), "AI/PlainAI/Straight.pyc": script(),
             "AI/PlainAI/Unnamed.pyc": script(), "Conditions/__init__.pyc": script(),
             "Conditions/Timer.pyc": script(), "MainMenu/mainmenu.pyc": script()}

    def check(place):
        plain = place.paths() if place.add()[0] == 0 else None
        assert place.run("--add", "Pebbles 1.0", "--archive", place.zip, "--game", place.game,
                         "--start", "Weapons", "--mission", "Multiplayer.Waves")[0] == 0
        assert sorted(set(place.paths()) - set(plain)) == [
            "AI/Compound/__init__.pyc", "AI/PlainAI/Circle.pyc", "AI/PlainAI/Straight.pyc", "AI/PlainAI/__init__.pyc",
            "AI/__init__.pyc", "Conditions/Timer.pyc", "Conditions/__init__.pyc",
            "Multiplayer/MissionShared.pyc", "Multiplayer/Modifier.pyc", "Multiplayer/Orders.pyc",
            "Multiplayer/SpeciesToShip.pyc", "Multiplayer/Waves.pyc", "Multiplayer/WavesMenus.pyc",
            "Multiplayer/__init__.pyc"], place.paths()
    with tempfile.TemporaryDirectory() as folder:
        check(Place(folder, files))


def test_the_head_of_a_mission_is_listed_without_what_its_functions_want():
    """Of two missions in a folder their own files and what they import as they are loaded, and
    the folders below one whose names a script makes up."""
    inner = script("Deep")[8:]
    mark = "the function goes here"
    head = pyc([op(107, 0), op(1), op(107, 1), op(1), op(100, 0), op(83)], (None, mark), ("Ships", "MissionLib"))
    head = head.replace(b"s" + struct.pack("<i", len(mark)) + mark.encode(), inner)
    files = {"Weapons.pyc": script(), "Ships.pyc": script(), "Deep.pyc": script(), "MissionLib.pyc": script(),
             "Modes/__init__.pyc": script(), "Modes/One/__init__.pyc": script(), "Modes/One/One.pyc": head,
             "Modes/One/OneMenus.pyc": script(), "Modes/Two/__init__.pyc": script(), "Modes/Two/Two.pyc": script(),
             "Classes/New/Large/a.pyc": script(), "Classes/Old/b.pyc": script(), "Classes/None/": b""}
    with tempfile.TemporaryDirectory() as folder:
        place = Place(folder, files)
        assert place.run("--add", "Pebbles 1.0", "--archive", place.zip, "--game", place.game, "--start", "Weapons",
                         "--head", "Modes", "--below", "Classes")[0] == 0
        assert sorted(place.paths()) == ["Modes/One/One.pyc", "Modes/One/__init__.pyc", "Modes/Two/Two.pyc",
                                         "Modes/Two/__init__.pyc", "Modes/__init__.pyc", "Ships.pyc",
                                         "Weapons.pyc"], place.paths()
        with open(place.list, encoding="utf-8") as listed:
            named = [line.rstrip("\n").split("\t")[2] for line in listed if line.startswith("folder\t")]
        assert named == ["classes/new", "classes/new/large", "classes/none", "classes/old"], named


def test_what_the_server_gives_a_mission_is_the_same_here_and_there():
    where = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "server",
                         "server_script_mission.c")
    with open(where, encoding="utf-8") as f:
        text = f.read()
    rows = re.search(r"MODULES\[\] = \{(.*?)\n\};", text, re.S)[1]
    given = {n.lower() for n in re.findall(r'\{ "([\w.]+)", &', rows)}
    assert given == known_scripts.GIVEN | {"app"}, given ^ known_scripts.GIVEN
    named = re.search(r"FOLDERS\[\] = \{(.*?)\};", text, re.S)[1]
    assert tuple(re.findall(r'"([\w.]+)"', named)) == known_scripts.ORDERS
    needed = re.search(r"NEEDED\[\] = \{(.*?)\};", text, re.S)[1]
    assert tuple(re.findall(r'"([\w.]+)"', needed)) == known_scripts.NEEDED


def test_what_a_ships_own_file_names_to_attack_with_is_followed():
    """A script below AI that --start names is looked through for the orders it names in texts."""
    files = {**FILES, "AI/__init__.pyc": script(), "AI/Compound/__init__.pyc": script(),
             "AI/Compound/Throw.pyc": naming("Circle"), "AI/PlainAI/__init__.pyc": script(),
             "AI/PlainAI/Circle.pyc": script(), "AI/PlainAI/Unnamed.pyc": script(),
             "Weapons/Slow.pyc": naming("Unnamed")}
    with tempfile.TemporaryDirectory() as folder:
        place = Place(folder, files)
        assert place.run("--add", "Pebbles 1.0", "--archive", place.zip, "--game", place.game,
                         "--start", "Weapons", "--start", "AI.Compound.Throw")[0] == 0
        assert "AI/PlainAI/Circle.pyc" in place.paths() and "Weapons/Slow.pyc" in place.paths()
        assert "AI/PlainAI/Unnamed.pyc" not in place.paths(), place.paths()


def main():
    tests = [f for name, f in sorted(globals().items()) if name.startswith("test_")]
    for test in tests:
        test()
    print(f"{len(tests)}/{len(tests)} passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
