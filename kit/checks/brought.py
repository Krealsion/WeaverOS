"""brought: what release/brought.py makes of a maker's archive for the builder's installer, on archives made here. Only what is
wanted is in it, with a licence and a word on where it is from; one with another sum is not opened; nothing gets out of its folder; and two runs
give the same files.

For release/brought.py.
"""
CHECK = {"seconds": 10, "needs": ["nothing"]}

import contextlib
import hashlib
import importlib.util
import io
import os
import pathlib
import sys
import tarfile
import zipfile

import own

c = own.Check()
top = own.folder("brought")
spec = importlib.util.spec_from_file_location("brought_by_release", os.path.join(own.REPO, "release", "brought.py"))
b = importlib.util.module_from_spec(spec)
spec.loader.exec_module(b)


def archive(name, files):
    """One of a maker's: {path: text}, a path that ends with / being a folder."""
    path = os.path.join(top, name)
    if name.endswith(".zip"):
        with zipfile.ZipFile(path, "w") as z:
            for each, text in files.items():
                z.writestr(zipfile.ZipInfo(each, (2026, 1, 2, 3, 4, 6)), text)
    else:
        with tarfile.open(path, "w:gz") as t:
            for each, text in files.items():
                m = tarfile.TarInfo(each.rstrip("/"))
                m.mtime, m.size, m.type = 1767323046, len(text), tarfile.DIRTYPE if each.endswith("/") else tarfile.REGTYPE
                t.addfile(m, io.BytesIO(text.encode()))
    with open(path, "rb") as f:
        return {"version": "2.0", "url": pathlib.Path(path).as_uri(), "bytes": os.path.getsize(path), "sha256": hashlib.sha256(f.read()).hexdigest(), "unpack": "tool-2.0", "top": "t"}


def bring(of, id="tool", to="out", **more):
    """(why it was not done, its files)."""
    folder = os.path.join(top, to)
    try:
        with contextlib.redirect_stdout(io.StringIO()):
            b.bring({"id": id, "name": "The tool", "licence": "MIT", "fetch": {b.SYSTEM: {**of, **more}}}, folder, os.path.join(top, "cache-" + of["sha256"][:8]))
    except OSError as e:
        return str(e), {}
    out = {}
    for d, _, names in os.walk(folder):
        for n in names:
            f = os.path.join(d, n)
            with open(f, "rb") as g:
                out[os.path.relpath(f, folder).replace(os.sep, "/")] = (g.read(), os.path.getmtime(f))
    return "", out


FILES = {"t/bin/tool.exe": "a program", "t/bin/other.exe": "x" * 999, "t/LICENSE": "do as you like", "t/lib/deep/er/one.h": "1", "t/seen/": ""}
for kind in ("one.zip", "one.tar.gz"):
    of = archive(kind, FILES)
    why, files = bring(of, take=["bin/tool.exe", "lib/*", "seen", "LICENSE"])
    c.that("%s: only what is wanted is in it" % kind, not why and set(files) == {"tool-2.0/" + f for f in ("bin/tool.exe", "lib/deep/er/one.h", "LICENSE", "seen/empty.txt", "LICENCES.txt", "FROM.txt")}, (why, sorted(files)))
    c.that("%s: with the licence that came in it, and where it is from" % kind, b"do as you like" in files["tool-2.0/LICENCES.txt"][0] and of["sha256"].encode() in files["tool-2.0/FROM.txt"][0] and of["url"].encode() in files["tool-2.0/FROM.txt"][0])
    c.that("%s: twice the same, and at the same time" % kind, bring(of, take=["bin/tool.exe", "lib/*", "seen", "LICENSE"], to="again")[1] == files)
why, files = bring(of, sha256="0" * 64, to="no")
c.that("one with another sum is not opened, and not kept", "its sum is another" in why and not os.path.exists(os.path.join(top, "no")) and not [f for f in os.listdir(os.path.join(top, "cache-" + of["sha256"][:8])) if f.endswith(".part")], why)
why, _ = bring(of, take=["bin/tool.exe", "share/*"], to="no")
c.that("what a newer version has no more is said, and not left out in silence", "has nothing that is called share/*" in why, why)
why, _ = bring(of, take=["bin/tool.exe"], to="no")
c.that("without a licence it is not brought", "there is no licence for tool" in why, why)
why, _ = bring(archive("bad.tar.gz", {"t/../../../out.txt": "x", "t/LICENSE": "y"}), to="bad/in")
c.that("nothing of it gets out of its folder", "outside of its folder" in why and not [f for _, _, n in os.walk(top) for f in n if f == "out.txt"], why)

if __name__ == "__main__":
    sys.exit(c.done())
