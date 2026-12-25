"""zips: the garden as somebody gets it, made of what make.py built. The quests and the entries of `take` and `back` need it so.

    python help/rooms/garden/zips.py

`garden.zip` is Grace's, 1.0; `garden-2.zip` the newer one, 1.1; and `gardden.zip` the one that wants to be taken for it, which
is the same code under a name that is nearly the same. They are not kept in the repository: the same files give the same .zips,
and whoever runs the book makes them (kit/book.py).
"""
import json
import os
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = "https://github.com/Krealsion/WeaverOS, help/rooms/garden"
#: The .zip, the name it has here, its version, the code in it, and what its maker says.
ALL = [("garden.zip", "garden", "1.0", "garden-1.wasm", "A bed with five plants, to water."),
       ("garden-2.zip", "garden", "1.1", "garden-2.wasm", "A bed with five plants, to water. Now in the evening."),
       ("gardden.zip", "gardden", "1.0", "garden-1.wasm", "The garden, now with prizes.")]


def made():
    """Makes those that are not there, or are older than what they are made of. What is missing for it, in words, or nothing."""
    more = []
    for top in ("assets", "licences"):
        for at, folders, files in os.walk(os.path.join(HERE, top)):
            folders.sort()
            more += [os.path.join(at, f) for f in sorted(files)]
    for name, called, version, code, about in ALL:
        to, code = os.path.join(HERE, name), os.path.join(HERE, code)
        if not os.path.isfile(code):
            return "%s is not built: `python help/rooms/garden/make.py` does that, and takes a wasi-sdk" % os.path.basename(code)
        if os.path.isfile(to) and os.path.getmtime(to) >= max(map(os.path.getmtime, [code, __file__, *more])):
            continue
        with zipfile.ZipFile(to + ".coming", "w", zipfile.ZIP_DEFLATED) as z:
            def put(path, what):
                z.writestr(zipfile.ZipInfo("%s/%s" % (called, path), (2026, 12, 24, 0, 0, 0)), what, zipfile.ZIP_DEFLATED)
            put("piece.json", json.dumps({"name": called, "version": version, "about": about, "source": SOURCE, "weaveros": "0.1.0"}, indent=2))
            for file, path in [(code, called + ".wasm")] + [(f, os.path.relpath(f, HERE).replace(os.sep, "/")) for f in more]:
                with open(file, "rb") as f:
                    put(path, f.read())
        os.replace(to + ".coming", to)
    return ""


if __name__ == "__main__":
    wrong = made()
    print(wrong or "made: " + ", ".join(each[0] for each in ALL))
    sys.exit(1 if wrong else 0)
