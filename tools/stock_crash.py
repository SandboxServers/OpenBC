#!/usr/bin/env python3
"""The stack of a lab game at the moment it faults (Windows).

    stock_crash.watch(process_number, exe_name, folder, label)

The game's own crash report walks no stack. This follows the program as its debugger,
and at each access violation writes into the folder crash_stack_LABEL.txt the registers,
the words on the stack that lie in the program itself, and 1024 raw bytes from the stack
pointer on. The fault then goes on to the program as it would have. Nothing in it is
changed, and it runs on if the watcher ends. The game is a 32-bit program.
"""
import ctypes
import os
import struct
import sys
import threading
import time

import stock_hang

ENDS = "the program ends by this fault"    # no handler of its own took it
VIOLATION, BREAKPOINTS = 0xC0000005, (0x80000003, 0x4000001F)
CONTINUE, NOT_HANDLED = 0x00010002, 0x80010001


def processes(k):
    from ctypes import wintypes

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


def written(k, tid, process, base, path):
    """The registers and the stack of the thread that faulted, added to the file."""
    from ctypes import wintypes
    thread = wintypes.HANDLE(k.OpenThread(0x0048, False, tid))         # get, query
    raw = ctypes.create_string_buffer(716)                             # WOW64_CONTEXT
    struct.pack_into("<I", raw, 0, 0x10007)                            # control, integer
    got = thread and k.Wow64GetThreadContext(thread, raw)
    if thread:
        k.CloseHandle(thread)
    if not got:
        return
    names = ("edi", "esi", "ebx", "edx", "ecx", "eax", "ebp", "eip")
    registers = dict(zip(names, struct.unpack_from("<8I", raw, 0x9C)))
    registers["esp"] = struct.unpack_from("<I", raw, 0xC4)[0]
    stack, read = b"", ctypes.c_size_t()
    for size in (1024, 512, 256):
        data = ctypes.create_string_buffer(size)
        if k.ReadProcessMemory(process, ctypes.c_void_p(registers["esp"]), data,
                               ctypes.c_size_t(size), ctypes.byref(read)):
            stack = data.raw[:read.value]
            break
    with open(path, "a", encoding="utf-8") as out:
        out.write(f"fault at {time.time():.3f}, program at {base:08x}, thread {tid}\n")
        out.write(" ".join(f"{n}={v:08x}" for n, v in registers.items()) + "\n")
        words = struct.unpack(f"<{len(stack) // 4}I", stack[:len(stack) // 4 * 4])
        out.write("in the program: " + " ".join(
            f"esp+{4 * i:x}={w:08x}" for i, w in enumerate(words)
            if base <= w < base + 0x800000) + "\n")
        for at in range(0, len(stack), 32):
            out.write(f"esp+{at:03x}: {stack[at:at + 32].hex(' ', 4)}\n")
        out.write("\n")


def follow(started, name, path, patience=120.0, most=20):
    """Wait for the program `started` started, or is, and follow it until it ends."""
    from ctypes import wintypes
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.OpenThread.restype = k.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
    k.CloseHandle.argtypes = [wintypes.HANDLE]
    until = time.monotonic() + patience
    pid = None
    while pid is None and time.monotonic() < until:
        found = stock_hang.started_by(list(processes(k)), started, name)
        pid = found[-1] if found else None
        if pid is None:
            time.sleep(0.5)
    if pid is None or not k.DebugActiveProcess(pid):
        return
    k.DebugSetProcessKillOnExit(False)
    wide = ctypes.sizeof(ctypes.c_void_p) == 8
    body = 16 if wide else 12                       # where the event's own part begins
    event = ctypes.create_string_buffer(256)
    process, base, seen = None, 0, 0
    while True:
        if not k.WaitForDebugEvent(event, 1000):
            continue
        code, who, tid = struct.unpack_from("<III", event, 0)
        answer = CONTINUE
        if code == 3:                               # the program: file, process, thread, base
            file, process_, _, base_ = struct.unpack_from("<4Q" if wide else "<4I", event, body)
            process, base = wintypes.HANDLE(process_), base_
            if file:
                k.CloseHandle(wintypes.HANDLE(file))
        elif code == 6:                             # a module loaded
            file = struct.unpack_from("<Q" if wide else "<I", event, body)[0]
            if file:
                k.CloseHandle(wintypes.HANDLE(file))
        elif code == 1:                             # an exception
            what = struct.unpack_from("<I", event, body)[0]
            if what not in BREAKPOINTS:
                answer = NOT_HANDLED
                first = struct.unpack_from("<I", event, body + (152 if wide else 80))[0]
                if what == VIOLATION and first and process and seen < most:
                    seen += 1
                    try:
                        written(k, tid, process, base, path)
                    except OSError:
                        pass
                elif what == VIOLATION and not first:
                    with open(path, "a", encoding="utf-8") as out:
                        out.write(ENDS + "\n")
        k.ContinueDebugEvent(who, tid, answer)
        if code == 5:                               # it ended
            return


def fell(folder, label):
    """Did the watched game end by a fault? Under a debugger it writes no report."""
    path = os.path.join(folder, f"crash_stack_{label}.txt")
    if not os.path.exists(path):
        return False
    with open(path, encoding="utf-8") as f:
        return ENDS in f.read()


def watch(started, name, folder, label):
    """Follow it from a thread of its own, which is the debugger from first to last."""
    if sys.platform != "win32":
        return None
    path = os.path.join(folder, f"crash_stack_{label}.txt")
    thread = threading.Thread(target=follow, args=(started, name, path), daemon=True)
    thread.start()
    return thread


if __name__ == "__main__":                          # a program's number and a file: try it
    follow(int(sys.argv[1]), sys.argv[2], sys.argv[3])
