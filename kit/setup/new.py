"""new: a small application to begin from, in a folder of its own beside this clone.

    python weaveros.py new <name> [--in <folder>]

It writes `<name>.cpp`, `CMakeLists.txt` and a `.gitignore`, makes an empty `assets`, and says the lines that build it and load it. A folder
that has something in it is left alone.
"""
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))


def make(name, repo, into=""):
    """(exit code, what to say)."""
    if not re.fullmatch(r"[a-z][a-z0-9_-]{0,39}", name):
        return 2, "weaveros: call it by small letters, digits, - and _, a letter first"
    if not os.path.isfile(os.path.join(repo, "CMakeLists.txt")):
        return 1, "weaveros: this folder was handed out built. Making applications takes a clone of WeaverOS (docs/start.md)"
    folder = os.path.abspath(os.path.join(into or os.path.join(repo, ".."), name))
    if os.path.isdir(folder) and os.listdir(folder) or os.path.isfile(folder):
        return 1, "weaveros: %s is there already, and has something in it: nothing was written" % folder
    kind = "".join(part.capitalize() for part in re.split(r"[-_]", name) if part)
    # What it keeps is found again by this name; `Game` and Zengine's own are taken.
    kind += "App" if kind in ("Game", "Button", "Text", "Image", "Window", "Layout", "Timer", "Input", "Theme", "Color", "Canvas", "Slider", "Stage", "Hello") else ""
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
    build = os.path.join(folder, "build")
    library = os.path.join(build, "Release", name + ".dll") if os.name == "nt" else os.path.join(build, name + ".so")
    return 0, """%(folder)s is there, with %(name)s.cpp in it.

1. Build it, here in PowerShell. The first time takes a minute or two, as what it is made with is built too:
     cmake -S "%(folder)s" -B "%(build)s"
     cmake --build "%(build)s" --config Release --target %(name)s --parallel
2. Load it, in WeaverOS's terminal. --watch has the session look for each newer build, and --assets says where its
   pictures and sounds are, once it has some:
     load %(name)s "%(library)s" --watch --assets "%(assets)s"
3. Change something in %(name)s.cpp, and say the second line of 1 again. The window changes while it is open.""" % {
        "folder": folder, "name": name, "build": build, "library": library, "assets": assets}
