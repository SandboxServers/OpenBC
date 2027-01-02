#!/usr/bin/env python3
"""Where a lab game that has stopped is standing (Windows).

    stock_hang.report(exe, folder)

Finds the running program at that path and writes into the folder hang.txt, for each
of its threads where it executes, five times half a second apart, and which addresses
on its stack lie in a module, each as module+offset; what its message boxes say; and
hang.dmp, a minidump (hang-2.dmp and on for a further game; behind a "Runtime Error" box
with all the program's memory). The
game is a 32-bit program. Nothing is changed in it: a thread is held only while read.
"""
import ctypes
import os
import struct
import subprocess
import sys
import time


def console(pid):
    """What stands in the console window of that program, "" if it has none. Run in a
    program of its own: it leaves its own console for the other's."""
    out = subprocess.run([sys.executable, "-I", os.path.abspath(__file__), str(pid)],
                         capture_output=True, timeout=30, creationflags=0x08000000,
                         check=False)
    return out.stdout.decode("utf-8", "replace")


def read_console(pid):
    from ctypes import wintypes
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.CreateFileW.restype = wintypes.HANDLE

    class Coord(ctypes.Structure):
        _fields_ = [("x", ctypes.c_short), ("y", ctypes.c_short)]

    class Info(ctypes.Structure):
        _fields_ = [("size", Coord), ("cursor", Coord), ("attributes", wintypes.WORD),
                    ("window", ctypes.c_short * 4), ("largest", Coord)]

    k.FreeConsole()
    if not k.AttachConsole(pid):
        return ""
    screen = wintypes.HANDLE(k.CreateFileW("CONOUT$", 0xC0000000, 3, None, 3, 0, None))
    info, lines = Info(), []
    if k.GetConsoleScreenBufferInfo(screen, ctypes.byref(info)):
        line, got = ctypes.create_unicode_buffer(info.size.x), wintypes.DWORD()
        for y in range(max(0, info.cursor.y - 400), info.cursor.y + 1):
            if k.ReadConsoleOutputCharacterW(screen, line, info.size.x, Coord(0, y),
                                             ctypes.byref(got)):
                lines.append(line[:got.value].rstrip())
    return "\n".join(lines).strip()


def boxes(pid):
    """What the message boxes of that program say, one line each. The C runtime reports a
    fault of its own in one and waits behind it: no crash report and no console text."""
    from ctypes import wintypes
    u = ctypes.WinDLL("user32", use_last_error=True)
    each = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    found = []

    def text(window, call=u.GetWindowTextW):
        buffer = ctypes.create_unicode_buffer(2048)
        call(window, buffer, len(buffer))
        return " ".join(buffer.value.split())

    def top(window, _):
        owner = wintypes.DWORD()
        u.GetWindowThreadProcessId(window, ctypes.byref(owner))
        if owner.value == pid and text(window, u.GetClassNameW) == "#32770":
            parts = [text(window)]

            def child(inner, _):
                if text(inner):
                    parts.append(text(inner))
                return True
            u.EnumChildWindows(window, each(child), 0)
            found.append(" | ".join(parts))
        return True
    u.EnumWindows(each(top), 0)
    return found


def runtime_error(saying):
    """Whether one of those boxes is the C runtime's. Its title is the library's name and
    "Runtime Error!" begins the text inside, so it is looked for anywhere in the line."""
    return any("Runtime Error" in said for said in saying)


def dump_name(folder):
    """hang.dmp, and for each game looked into after it hang-2.dmp and on: none is lost."""
    name, n = "hang.dmp", 1
    while os.path.exists(os.path.join(folder, name)):
        n += 1
        name = f"hang-{n}.dmp"
    return name


def same_place(one, other):
    """Is it the same program in the same folder? A drive of a folder's own gives it a second
    path; and one file can stand in the folders of several games at once."""
    folders = [os.path.split(os.path.abspath(path)) for path in (one, other)]
    if folders[0][1].lower() != folders[1][1].lower():
        return False
    try:
        return os.path.samefile(folders[0][0], folders[1][0])
    except OSError:
        return os.path.normcase(folders[0][0]) == os.path.normcase(folders[1][0])


def started_by(rows, first, name):
    """The programs of this name that `first` started, itself or through others. rows: of every
    process its number, its parent's and its name."""
    family = {first}
    while True:
        more = {pid for pid, parent, _ in rows if parent in family} - family
        if not more:
            return sorted(pid for pid, _, called in rows
                          if pid in family and called.lower() == name.lower())
        family |= more


