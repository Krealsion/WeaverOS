"""Words on the clipboard, by what the system has for it."""
import base64
import os
import shutil
import subprocess
import time


class Stop(Exception):
    """Why it was not done."""


def on_the_clipboard(words):
    """These words on Windows' clipboard. Its own clip.exe keeps the mark of its input as a first letter that does not show, and a
    line with that before it is no command."""
    import ctypes
    user, kernel, p = ctypes.WinDLL("user32", use_last_error=True), ctypes.WinDLL("kernel32", use_last_error=True), ctypes.c_void_p
    user.CreateWindowExW.restype = kernel.GlobalAlloc.restype = kernel.GlobalLock.restype = user.SetClipboardData.restype = p
    user.CreateWindowExW.argtypes = [ctypes.c_uint32, ctypes.c_wchar_p, ctypes.c_wchar_p, ctypes.c_uint32, *[ctypes.c_int] * 4, p, p, p, p]
    kernel.GlobalAlloc.argtypes, user.SetClipboardData.argtypes = [ctypes.c_uint, ctypes.c_size_t], [ctypes.c_uint, p]
    kernel.GlobalLock.argtypes = kernel.GlobalUnlock.argtypes = kernel.GlobalFree.argtypes = user.OpenClipboard.argtypes = user.DestroyWindow.argtypes = [p]
    data = words.replace("\r\n", "\n").replace("\n", "\r\n").encode("utf-16-le", "replace") + b"\0\0"
    owner = user.CreateWindowExW(0, "STATIC", None, 0, 0, 0, 0, 0, p(-3), None, None, None)    # one that is only spoken to, and never seen
    try:
        for _ in range(50):   # another program may have it open just now
            if user.OpenClipboard(owner):
                break
            time.sleep(0.02)
        else:
            raise Stop("it could not be copied: another program holds the clipboard")
        try:
            held = kernel.GlobalAlloc(2, len(data))
            ctypes.memmove(kernel.GlobalLock(held), data, len(data))
            kernel.GlobalUnlock(held)
            if not user.EmptyClipboard() or not user.SetClipboardData(13, held):
                kernel.GlobalFree(held)
                raise Stop("it could not be copied: Windows says %d" % ctypes.get_last_error())
        finally:
            user.CloseClipboard()
    finally:
        user.DestroyWindow(owner)


def clipboard():
    """The program that puts words where Ctrl+V finds them, on Linux; or None."""
    for there, program in (("WAYLAND_DISPLAY", ["wl-copy"]), ("DISPLAY", ["xclip", "-selection", "clipboard"]), ("DISPLAY", ["xsel", "-ib"])):
        if os.environ.get(there) and shutil.which(program[0]):
            return program
    return None


def asking(words):
    """What asks a terminal to put these words on the clipboard. Not every one does."""
    return "\x1b]52;c;%s\x07" % base64.b64encode(words.encode("utf-8", "replace")).decode()


def copied(words):
    """Put words where Ctrl+V finds them. "" when that is done; where there is no program for it, what asks the terminal to do it."""
    if os.name == "nt":
        return on_the_clipboard(words) or ""
    program = clipboard()
    if not program:
        return asking(words)
    try:   # what it says is not read: on Linux it stays, and holds that open
        r = subprocess.run(program, input=words.encode("utf-8", "replace"), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=10)
    except (OSError, subprocess.TimeoutExpired) as e:
        raise Stop("it could not be copied: %s" % e)
    if r.returncode:
        raise Stop("it could not be copied")
    return ""
