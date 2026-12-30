#!/usr/bin/env python3
"""Look inside a game of ours that hangs: where its main thread stands, several times over,
its modules, and a dump of the process with all its memory. For a program the lab started
itself, 32-bit, on Windows.

    python hang_dump.py PID FOLDER [NAME]

FOLDER gets NAME.samples.txt and NAME.dmp.gz.
"""
import ctypes
import gzip
import os
import shutil
import struct
import sys
import time
from ctypes import wintypes

CONTEXT_BYTES = 716     # a 32-bit thread's registers, as Windows lays them out
REGISTERS = (("edi", 156), ("esi", 160), ("ebx", 164), ("edx", 168), ("ecx", 172),
             ("eax", 176), ("ebp", 180), ("eip", 184), ("eflags", 192), ("esp", 196))


def library():
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    for name in ("OpenProcess", "OpenThread", "CreateToolhelp32Snapshot", "CreateFileW"):
        getattr(kernel, name).restype = wintypes.HANDLE
    kernel.ReadProcessMemory.argtypes = (wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p,
                                         ctypes.c_size_t, ctypes.c_void_p)
    kernel.CloseHandle.argtypes = (wintypes.HANDLE,)
    return kernel


def times(kernel, thread):
    """(when created, processor seconds used)."""
    t = [wintypes.FILETIME() for _ in range(4)]
    kernel.GetThreadTimes(thread, *[ctypes.byref(x) for x in t])
    n = [x.dwHighDateTime << 32 | x.dwLowDateTime for x in t]
    return n[0], (n[2] + n[3]) / 1e7


def main_thread(kernel, pid):
    """The process's oldest thread."""
    class Entry(ctypes.Structure):      # THREADENTRY32
        _fields_ = [("size", wintypes.DWORD), ("usage", wintypes.DWORD),
                    ("thread", wintypes.DWORD), ("owner", wintypes.DWORD),
                    ("priority", wintypes.LONG), ("delta", wintypes.LONG),
                    ("flags", wintypes.DWORD)]
    listed = kernel.CreateToolhelp32Snapshot(4, 0)
    entry, found = Entry(), []
    entry.size = ctypes.sizeof(Entry)
    more = kernel.Thread32First(wintypes.HANDLE(listed), ctypes.byref(entry))
    while more:
        if entry.owner == pid:
            thread = kernel.OpenThread(0x005A, False, entry.thread)  # look, hold, ask
            if thread:
                found.append((times(kernel, thread)[0], entry.thread, thread))
        more = kernel.Thread32Next(wintypes.HANDLE(listed), ctypes.byref(entry))
    kernel.CloseHandle(listed)
    found.sort()
    return (found[0][1], found[0][2], len(found)) if found else (None, None, 0)


def modules(kernel, process):
    psapi = ctypes.WinDLL("psapi", use_last_error=True)
    handles = (ctypes.c_void_p * 1024)()
    needed = wintypes.DWORD()
    out = []
    if not psapi.EnumProcessModulesEx(wintypes.HANDLE(process), handles, ctypes.sizeof(handles),
                                      ctypes.byref(needed), 1):     # the 32-bit ones
        return out
    class Info(ctypes.Structure):
        _fields_ = [("base", ctypes.c_void_p), ("size", wintypes.DWORD),
                    ("entry", ctypes.c_void_p)]
    for handle in handles[:needed.value // ctypes.sizeof(ctypes.c_void_p)]:
        name, info = ctypes.create_unicode_buffer(260), Info()
        psapi.GetModuleFileNameExW(wintypes.HANDLE(process), ctypes.c_void_p(handle), name, 260)
        psapi.GetModuleInformation(wintypes.HANDLE(process), ctypes.c_void_p(handle),
                                   ctypes.byref(info), ctypes.sizeof(info))
        out.append((info.base or 0, info.size, os.path.basename(name.value)))
    return out


def dump(pid, folder, name="hang", samples=8, apart=1.0):
    kernel = library()
    process = kernel.OpenProcess(0x1F0FFF, False, pid)
    if not process:
        return "could not open the process"
    number, thread, count = main_thread(kernel, pid)
    # a 32-bit program has no Wow64 calls, and no need of them for another like it
    wide = ctypes.sizeof(ctypes.c_void_p) == 8
    hold = kernel.Wow64SuspendThread if wide else kernel.SuspendThread
    look = kernel.Wow64GetThreadContext if wide else kernel.GetThreadContext
    with open(os.path.join(folder, name + ".samples.txt"), "w", encoding="utf-8") as out:
        out.write("process %d, %d threads, main thread %s\n" % (pid, count, number))
        for base, size, module in modules(kernel, process):
            out.write("module\t%08X\t%08X\t%s\n" % (base, size, module))
        for i in range(samples if thread else 0):
            context = ctypes.create_string_buffer(CONTEXT_BYTES)
            struct.pack_into("<I", context, 0, 0x10007)     # control, integer, segments
            hold(wintypes.HANDLE(thread))
            got = look(wintypes.HANDLE(thread), context)
            regs = {r: struct.unpack_from("<I", context, at)[0] for r, at in REGISTERS}
            stack = ctypes.create_string_buffer(4096)
            read = ctypes.c_size_t()
            # up to the end of the stack, if that is nearer than 4 KB
            for length in (4096, 4096 - (regs["esp"] & 0xFFF)):
                if kernel.ReadProcessMemory(process, regs["esp"], stack, length,
                                            ctypes.byref(read)):
                    break
            kernel.ResumeThread(wintypes.HANDLE(thread))
            out.write("sample %d\tat %.3f\tmain thread processor s %.2f\t%s\n" % (
                i, time.time(), times(kernel, thread)[1],
                " ".join("%s=%08X" % (r, regs[r]) for r, _ in REGISTERS) if got else "no context"))
            for at in range(0, read.value, 32):
                out.write("stack\t%08X\t%s\n" % (regs["esp"] + at, " ".join(
                    "%08X" % w for w in struct.unpack_from("<8I", stack, at))))
            out.flush()
            time.sleep(apart)
    raw = os.path.join(folder, name + ".dmp")
    handle = kernel.CreateFileW(raw, 0x40000000, 0, None, 2, 0x80, None)    # write, new
    helper = ctypes.WinDLL("dbghelp", use_last_error=True)
    done = helper.MiniDumpWriteDump(wintypes.HANDLE(process), pid, wintypes.HANDLE(handle),
                                    0x2 | 0x1000, None, None, None)     # all memory, threads
    kernel.CloseHandle(handle)
    kernel.CloseHandle(process)
    if not done:
        return "no dump (error %d)" % ctypes.get_last_error()
    with open(raw, "rb") as f, gzip.open(raw + ".gz", "wb", compresslevel=1) as g:
        shutil.copyfileobj(f, g, 1 << 22)
    size = os.path.getsize(raw)
    os.remove(raw)      # ours, a moment old, and whole in the .gz
    return "dumped %d MB" % (size >> 20)


if __name__ == "__main__":
    print(dump(int(sys.argv[1]), sys.argv[2], *sys.argv[3:4]))
