"""A PNG of what one window shows, without raising it or taking the focus (Windows)."""
import ctypes
import struct
import zlib
from ctypes import wintypes as w


class Header(ctypes.Structure):     # BITMAPINFOHEADER
    _fields_ = [("size", w.DWORD), ("width", w.LONG), ("height", w.LONG), ("planes", w.WORD),
                ("bits", w.WORD), ("compression", w.DWORD), ("image", w.DWORD),
                ("x", w.LONG), ("y", w.LONG), ("used", w.DWORD), ("important", w.DWORD)]


def png(path, width, height, bgra):
    rows = bytearray()
    for y in range(height):
        line = bgra[y * width * 4:(y + 1) * width * 4]
        rgb = bytearray(width * 3)
        rgb[0::3], rgb[1::3], rgb[2::3] = line[2::4], line[1::4], line[0::4]
        rows += b"\0" + rgb

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + \
            struct.pack(">I", zlib.crc32(kind + data))

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height,
                8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(rows), 6)) + chunk(b"IEND", b""))


def take(handle, path):
    """True if the picture was written. A window that is minimized gives none."""
    user, gdi = ctypes.WinDLL("user32"), ctypes.WinDLL("gdi32")
    user.GetClientRect.argtypes = (w.HWND, ctypes.POINTER(w.RECT))
    user.GetDC.argtypes, user.GetDC.restype = (w.HWND,), w.HDC
    user.ReleaseDC.argtypes = (w.HWND, w.HDC)
    user.PrintWindow.argtypes = (w.HWND, w.HDC, w.UINT)
    gdi.CreateCompatibleDC.argtypes, gdi.CreateCompatibleDC.restype = (w.HDC,), w.HDC
    gdi.CreateCompatibleBitmap.argtypes = (w.HDC, ctypes.c_int, ctypes.c_int)
    gdi.CreateCompatibleBitmap.restype = w.HBITMAP
    gdi.SelectObject.argtypes = (w.HDC, w.HGDIOBJ)
    gdi.GetDIBits.argtypes = (w.HDC, w.HBITMAP, w.UINT, w.UINT, ctypes.c_void_p,
                              ctypes.c_void_p, w.UINT)
    gdi.DeleteObject.argtypes, gdi.DeleteDC.argtypes = (w.HGDIOBJ,), (w.HDC,)
    rect = w.RECT()
    if not user.GetClientRect(handle, ctypes.byref(rect)) or rect.right < 100:
        return False
    width, height = rect.right, rect.bottom
    window = user.GetDC(handle)
    memory = gdi.CreateCompatibleDC(window)
    bitmap = gdi.CreateCompatibleBitmap(window, width, height)
    gdi.SelectObject(memory, bitmap)
    # 1: the client area only; 2: with what the graphics card drew
    done = user.PrintWindow(handle, memory, 3)
    header = Header(ctypes.sizeof(Header), width, -height, 1, 32, 0, 0, 0, 0, 0, 0)
    pixels = ctypes.create_string_buffer(width * height * 4)
    done = done and gdi.GetDIBits(memory, bitmap, 0, height, pixels, ctypes.byref(header), 0)
    gdi.DeleteObject(bitmap)
    gdi.DeleteDC(memory)
    user.ReleaseDC(handle, window)
    if done:
        png(path, width, height, pixels.raw)
    return bool(done)
