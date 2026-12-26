"""new: a small application to begin from, in a folder of its own beside this clone (`beside` says where that is).

    python weaveros.py new <name> [--in <folder>]

It writes `<name>.cpp`, `CMakeLists.txt` and a `.gitignore`, makes an empty `assets`, and says the lines that build it and load it. A folder
that has something in it is left alone.
"""
import json
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))


def beside(repo):
    """Where the applications of whoever builds with this are: beside the clone. The source that came with the installer lies
    among WeaverOS's own files, which a newer one replaces, so there it is a folder of the person's own. It is not called
    WeaverOS alone, as a clone in that same place is."""
    installed = os.path.isfile(os.path.join(repo, "..", "..", "files.txt")) and os.path.isfile(os.path.join(repo, "..", "..", "unins000.exe"))
    return os.path.join(os.path.expanduser("~"), "weaveros-applications") if installed else os.path.abspath(os.path.join(repo, ".."))


def pages(repo):
    """Where the pages on Zengine are, which say what an application is made of: with its source, or on the web."""
    folders = [os.path.join(repo, "build", "_deps", "weaveros-zengine-src")]
    for name in ("weaveros.json", "weaveros.local.json"):
        try:
            with open(os.path.join(repo, name), encoding="utf-8") as f:
                said = json.load(f).get("zengine", {})
            folders.insert(0, os.path.join(repo, said["path"]))
        except (OSError, ValueError, KeyError, AttributeError):
            continue
    here = next((f for f in folders if os.path.isdir(os.path.join(f, "docs"))), "")
    return os.path.abspath(os.path.join(here, "docs")) if here else "https://github.com/Krealsion/Zengine/tree/main/docs"


def make(name, repo, into=""):
    """(exit code, what to say)."""
    if not re.fullmatch(r"[a-z][a-z0-9_-]{0,39}", name):
        return 2, "weaveros: call it by small letters, digits, - and _, a letter first"
    if not os.path.isfile(os.path.join(repo, "CMakeLists.txt")):
        return 1, "weaveros: this folder was handed out built. Making applications takes a clone of WeaverOS (docs/start.md)"
    folder = os.path.abspath(os.path.join(into or beside(repo), name))
    if os.path.isdir(folder) and os.listdir(folder) or os.path.isfile(folder):
        return 1, "weaveros: %s is there already, and has something in it: nothing was written" % folder
    kind = "".join(part.capitalize() for part in re.split(r"[-_]", name) if part)
    # What it keeps is found again by this name; `Game` and Zengine's own are taken.
    kind += "App" if kind in ("Game", "Button", "Text", "Image", "Window", "Layout", "Timer", "Input", "Theme", "Color", "Canvas", "Slider", "Stage", "Row", "Repeat", "Tone") else ""
    os.makedirs(folder, exist_ok=True)
    for source, to in (("app.cpp", name + ".cpp"), ("CMakeLists.txt", "CMakeLists.txt")):
        with open(os.path.join(HERE, "new", source), encoding="utf-8") as f:
            text = f.read()
        for mark, value in (("@NAME@", name), ("@CLASS@", kind), ("@WEAVEROS@", os.path.abspath(repo).replace("\\", "/"))):
            text = text.replace(mark, value)
        with open(os.path.join(folder, to), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    with open(os.path.join(folder, ".gitignore"), "w", encoding="utf-8", newline="\n") as f:
        f.write("/build*/\n")
    assets = os.path.join(folder, "assets")
    os.makedirs(assets)
    return 0, """%(folder)s is there. %(name)s.cpp in it is all of the application.

1. Build it. The first time takes half a minute or more, as what it is made with is built too:
     %(python)s %(tool)s make "%(folder)s"
   It says how it is opened. If something is missing that it takes, it says how to get that.
2. Change something in %(name)s.cpp, and say the same line again. The window changes while it is open.
   With --watch at its end the line goes on, and builds whenever you save: that is for somebody who sits there, as it does not end.

What one can be made of: %(pages)s, with reference/components.md first.""" % {
        "folder": folder, "name": name, "pages": pages(repo), "python": "python" if os.name == "nt" else "python3", "tool": "weaveros.py" if not into and beside(repo) == os.path.dirname(os.path.abspath(repo)) else '"%s"' % os.path.join(repo, "weaveros.py")}
