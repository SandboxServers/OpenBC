"""Puts the game's windows side by side, each with a title that says what it does.

The game opens an 800 x 600 window without a frame in the corner of the screen, every
copy on top of the one before. This only works on Windows; elsewhere it does nothing.
"""
import ctypes
import struct
import os
import sys
import time
import zlib

CLASS = "NetImmerse Application"
STYLE, VISIBLE, CAPTION, MENU, MINIMIZE = -16, 0x10000000, 0x00C00000, 0x80000, 0x20000
KEEP_ORDER, KEEP_FOCUS, FRAME, ASYNC = 0x4, 0x10, 0x20, 0x4000
BOTTOM = 1          # HWND_BOTTOM: behind every other window
SETTLE = 6.0            # seconds in which the game may still move its own window


def place(slot, size, area):
    """Where window number slot of this size goes on a screen's free area: left to
    right, then the next row. On a full screen they start again, a little lower.
    Where one row and most of a second fit, the second covers the foot of the first."""
    left, top, right, bottom = area
    across = max(1, (right - left) // size[0])
    down = max(1, (bottom - top) // size[1])
    step = size[1]
    if down == 1 and bottom - top >= 1.5 * size[1]:
        down, step = 2, bottom - top - size[1]
    again, slot = divmod(slot, across * down)
    return (left + slot % across * size[0] + again * 40,
            top + slot // across * step + again * 40)


def write_png(path, width, height, bgrx):
    """Points as Windows gives them (blue, green, red, unused) as a PNG."""
    rgb = bytearray(width * height * 3)
    rgb[0::3], rgb[1::3], rgb[2::3] = bgrx[2::4], bgrx[1::4], bgrx[0::4]
    lines = b"".join(b"\0" + bytes(rgb[y * width * 3:(y + 1) * width * 3])
                     for y in range(height))

    def part(kind, data):
        return (struct.pack(">I", len(data)) + kind + data +
                struct.pack(">I", zlib.crc32(kind + data)))
    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n" +
                  part(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
                  part(b"IDAT", zlib.compress(lines)) + part(b"IEND", b""))


class Window:
    """The window of one copy of the game, found by its program's path."""

    def __init__(self, exe, slot, title, minimize=False, behind=False):
        self.minimize = minimize        # once it has started; it plays on
        # Behind every other window, in the far corner, and the focus handed back to
        # whoever had it: for a window that has to stay up for a while.
        self.behind, self.had = behind, None
        self.exe, self.slot, self.title = os.path.normcase(os.path.abspath(exe)), slot, title
        self.handle, self.shown, self.since, self.picture = None, None, 0.0, None
        self.api = Api() if sys.platform == "win32" else None
        if behind and self.api:
            self.had = self.api.user.GetForegroundWindow()

    def close(self):
        if self.api and self.handle:
            self.api.close(self.handle)

    def put_away(self):
        """Minimize, leaving the focus alone."""
        self.minimize = self.behind = False
        if self.api and self.handle:
            self.api.user.ShowWindowAsync(self.handle, 7)

    def bring_up(self):
        """Up again where it was, behind the others, without taking the focus."""
        self.behind = True
        if self.api and self.handle:
            self.api.user.ShowWindowAsync(self.handle, 4)

    def photograph(self, path):
        """The picture inside the window as a PNG, also behind other windows; False
        where there is none to take."""
        if self.api is None or self.handle is None:
            return False
        return self.api.photograph(self.handle, path)

    def update(self, title=None):
        """Call this now and then: the window comes some time after the program."""
        self.title = title or self.title
        if self.api is None:
            return
        if self.handle is None:
            self.handle = self.api.find(self.exe)
            if self.handle is None:
                return
            self.since = time.time()
            # Taken once: measured again while the frame comes on, it would grow.
            self.picture = self.picture or self.api.picture(self.handle)
        if self.behind and self.had and \
                self.api.user.GetForegroundWindow() == self.handle:
            self.api.user.SetForegroundWindow(self.had)
        if time.time() - self.since < SETTLE:       # after that it may be dragged away
            self.api.arrange(self.handle, self.slot, self.picture, self.behind)
        elif self.minimize:                         # once: it may be brought back up
            self.minimize = False
            self.api.user.ShowWindowAsync(self.handle, 7)       # and leave the focus alone
        if self.shown != self.title and self.api.name(self.handle, self.title):
            self.shown = self.title


class Api:
    def close(self, handle):
        """As a player who clicks the cross."""
        self.user.PostMessageW(handle, 0x10, 0, 0)

    def __init__(self):
        from ctypes import wintypes as w
        self.w, self.user, self.kernel = w, ctypes.WinDLL("user32"), ctypes.WinDLL("kernel32")
        u, k = self.user, self.kernel
        self.visit = ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
        u.EnumWindows.argtypes = [self.visit, w.LPARAM]
        u.GetWindowThreadProcessId.argtypes = [w.HWND, ctypes.POINTER(w.DWORD)]
        u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
        u.GetClassNameW.argtypes = [w.HWND, w.LPWSTR, ctypes.c_int]
        u.IsWindowVisible.argtypes = [w.HWND]
        u.GetWindowRect.argtypes = u.GetClientRect.argtypes = [w.HWND, ctypes.POINTER(w.RECT)]
        u.GetWindowLongW.argtypes = [w.HWND, ctypes.c_int]
        u.SetWindowLongW.argtypes = [w.HWND, ctypes.c_int, ctypes.c_long]
        u.SetWindowPos.argtypes = [w.HWND, w.HWND] + [ctypes.c_int] * 4 + [w.UINT]
        u.SystemParametersInfoW.argtypes = [w.UINT, w.UINT, ctypes.c_void_p, w.UINT]
        u.SendMessageTimeoutW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPCWSTR, w.UINT,
                                          w.UINT, ctypes.c_void_p]
        k.OpenProcess.argtypes, k.OpenProcess.restype = [w.DWORD, w.BOOL, w.DWORD], w.HANDLE
        k.QueryFullProcessImageNameW.argtypes = [w.HANDLE, w.DWORD, w.LPWSTR,
                                                 ctypes.POINTER(w.DWORD)]
        k.CloseHandle.argtypes = [w.HANDLE]

    def program(self, handle):
        pid = self.w.DWORD()
        self.user.GetWindowThreadProcessId(handle, ctypes.byref(pid))
        process = self.kernel.OpenProcess(0x1000, False, pid.value)
        if not process:
            return ""
        text, size = ctypes.create_unicode_buffer(1024), self.w.DWORD(1024)
        self.kernel.QueryFullProcessImageNameW(process, 0, text, ctypes.byref(size))
        self.kernel.CloseHandle(process)
        return os.path.normcase(text.value)

    def find(self, exe):
        found = []

        def look(handle, _):
            name = ctypes.create_unicode_buffer(64)
            self.user.GetClassNameW(handle, name, 64)
            if name.value == CLASS and self.user.IsWindowVisible(handle) and \
                    self.program(handle) == exe:
                found.append(handle)
            return True
        self.user.EnumWindows(self.visit(look), 0)
        return found[0] if found else None

    def photograph(self, handle, path):
        w, u, g = self.w, self.user, ctypes.WinDLL("gdi32")
        u.GetDC.restype = g.CreateCompatibleDC.restype = w.HDC
        u.GetDC.argtypes, g.CreateCompatibleDC.argtypes = [w.HWND], [w.HDC]
        u.ReleaseDC.argtypes = [w.HWND, w.HDC]
        g.CreateCompatibleBitmap.argtypes = [w.HDC, ctypes.c_int, ctypes.c_int]
        g.CreateCompatibleBitmap.restype = w.HBITMAP
        g.SelectObject.argtypes, g.SelectObject.restype = [w.HDC, w.HGDIOBJ], w.HGDIOBJ
        g.DeleteObject.argtypes, g.DeleteDC.argtypes = [w.HGDIOBJ], [w.HDC]
        g.GetDIBits.argtypes = [w.HDC, w.HBITMAP, w.UINT, w.UINT, ctypes.c_void_p,
                                ctypes.c_void_p, w.UINT]
        u.PrintWindow.argtypes = [w.HWND, w.HDC, w.UINT]
        width, height = self.picture(handle)
        if width < 100 or height < 100:     # minimized
            return False
        screen = u.GetDC(None)
        memory = g.CreateCompatibleDC(screen)
        bitmap = g.CreateCompatibleBitmap(screen, width, height)
        old = g.SelectObject(memory, bitmap)
        took = u.PrintWindow(handle, memory, 3)     # the inside, as composed
        g.SelectObject(memory, old)
        # a BITMAPINFOHEADER: 32 bits a point, the top line first
        header = ctypes.create_string_buffer(struct.pack(
            "<IiiHHIIiiII", 40, width, -height, 1, 32, 0, 0, 0, 0, 0, 0) + bytes(12))
        points = ctypes.create_string_buffer(width * height * 4)
        took = took and g.GetDIBits(memory, bitmap, 0, height, points, header, 0)
        g.DeleteObject(bitmap)
        g.DeleteDC(memory)
        u.ReleaseDC(None, screen)
        if took:
            write_png(path, width, height, points.raw)
        return bool(took)

    def picture(self, handle):
        inside = self.w.RECT()
        self.user.GetClientRect(handle, ctypes.byref(inside))
        return inside.right, inside.bottom

    def arrange(self, handle, slot, picture, behind=False):
        """Give it a frame around the picture, whose size stays, and its place."""
        w, u = self.w, self.user
        old = u.GetWindowLongW(handle, STYLE) & 0xFFFFFFFF
        now, area = w.RECT(), w.RECT()
        if picture[0] < 100:
            return
        style = old | CAPTION | MENU | MINIMIZE
        # As thick as the frame is now: old programs get another than Windows foretells.
        # Before it is there this is nothing, and the next call puts that right.
        u.GetWindowRect(handle, ctypes.byref(now))
        inside = self.picture(handle)
        size = (picture[0] + now.right - now.left - inside[0],
                picture[1] + now.bottom - now.top - inside[1])
        u.SystemParametersInfoW(0x30, 0, ctypes.byref(area), 0)
        x, y = place(slot, size, (area.left, area.top, area.right, area.bottom))
        if behind:          # the far corner, the screen's bottom right
            x, y = area.right - size[0] - slot % 3 * 40, area.bottom - size[1] - slot % 3 * 40
        if not behind and style == old and (now.left, now.top, now.right, now.bottom) == (
                x, y, x + size[0], y + size[1]):
            return
        if style != old:
            u.SetWindowLongW(handle, STYLE, ctypes.c_long(style).value)
        u.SetWindowPos(handle, BOTTOM if behind else None, x, y, *size,
                       (0 if behind else KEEP_ORDER) | KEEP_FOCUS | FRAME | ASYNC)

    def name(self, handle, title):
        """Without waiting for a game that is busy; then it is tried again."""
        return bool(self.user.SendMessageTimeoutW(handle, 0x0C, 0, title, 2, 200, None))
