#!/usr/bin/env python3
"""The download of tools/package.py: what is in it, and that it runs where it is unpacked.

    python3 tests/test_package.py           what goes in and what stays out, without a build
    python3 tests/test_package.py build     also: unpacks what that build folder gives into an
                                            empty folder with a space in its name, and starts
                                            the server there with two captains
"""
import hashlib
import os
import signal
import socket
import subprocess
import sys
import tarfile
import tempfile
import time
import zipfile
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import package  # noqa: E402

BUILD = None


def names_of(archive):
    if archive.endswith(".zip"):
        with zipfile.ZipFile(archive) as z:
            return z.namelist()
    with tarfile.open(archive) as t:
        return t.getnames()


def sum_is_right(archive):
    with open(archive + ".sha256", encoding="ascii") as f:
        said, name = f.read().split()
    with open(archive, "rb") as f:
        return name == os.path.basename(archive) and said == hashlib.sha256(f.read()).hexdigest()


def only_what_belongs(tmp):
    build = os.path.join(tmp, "build")
    os.makedirs(os.path.join(build, "modules"))
    for name in ("protocol.so", "chat.so"):
        with open(os.path.join(build, "modules", name), "wb") as f:
            f.write(name.encode())
    for name in ("openbc-server", "openbc-bot", "openbc-hash", "openbc-20260101.log"):
        with open(os.path.join(build, name), "wb") as f:
            f.write(name.encode())
    with mock.patch.object(package, "which_build", return_value=("9.9.9", "abc1234")), \
            mock.patch.object(package, "system_of", return_value=("linux", "x86_64")):
        archive = package.package(build, os.path.join(tmp, "out"))
    top = os.path.basename(archive).split(".tar.gz")[0]
    assert top == "openbc-9.9.9-abc1234-linux-x86_64", top
    names = names_of(archive)
    assert all(n.startswith(top + "/") for n in names), names
    inside = {n[len(top) + 1:] for n in names}
    for wanted in ("openbc-server", "openbc-bot", "server.toml", "LICENSE",
                   "LICENSE-THIRD-PARTY", "README.txt", "VERSION.txt",
                   "manifests/vanilla-1.1.json", "data/vanilla-1.1/manifest.json", "tools/rcon.py"):
        assert wanted in inside, wanted
    assert {"modules/protocol.so", "modules/chat.so"} <= inside
    for mode in ("deathmatch", "team-deathmatch", "faction-deathmatch"):
        assert f"modes/{mode}.toml" in inside
    for n in inside:
        assert n.startswith(("data/", "manifests/", "modes/", "modules/")) or n == "tools/rcon.py" or "/" not in n, n
        assert not n.endswith((".log", ".exe")) and "openbc-hash" not in n, n
    with tarfile.open(archive) as t:
        for entry in t:
            assert not entry.uname and not entry.gname and entry.uid == 0, entry.name
            program = entry.name.rsplit("/", 1)[-1] in package.PROGRAMS
            assert entry.mode == (0o755 if program else 0o644), entry.name
    assert sum_is_right(archive)


def a_changed_build_says_so(_tmp):
    for said, commit in (("abc1234 2026-01-02", "abc1234"), ("abc1234 2026-01-02+", "abc1234+"),
                         ("abc1234+", "abc1234+"), ("by hand", "unknown")):
        done = mock.Mock(stdout=f"OpenBC Server 9.9.9 ({said})\n")
        with mock.patch.object(package.subprocess, "run", return_value=done):
            assert package.which_build("openbc-server") == ("9.9.9", commit), said


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def starts_where_it_is_unpacked(tmp):
    archive = package.package(BUILD, os.path.join(tmp, "out"))
    assert sum_is_right(archive)
    empty = os.path.join(tmp, "an empty folder")
    os.makedirs(empty)
    if archive.endswith(".zip"):
        with zipfile.ZipFile(archive) as z:
            z.extractall(empty)
    else:
        with tarfile.open(archive) as t:
            if hasattr(tarfile, "data_filter"):
                t.extractall(empty, filter="data")
            else:
                t.extractall(empty)
    (top,) = os.listdir(empty)
    home = os.path.join(empty, top)
    ending = ".exe" if os.name == "nt" else ""
    ext = "dll" if ending else ("dylib" if sys.platform == "darwin" else "so")
    with open(os.path.join(home, "server.toml"), "a", encoding="utf-8") as config:
        for module in ("protocol", "chat"):
            config.write(f"\n[[modules]]\nname='{module}'\ndll='modules/{module}.{ext}'\n")
    log = os.path.join(home, "run.log")
    # On the loopback address only, so that no firewall asks about a program in a new place.
    command = [os.path.join(home, "openbc-server" + ending), "--no-master", "--no-lan",
               "--bind", "127.0.0.1", "-p", str(free_port()), "--captains", "2",
               "--log-file", "run.log"]
    group = {"creationflags": subprocess.CREATE_NEW_PROCESS_GROUP} if os.name == "nt" else {}
    server = subprocess.Popen(command, cwd=home, stdin=subprocess.DEVNULL,
                              stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT, **group)
    said = ""
    try:
        until = time.monotonic() + 60
        while time.monotonic() < until and server.poll() is None:
            if os.path.exists(log):
                with open(log, encoding="utf-8", errors="replace") as f:
                    said = f.read()
                if said.count("ship initialized:") >= 2:
                    break
            time.sleep(0.2)
    finally:
        if server.poll() is None:
            server.send_signal(signal.CTRL_BREAK_EVENT if os.name == "nt" else signal.SIGINT)
            try:
                server.wait(timeout=30)
            except subprocess.TimeoutExpired:
                server.kill()           # its captains end with it
                server.wait()
    assert said.count("ship initialized:") >= 2, said[-3000:]
    assert "Auto-detected manifest: manifests/" in said, said[-3000:]


def main(argv):
    global BUILD
    tests = [only_what_belongs, a_changed_build_says_so]
    if argv:
        BUILD = argv[0]
        tests.append(starts_where_it_is_unpacked)
    passed = 0
    for test in tests:
        # A program still closing may hold its folder for a moment (Windows).
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
            try:
                test(tmp)
                passed += 1
            except Exception as error:     # noqa: BLE001 - every case is to be run
                print(f"FAIL {test.__name__}: {error!r}")
    print(f"{passed}/{len(tests)} passed")
    return 0 if passed == len(tests) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
