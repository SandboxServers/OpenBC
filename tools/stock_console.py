"""What a stopped game's console says. A game in a window opens one at a script error and
waits there. Run by itself: python stock_console.py PID FILE. The program that reads leaves its
own console to do it, so it must be a process of its own."""

import ctypes
import sys
from ctypes import wintypes


class Coord(ctypes.Structure):
    _fields_ = [("x", ctypes.c_short), ("y", ctypes.c_short)]


class Info(ctypes.Structure):
    _fields_ = [("size", Coord), ("cursor", Coord), ("colours", ctypes.c_ushort),
                ("window", ctypes.c_short * 4), ("most", Coord)]


def main(pid, path):
    """The console's lines of the process of this number or of one it started."""
    import stock_crash
    k = ctypes.WinDLL("kernel32")
    k.CreateFileW.restype = wintypes.HANDLE
    rows = list(stock_crash.processes(k))
    family = [pid]
    for parent in family:
        family += [p for p, of, _ in rows if of == parent and p not in family]
    for one in reversed(family):
        k.FreeConsole()
        if not k.AttachConsole(one):
            continue
        out = wintypes.HANDLE(k.CreateFileW("CONOUT$", 0xC0000000, 3, None, 3, 0, None))
        info = Info()
        if not k.GetConsoleScreenBufferInfo(out, ctypes.byref(info)):
            continue
        line, count, text = ctypes.create_unicode_buffer(info.size.x + 1), wintypes.DWORD(), []
        for row in range(info.cursor.y + 1):
            k.ReadConsoleOutputCharacterW(out, line, info.size.x, Coord(0, row),
                                          ctypes.byref(count))
            text.append(line[:count.value].rstrip())
        with open(path, "w", encoding="utf-8") as f:
            f.write(f"process {one}\n" + "\n".join(text) + "\n")
        return 0
    with open(path, "w", encoding="utf-8") as f:
        f.write(f"no console in processes {family}\n")
    return 1


if __name__ == "__main__":
    sys.exit(main(int(sys.argv[1]), sys.argv[2]))
