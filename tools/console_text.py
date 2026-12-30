#!/usr/bin/env python3
"""What stands in another program's console: a game of ours that met a script error waits
there, at a prompt, and says why nowhere else.

    python console_text.py PID

prints it, or nothing for a program without a console. Run as a program of its own: it has
to leave its own console to look into another.
"""
import ctypes
import sys
from ctypes import wintypes


class Info(ctypes.Structure):       # CONSOLE_SCREEN_BUFFER_INFO
    _fields_ = [("size", wintypes._COORD), ("cursor", wintypes._COORD),
                ("attributes", wintypes.WORD), ("window", wintypes.SMALL_RECT),
                ("largest", wintypes._COORD)]


def text(pid):
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.CreateFileW.restype = wintypes.HANDLE
    kernel.FreeConsole()
    if not kernel.AttachConsole(pid):
        return ""
    screen = kernel.CreateFileW("CONOUT$", 0xC0000000, 3, None, 3, 0, None)
    info = Info()
    if not kernel.GetConsoleScreenBufferInfo(wintypes.HANDLE(screen), ctypes.byref(info)):
        return ""
    width, lines = info.size.X, []
    row = ctypes.create_unicode_buffer(width + 1)
    read = wintypes.DWORD()
    for y in range(info.cursor.Y + 1):
        kernel.ReadConsoleOutputCharacterW(wintypes.HANDLE(screen), row, width,
                                           wintypes._COORD(0, y), ctypes.byref(read))
        lines.append(row[:read.value].rstrip())
    return "\n".join(lines).strip()


if __name__ == "__main__":
    sys.stdout.buffer.write(text(int(sys.argv[1])).encode("utf-8", "replace"))