def report(exe, folder, started=None):
    """Say in the folder where the program at `exe` stands. Returns how many were found.
    started: the number of the process that started it. Without it the program is known by its
    path, and that can be another copy's where several folders share one file."""
    if sys.platform != "win32":
        return 0
    from ctypes import wintypes
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    ps = ctypes.WinDLL("psapi", use_last_error=True)
    dbg = ctypes.WinDLL("dbghelp", use_last_error=True)
    k.OpenProcess.restype = k.OpenThread.restype = k.CreateFileW.restype = wintypes.HANDLE
    k.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
    k.CloseHandle.argtypes = [wintypes.HANDLE]

    def processes():
        class Entry(ctypes.Structure):
            _fields_ = [("size", wintypes.DWORD), ("usage", wintypes.DWORD), ("pid", wintypes.DWORD),
                        ("heap", ctypes.c_size_t), ("module", wintypes.DWORD),
                        ("threads", wintypes.DWORD), ("parent", wintypes.DWORD),
                        ("pri", ctypes.c_long), ("flags", wintypes.DWORD),
                        ("name", ctypes.c_wchar * 260)]
        snap = wintypes.HANDLE(k.CreateToolhelp32Snapshot(2, 0))
        entry = Entry()
        entry.size = ctypes.sizeof(entry)
        more = k.Process32FirstW(snap, ctypes.byref(entry))
        while more:
            yield entry.pid, entry.parent, entry.name
            more = k.Process32NextW(snap, ctypes.byref(entry))
        k.CloseHandle(snap)

    def pids():
        if started:
            yield from started_by(list(processes()), started, os.path.basename(exe))
            return
        ids, got = (wintypes.DWORD * 4096)(), wintypes.DWORD()
        ps.EnumProcesses(ids, ctypes.sizeof(ids), ctypes.byref(got))
        for pid in ids[:got.value // 4]:
            h = k.OpenProcess(0x1000, False, pid)
            if not h:
                continue
            name, size = ctypes.create_unicode_buffer(1024), wintypes.DWORD(1024)
            if k.QueryFullProcessImageNameW(wintypes.HANDLE(h), 0, name, ctypes.byref(size)) \
                    and same_place(name.value, exe):
                yield pid
            k.CloseHandle(h)

    def modules(h):
        class Info(ctypes.Structure):
            _fields_ = [("base", ctypes.c_void_p), ("size", wintypes.DWORD),
                        ("entry", ctypes.c_void_p)]
        found, got = (ctypes.c_void_p * 1024)(), wintypes.DWORD()
        ps.EnumProcessModulesEx(h, found, ctypes.sizeof(found), ctypes.byref(got), 3)
        out = []
        for m in found[:got.value // ctypes.sizeof(ctypes.c_void_p)]:
            info, name = Info(), ctypes.create_unicode_buffer(1024)
            ps.GetModuleInformation(h, ctypes.c_void_p(m), ctypes.byref(info),
                                    ctypes.sizeof(info))
            ps.GetModuleFileNameExW(h, ctypes.c_void_p(m), name, 1024)
            out.append((info.base or 0, info.size, os.path.basename(name.value)))
        return out

    def where(mods, at):
        for base, size, name in mods:
            if base <= at < base + size:
                return f"{name}+{at - base:x}"
        return None

    def threads(pid):
        class Entry(ctypes.Structure):
            _fields_ = [(n, wintypes.DWORD) for n in
                        ("size", "usage", "tid", "pid", "pri", "delta", "flags")]
        snap = wintypes.HANDLE(k.CreateToolhelp32Snapshot(4, 0))
        entry = Entry()
        entry.size = ctypes.sizeof(entry)
        more = k.Thread32First(snap, ctypes.byref(entry))
        while more:
            if entry.pid == pid:
                yield entry.tid
            more = k.Thread32Next(snap, ctypes.byref(entry))
        k.CloseHandle(snap)

    def context(h, tid):
        """(eip, esp) of one thread, and the 16 KB of its stack from esp on."""
        t = wintypes.HANDLE(k.OpenThread(0x004A, False, tid))     # suspend, get, query
        if not t:
            return None
        if not hasattr(k, "Wow64SuspendThread"):                  # not every Windows has it
            k.CloseHandle(t)
            return None
        held = k.Wow64SuspendThread(t) != 0xFFFFFFFF
        raw = ctypes.create_string_buffer(716)                    # WOW64_CONTEXT
        struct.pack_into("<I", raw, 0, 0x10001)                   # control registers
        got = k.Wow64GetThreadContext(t, raw)
        stack, read = b"", ctypes.c_size_t()
        eip, esp = struct.unpack_from("<I", raw, 0xB8)[0], struct.unpack_from("<I", raw, 0xC4)[0]
        if got:
            for size in (16384, 4096, 1024):
                data = ctypes.create_string_buffer(size)
                if k.ReadProcessMemory(h, ctypes.c_void_p(esp), data, ctypes.c_size_t(size),
                                       ctypes.byref(read)):
                    stack = data.raw[:read.value]
                    break
        if held:
            k.ResumeThread(t)
        k.CloseHandle(t)
        return (eip, esp, stack) if got else None

    count = 0
    with open(os.path.join(folder, "hang.txt"), "a", encoding="utf-8") as out:
        for pid in pids():
            count += 1
            h = wintypes.HANDLE(k.OpenProcess(0x0450, False, pid))  # query, read, duplicate
            mods = modules(h)
            out.write(f"process {pid} {os.path.basename(exe)}, {len(mods)} modules\n")
            out.write(f"console:\n{console(pid)}\n")
            saying = boxes(pid)
            for said in saying:
                out.write(f"box: {said}\n")
            for tid in threads(pid):
                seen = []
                for _ in range(5):
                    at = context(h, tid)
                    if at:
                        seen.append(where(mods, at[0]) or f"{at[0]:08x}")
                    time.sleep(0.5)
                if not seen:
                    continue
                last = context(h, tid)
                calls = []
                for (word,) in struct.iter_unpack("<I", last[2][:len(last[2]) // 4 * 4]) \
                        if last else ():
                    name = where(mods, word)
                    if name:
                        calls.append(name)
                out.write(f"thread {tid}: {' '.join(seen)}\n  stack: {' '.join(calls[:120])}\n")
            dump = dump_name(folder)
            out.write(f"dump: {dump}\n")
            f = k.CreateFileW(os.path.join(folder, dump), 0x40000000, 0, None, 2, 0x80, None)
            # behind a runtime error all the memory: what was asked of a freed thing is there
            kind = 0x1002 if runtime_error(saying) else 0x1000
            dbg.MiniDumpWriteDump(h, pid, wintypes.HANDLE(f), kind,
                                  None, None, None)
            k.CloseHandle(wintypes.HANDLE(f))
            k.CloseHandle(h)
        out.write(f"{count} found\n")
    return count


if __name__ == "__main__":
    sys.stdout.buffer.write(read_console(int(sys.argv[1])).encode("utf-8"))
