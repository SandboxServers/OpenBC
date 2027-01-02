"""Our native Linux server beside stock games that run under Wine.

The games and this harness are Windows programs; on a Linux machine of the farm they run
under Wine. A build that brings the Linux server (`openbc-server`, with `openbc-bot` for
captains) and a file `data/server.native` flies that one instead of openbc-server.exe:
Wine's `start /unix` starts a shell script, which starts the server, writes its number
down, waits for it and writes down how it ended. No handle to it comes back to Windows,
so everything here goes through those files.

Only at the games' own speed: the launcher cannot set a Linux program's clock."""
import os
import re
import shlex
import subprocess
import time

NAME = "openbc-server"
MARK = os.path.join("data", "server.native")
STARTS = 20.0           # seconds for the script to write the server's number
LONGEST = 5 * 3600      # a server nobody stopped ends by itself


def wanted(bins, wine):
    """The Linux server this build asks to have flown, or None."""
    if not os.path.exists(os.path.join(bins, MARK)):
        return None
    path = os.path.abspath(os.path.join(bins, NAME))
    if not wine:
        raise SystemExit(f"{MARK} asks for the Linux server, and this is not Wine")
    if not os.path.isfile(path):
        raise SystemExit(f"{MARK} asks for the Linux server, and the build has no {NAME}")
    return path


def wine_path(path):
    """A Windows path as Linux sees it. The file itself need not be there yet."""
    import ctypes
    convert = ctypes.windll.kernel32.wine_get_unix_file_name
    convert.argtypes, convert.restype = [ctypes.c_wchar_p], ctypes.c_char_p
    found = convert(path)
    if found:
        return found.decode("utf-8")
    folder, name = os.path.split(path)
    if not name or folder == path:
        raise SystemExit(f"Wine knows no Linux path for {path}")
    return wine_path(folder).rstrip("/") + "/" + name


def wine_run(script):
    """Run a shell script as a Linux program. Does not wait for it."""
    subprocess.run(["start.exe", "/unix", "/bin/sh", script], check=True,
                   stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL, timeout=60)


def argument(text, unix):
    """An option of the server's, with a Windows path in it made a Linux one."""
    head, path = ("file:", text[5:]) if text.startswith("file:") else ("", text)
    return head + unix(path) if re.match(r"[A-Za-z]:[\\/]", path) else text


class Server:
    """Stands where a Popen of the server stands: pid, poll, wait, terminate, kill."""
    native = True

    def __init__(self, exe, options, out, folder, cwd, unix=wine_path, run=wine_run):
        self.unix, self.run, self.returncode = unix, run, None
        self.pid_file = os.path.join(folder, "server.pid")
        self.done_file = os.path.join(folder, "server.ended")
        self.asked_file = os.path.join(folder, "server.asked")
        self.folder = folder
        bot = os.path.join(os.path.dirname(exe), "openbc-bot")
        command = " ".join(shlex.quote(x) for x in
                           [unix(exe), *(argument(o, unix) for o in options)])
        script = self.script("server.sh", [
            f"cd {shlex.quote(unix(cwd))} || exit 1",
            f"chmod +x {shlex.quote(unix(exe))} {shlex.quote(unix(bot))} 2>/dev/null",
            f"{command} > {shlex.quote(unix(out))} 2>&1 &",
            "server=$!",
            f"echo $server > {shlex.quote(unix(self.pid_file))}",
            # one nobody stopped ends by itself: looked at every ten seconds
            f"( n=0; while [ $n -lt {LONGEST // 10} ] && kill -0 $server 2>/dev/null; do "
            "sleep 10; n=$((n+1)); done; kill $server 2>/dev/null ) >/dev/null 2>&1 &",
            "wait $server",
            "rc=$?",
            # bash 3.2 on macOS reports 143 when a background job gets SIGTERM; only the
            # launcher's own term/kill scripts touch server.asked before signaling.
            f"if [ -f {shlex.quote(unix(self.asked_file))} ]; then "
            "case $rc in 143|130) rc=0 ;; esac; fi",
            f"echo $rc > {shlex.quote(unix(self.done_file))}"])
        run(script)
        end = time.monotonic() + STARTS
        self.pid = self.number(self.pid_file)
        while self.pid is None:
            if time.monotonic() > end:
                raise SystemExit("the Linux server did not start")
            time.sleep(0.1)
            self.pid = self.number(self.pid_file)

    def script(self, name, lines):
        path = os.path.join(self.folder, name)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(["#!/bin/sh", *lines]) + "\n")
        return self.unix(path)

    @staticmethod
    def number(path):
        """The number a file holds, None until it is written whole."""
        try:
            with open(path, encoding="ascii") as f:
                text = f.read()
        except OSError:
            return None
        return int(text) if text.endswith("\n") and text.strip().isdigit() else None

    def poll(self):
        if self.returncode is None:
            self.returncode = self.number(self.done_file)
        return self.returncode

    def wait(self, timeout=None):
        end = None if timeout is None else time.monotonic() + timeout
        while self.poll() is None:
            if end is not None and time.monotonic() > end:
                raise subprocess.TimeoutExpired(NAME, timeout)
            time.sleep(0.1)
        return self.returncode

    def signal(self, name):
        if self.poll() is None:
            self.run(self.script(f"{name.lower()}.sh", [
                f"touch {shlex.quote(self.unix(self.asked_file))}",
                f"kill -{name} {self.pid}",
            ]))

    def terminate(self):
        self.signal("TERM")

    def kill(self):
        self.signal("KILL")

    def stop(self, seconds):
        """Ask it to stop, so that its files are complete: "asked" if it went,
        "killed" if it had to be."""
        if self.poll() is not None:
            return "asked"
        self.terminate()
        try:
            self.wait(seconds)
            return "asked"
        except subprocess.TimeoutExpired:
            self.kill()
            try:
                self.wait(20)
            except subprocess.TimeoutExpired:
                pass
            return "killed"
