"""brought: the tools that the builder's installer brings along, so that an application for the box is built with nothing fetched.

    python release/brought.py --to <folder> [--only wasi-sdk,cmake,ninja] [--cache <folder>]

For each it takes the maker's own archive, as kit/needs/needs.json names it, holds it to the sum that its maker published,
and unpacks what of it is wanted (`take`) into `<folder>/<unpack>`. Beside that go LICENCES.txt and FROM.txt, which says out
of what it was made. In an installed WeaverOS that folder is `tools`, beside weaveros.exe, where kit/needs finds it.

Two runs give the same files. `--cache` keeps the archives, 680 MB, so that the next run fetches nothing.
Exit codes: 0 done, 1 it was not (the reason is printed), 2 the command line.
"""
import argparse
import calendar
import fnmatch
import hashlib
import json
import os
import shutil
import sys
import tarfile
import tempfile
import urllib.request
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
LIST = os.path.join(HERE, "..", "kit", "needs", "needs.json")
SYSTEM = "windows-x64"


def sum_of(file):
    h = hashlib.sha256()
    with open(file, "rb") as f:
        while block := f.read(1 << 20):
            h.update(block)
    return h.hexdigest()


def archive(of, cache):
    """The maker's own, whole and the one that is named: from the cache, or fetched."""
    file = os.path.join(cache, of["url"].rsplit("/", 1)[1])
    if not os.path.isfile(file) or sum_of(file) != of["sha256"]:
        print("  fetching %s, %d MB" % (of["url"], of["bytes"] / 1e6), flush=True)
        os.makedirs(cache, exist_ok=True)
        with urllib.request.urlopen(urllib.request.Request(of["url"], headers={"User-Agent": "WeaverOS"}), timeout=60) as r, open(file + ".part", "wb") as f:
            shutil.copyfileobj(r, f, 1 << 20)
        if sum_of(file + ".part") != of["sha256"]:
            os.remove(file + ".part")
            raise OSError("%s is not what its maker published: its sum is another" % of["url"])
        os.replace(file + ".part", file)
    return file


def members(file):
    """(path, when, how it is read) of each file in it, and of each folder, which is not read."""
    if file.endswith(".zip"):
        with zipfile.ZipFile(file) as z:
            for m in z.infolist():
                yield m.filename.rstrip("/"), calendar.timegm((*m.date_time, 0, 0, 0)), None if m.is_dir() else lambda m=m: z.open(m)
    else:
        with tarfile.open(file) as t:
            for m in t:
                if m.isfile() or m.isdir():
                    yield m.name.rstrip("/"), m.mtime, None if m.isdir() else lambda m=m: t.extractfile(m)


def unpack(n, file, to):
    """What is wanted of it: how many files that were, and how many bytes."""
    of, top, count, size, newest = n["fetch"][SYSTEM], n["fetch"][SYSTEM].get("top", ""), 0, 0, 0
    wanted, hit, folders = of.get("take") or ["*"], set(), []
    for path, when, read in members(file):
        path = path[len(top) + 1:] if top and path.startswith(top + "/") else path
        fits = [w for w in wanted if fnmatch.fnmatchcase(path, w)]
        if not fits:
            continue
        hit.update(fits)
        out = os.path.abspath(os.path.join(to, path))
        if not out.startswith(os.path.abspath(to) + os.sep):
            raise OSError("%s names a file outside of its folder: %s" % (file, path))
        os.makedirs(os.path.dirname(out) if read else out, exist_ok=True)
        if not read:
            folders.append((out, when))
            continue
        with read() as f, open(out, "wb") as g:
            shutil.copyfileobj(f, g, 1 << 20)
        os.utime(out, (when, when))
        count, size, newest = count + 1, size + os.path.getsize(out), max(newest, when)
    for folder, when in folders:
        if not os.listdir(folder):  # Clang looks whether include/c++/v1 is there, and an installer may leave out what is empty
            with open(os.path.join(folder, "empty.txt"), "w", encoding="utf-8", newline="\n") as f:
                f.write("This folder has nothing in it, and has to be here: the compiler looks for it.\n")
            os.utime(os.path.join(folder, "empty.txt"), (when, when))
    if hit != set(wanted):
        raise OSError("%s has nothing that is called %s: `take` in needs.json is for another version" % (file, ", ".join(sorted(set(wanted) - hit))))
    return count, size, newest


def licences(n, to):
    """Its licence and those of what is in it: the texts that came in the archive, or else those kept in release/brought."""
    kept, out = os.path.join(HERE, "brought", n["id"] + ".txt"), []
    if os.path.isfile(kept):
        with open(kept, encoding="utf-8") as f:
            out.append(f.read())
    for d, folders, names in os.walk(to):
        folders.sort()
        for name in sorted(names):
            if name.split(".")[0].upper() in ("LICENSE", "COPYING", "COPYRIGHT"):
                with open(os.path.join(d, name), encoding="utf-8", errors="replace") as f:
                    out.append("%s\n%s\n%s\n" % (os.path.relpath(os.path.join(d, name), to).replace(os.sep, "/"), "=" * 100, f.read()))
    if not out:
        raise OSError("there is no licence for %s: put its text into release/brought/%s.txt" % (n["id"], n["id"]))
    return "\n".join(out)


def bring(n, to, cache):
    of = n["fetch"][SYSTEM]
    folder = os.path.join(to, of["unpack"])
    if os.path.exists(folder):
        shutil.rmtree(folder)
    count, size, when = unpack(n, archive(of, cache), folder)
    written = {"LICENCES.txt": licences(n, folder), "FROM.txt": "\n".join((
        "%s, version %s" % (n["name"], of["version"]), "",
        "Out of the maker's own archive:", "  " + of["url"], "  SHA-256 " + of["sha256"], "",
        "Unchanged, but not all of it" if of.get("take") else "All of it, unchanged", *("  " + w for w in of.get("take", [])), "",
        "Its licence is %s; LICENCES.txt has it, and those of what is in it." % n["licence"], "Made by release/brought.py of WeaverOS.", ""))}
    for name, text in written.items():
        with open(os.path.join(folder, name), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        os.utime(os.path.join(folder, name), (when, when))
    print("%s: %d files, %.0f MB" % (of["unpack"], count, size / 1e6), flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--to", required=True)
    p.add_argument("--only", default="wasi-sdk,cmake,ninja")
    p.add_argument("--cache", default="")
    a = p.parse_args()
    with open(LIST, encoding="utf-8") as f:
        rows = {n["id"]: n for n in json.load(f)["all"]}
    cache = a.cache or tempfile.mkdtemp(prefix="weaveros-brought-")
    try:
        for id in a.only.split(","):
            if id not in rows or not rows[id].get("fetch", {}).get(SYSTEM, {}).get("unpack"):
                print("brought: '%s' is nothing that comes as an archive in needs.json" % id, file=sys.stderr)
                return 2
            bring(rows[id], a.to, cache)
    except (OSError, tarfile.TarError, zipfile.BadZipFile) as e:
        print("brought: %s" % e, file=sys.stderr)
        return 1
    finally:
        if not a.cache:
            shutil.rmtree(cache, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
