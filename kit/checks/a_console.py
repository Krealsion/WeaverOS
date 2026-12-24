"""For programs.py: a program run in a real console of Windows', and what stands on its screen written down.

    python a_console.py <columns>x<rows> <file to write> <steps> <command...>

It is started with a console of its own (CREATE_NEW_CONSOLE), on a desktop that is not shown. The steps are
try-program's: `600` waits, `~q` waits until q stands there and nothing more comes, `=q` types, `!` writes down the cells."""
import ctypes as C
import ctypes.wintypes as W
import json
import re
import subprocess
import sys
import time

k = C.WinDLL("kernel32", use_last_error=True)


class Coord(C.Structure):
    _fields_ = [("x", C.c_short), ("y", C.c_short)]


class Box(C.Structure):
    _fields_ = [(n, C.c_short) for n in ("left", "top", "right", "bottom")]


class Info(C.Structure):
    _fields_ = [("size", Coord), ("cursor", Coord), ("attributes", W.WORD), ("window", Box), ("most", Coord)]


class CharInfo(C.Structure):
    _fields_ = [("letter", C.c_wchar), ("attributes", W.WORD)]


class Key(C.Structure):
    _fields_ = [("kind", W.WORD), ("_pad", W.WORD), ("down", W.BOOL), ("times", W.WORD), ("vk", W.WORD), ("scan", W.WORD), ("letter", C.c_wchar), ("state", W.DWORD)]


k.CreateFileW.restype = W.HANDLE
k.GetConsoleScreenBufferInfo.argtypes = [W.HANDLE, C.POINTER(Info)]
k.SetConsoleScreenBufferSize.argtypes = [W.HANDLE, Coord]
k.ReadConsoleOutputW.argtypes = [W.HANDLE, C.POINTER(CharInfo), Coord, Coord, C.POINTER(Box)]
k.WriteConsoleInputW.argtypes = [W.HANDLE, C.POINTER(Key), W.DWORD, C.POINTER(W.DWORD)]
k.CloseHandle.argtypes = [W.HANDLE]
k.SetConsoleWindowInfo.argtypes = [W.HANDLE, W.BOOL, C.POINTER(Box)]
u = C.WinDLL("user32")


def main():
    columns, rows = map(int, sys.argv[1].split("x"))
    steps, command = sys.argv[3].split(","), sys.argv[4:]
    out = k.CreateFileW("CONOUT$", 0xC0000000, 3, None, 3, 0, None)
    keys = k.CreateFileW("CONIN$", 0xC0000000, 3, None, 3, 0, None)
    window = lambda right, bottom: k.SetConsoleWindowInfo(out, True, C.byref(Box(0, 0, right, bottom)))  # noqa: E731
    began, info = time.monotonic(), Info()
    while (info.size.x, info.size.y, info.window.bottom) != (columns, rows, rows - 1) and time.monotonic() < began + 3:
        window(1, 1), k.SetConsoleScreenBufferSize(out, Coord(columns, rows)), window(columns - 1, rows - 1)
        k.GetConsoleScreenBufferInfo(out, C.byref(info))
        time.sleep(0.05)  # in its first moment a console may still give itself another size
    p, shots = subprocess.Popen(" ".join(command)), []

    def look():
        now = k.CreateFileW("CONOUT$", 0xC0000000, 3, None, 3, 0, None)  # the one shown, of maybe two
        k.GetConsoleScreenBufferInfo(now, C.byref(info))
        left, top = info.window.left, info.window.top
        cells, box = (CharInfo * (columns * rows))(), Box(left, top, left + columns - 1, top + rows - 1)
        k.ReadConsoleOutputW(now, cells, Coord(columns, rows), Coord(0, 0), C.byref(box))
        k.CloseHandle(now)
        return cells, left, top
    for step in steps:
        if step.startswith("~"):
            last, seen, end = time.monotonic(), None, time.monotonic() + 60
            while time.monotonic() < end and p.poll() is None:
                now = [(c.letter, c.attributes) for c in look()[0]] + [(info.cursor.x, info.cursor.y)]
                if now != seen:
                    last, seen = time.monotonic(), now
                elif time.monotonic() > last + 0.4 and step[1:] in "".join(c[0] for c in now[:-1]):
                    break
                time.sleep(0.02)
        elif step == "!":
            cells, left, top = look()
            shots.append({"rows": [[[c.letter if not c.attributes & 0x200 else "", c.attributes & 0xFF] for c in cells[y * columns:(y + 1) * columns]] for y in range(rows)],
                          "x": info.cursor.x - left, "y": info.cursor.y - top, "size": [info.window.right - left + 1, info.window.bottom - top + 1]})
        elif step.startswith("="):
            for c in re.sub(r"\\(r|e|x[0-9a-f]{2})", lambda m: {"r": "\r", "e": "\x1b"}.get(m[1]) or chr(int(m[1][1:], 16)), step[1:]):
                scanned = u.VkKeyScanW(C.c_wchar(c))
                vk, shift = (scanned & 0xFF, bool(scanned >> 8 & 1)) if scanned != -1 else (0, False)
                if c == "\x1b":
                    vk = 0x1B
                for down in (True, False):
                    e, n = Key(1, 0, down, 1, vk, u.MapVirtualKeyW(vk, 0), c, 0x10 if shift else 0), W.DWORD()
                    k.WriteConsoleInputW(keys, C.byref(e), 1, C.byref(n))
        elif step:
            time.sleep(int(step) / 1000)
    try:
        code = p.wait(3)
    except subprocess.TimeoutExpired:
        p.kill()
        code = None
    with open(sys.argv[2], "w", encoding="utf-8") as f:
        json.dump({"shots": shots, "code": code}, f)


if __name__ == "__main__":
    main()
