"""pack: what is handed out for Linux, made of the folder that `weaveros-ship` built there.

    python3 release/linux/pack.py <the folder> --to <where>

It makes `weaveros-<version>-linux-x64.tar.gz`, `weaveros_<version>_amd64.deb`, and `install.sh`, which knows the version of
these two. It takes Python alone, and the same folder gives the same files: every time in them is that of the last commit
(`--when`, or SOURCE_DATE_EPOCH, seconds since 1970), and nobody's name is in them.
"""
import argparse
import gzip
import hashlib
import io
import lzma
import os
import re
import subprocess
import sys
import tarfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
PROGRAMS = {"weaveros", "parts/weaveros-keeper", "session/living-session", "session/weaveros-ask"}

#: What the package cannot do without: the C and C++ libraries of the system it was built on or newer, and what SDL looks
#: for as it opens a window, letters that are all as wide, and by what `get` fetches an application. SDL and Wasmtime themselves are in it. Checked on a fresh one of each by `fresh_linux.py`.
DEPENDS = ("libc6 (>= %s), libstdc++6 (>= %s), libgcc-s1, libwayland-client0, libwayland-cursor0, libwayland-egl1, libxkbcommon0, "
           "libx11-6, libxext6, libxcursor1, libxi6, libxfixes3, libxrandr2, "
           "libcurl4t64 | libcurl4 | libcurl3t64-gnutls | libcurl3-gnutls, ca-certificates, "
           "fonts-dejavu-mono | fonts-liberation | fonts-liberation-mono | fonts-noto-mono | fonts-ubuntu")
#: What apt gets with it unless it is told not to: a frame for its windows on GNOME, a quick drawing of them, what an agent
#: comes in with, and a word beside the clock when the session asks.
RECOMMENDS = "libegl1, libdecor-0-plugin-1-gtk, libgl1-mesa-dri, python3 (>= 3.10), libnotify-bin"

ABOUT = """WeaverOS, which people and agents build in together
 A terminal, and a session that is kept up: small applications live in it, each
 with a window, and people and AI agents make them, load them and use them side
 by side. Nothing of theirs runs before the person allows it.
"""

COPYRIGHT = """Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: WeaverOS
Source: https://github.com/Krealsion/WeaverOS

Files: *
Copyright: 2026 Joshua DeMoss
License: AGPL-3.0-only
 The whole text is in /opt/weaveros/LICENSE. What else is in the package, and
 under what licence, is in /opt/weaveros/THIRD_PARTY_NOTICES.md, with the texts
 in /opt/weaveros/licences. /opt/weaveros/SOURCE.txt says where the source is.
"""

# What is said when it takes an older one's place while somebody's session runs, and when it goes. Neither does anything
# to what a person has: a package has no business in anybody's own folder.
AFTER = """#!/bin/sh
set -e
if [ "$1" = configure ] && [ -n "$2" ]; then
  for p in /proc/[0-9]*/exe; do
    case "$(readlink "$p" 2>/dev/null || true)" in
      */program/living-session*)
        echo "A session of WeaverOS runs, and goes on as it was, in the older one."
        echo "Open WeaverOS anew and type in it: update a newer build"
        break ;;
    esac
  done
fi
exit 0
"""
GONE = """#!/bin/sh
set -e
if [ "$1" = remove ] || [ "$1" = purge ]; then
  echo "WeaverOS is taken away. What was made with it stays, in the folder .weaveros of each person here."
fi
exit 0
"""


def files_of(folder):
    """(its name in the folder, its whole path), in one order everywhere."""
    out = []
    for top, folders, files in os.walk(folder):
        folders.sort()
        out += [(os.path.relpath(os.path.join(top, f), folder).replace(os.sep, "/"), os.path.join(top, f)) for f in files]
    return sorted(out)


def wanted(folder):
    """The oldest C and C++ libraries that all of it runs with: the newest thing of theirs that any file in it asks for. And
    which GCC's that C++ library is."""
    asked = {b"GLIBC": (0,), b"GLIBCXX": (0,)}
    for name, path in files_of(folder):
        if name in PROGRAMS or re.search(r"\.so(\.\d+)*$", name):
            for of, version in re.findall(rb"(GLIBCXX|GLIBC)_(\d+(?:\.\d+)+)\0", read(path)):
                asked[of] = max(asked[of], tuple(map(int, version.split(b"."))))
    gcc = {30: "12", 31: "13.1", 32: "13.2", 33: "14", 34: "15"}[max(30, asked[b"GLIBCXX"][-1])]
    return ".".join(map(str, asked[b"GLIBC"])), ".".join(map(str, asked[b"GLIBCXX"])), gcc


class Tar:
    """A tar whose times, owners and modes are said here and not taken from whoever builds it."""

    def __init__(self, when):
        self.when, self.out, self.folders = when, io.BytesIO(), set()
        self.tar = tarfile.open(fileobj=self.out, mode="w", format=tarfile.GNU_FORMAT)

    def _info(self, name, mode, kind=tarfile.REGTYPE):
        t = tarfile.TarInfo(name)
        t.type, t.mode, t.mtime, t.uname, t.gname = kind, mode, self.when, "root", "root"
        return t

    def folder(self, name):
        if name.rstrip("/") in ("", "."):
            if "." not in self.folders and name:
                self.folders.add("."), self.tar.addfile(self._info("./", 0o755, tarfile.DIRTYPE))
            return
        name = name.rstrip("/")
        if name not in self.folders:
            self.folder(os.path.dirname(name))
            self.folders.add(name), self.tar.addfile(self._info(name + "/", 0o755, tarfile.DIRTYPE))

    def file(self, name, data, mode=0o644):
        self.folder(os.path.dirname(name))
        t = self._info(name, mode)
        t.size = len(data)
        self.tar.addfile(t, io.BytesIO(data))

    def link(self, name, to):
        self.folder(os.path.dirname(name))
        t = self._info(name, 0o777, tarfile.SYMTYPE)
        t.linkname = to
        self.tar.addfile(t)

    def done(self):
        self.tar.close()
        return self.out.getvalue()


def read(path):
    with open(path, "rb") as f:
        return f.read()


def ar(members, when):
    """Debian's own envelope: three files in an `ar`."""
    out = b"!<arch>\n"
    for name, data in members:
        out += b"%-16s%-12d%-6d%-6d%-8s%-10d`\n" % (name.encode(), when, 0, 0, b"100644", len(data)) + data + (b"\n" if len(data) % 2 else b"")
    return out


def tar_gz(folder, version, when):
    t = Tar(when)
    for name, path in files_of(folder):
        t.file("weaveros-%s/%s" % (version, name), read(path), 0o755 if name in PROGRAMS else 0o644)
    for name in ("weaveros.desktop", "weaveros.png"):
        t.file("weaveros-%s/share/%s" % (version, name), read(asset(name)))
    return gzip.compress(t.done(), 9, mtime=when)


def deb(folder, version, when):
    t, sums, size = Tar(when), [], 0

    def put(name, data, mode=0o644):
        nonlocal size
        t.file("./" + name, data, mode)
        size += (len(data) + 1023) // 1024
        sums.append("%s  %s\n" % (hashlib.md5(data).hexdigest(), name))
    for name, path in files_of(folder):
        put("opt/weaveros/" + name, read(path), 0o755 if name in PROGRAMS else 0o644)
    put("usr/share/applications/weaveros.desktop", read(asset("weaveros.desktop")))
    put("usr/share/icons/hicolor/256x256/apps/weaveros.png", read(asset("weaveros.png")))
    put("usr/share/doc/weaveros/copyright", COPYRIGHT.encode())
    t.link("./usr/bin/weaveros", "/opt/weaveros/weaveros")
    control = ("Package: weaveros\nVersion: %s\nArchitecture: amd64\nMaintainer: Krealsion <krealsion@gmail.com>\nInstalled-Size: %d\nDepends: %s\nRecommends: %s\n"
               "Section: devel\nPriority: optional\nHomepage: https://github.com/Krealsion/WeaverOS\nDescription: %s" % (version, size, DEPENDS % wanted(folder)[::2], RECOMMENDS, ABOUT))
    c = Tar(when)
    c.file("./control", control.encode())
    c.file("./md5sums", "".join(sums).encode())
    c.file("./postinst", AFTER.encode(), 0o755)
    c.file("./postrm", GONE.encode(), 0o755)
    return ar([("debian-binary", b"2.0\n"), ("control.tar.xz", lzma.compress(c.done(), preset=6)), ("data.tar.xz", lzma.compress(t.done(), preset=6))], when)


def asset(name):
    """The picture is one for every system; the menu entry is Linux' own."""
    return os.path.join(HERE, name) if name.endswith(".desktop") else os.path.join(REPO, "release", name)


def main():
    a = argparse.ArgumentParser(prog="pack.py", description=__doc__.split("\n\n")[0])
    a.add_argument("folder", help="what `cmake --build build --target weaveros-ship` made")
    a.add_argument("--to", required=True, help="the folder these files go into")
    a.add_argument("--when", type=int, default=int(os.environ.get("SOURCE_DATE_EPOCH") or 0), help="the time that every file in them has; else the last commit's")
    a = a.parse_args()
    said = read(os.path.join(a.folder, "SOURCE.txt")).decode()
    version = re.search(r"This is WeaverOS (\d+\.\d+\.\d+), for Linux", said)
    if not version:
        print("pack: %s is no folder of WeaverOS for Linux" % a.folder, file=sys.stderr)
        return 2
    missing = [p for p in PROGRAMS if not os.path.isfile(os.path.join(a.folder, p))]
    if missing:
        print("pack: %s is not whole: %s" % (a.folder, ", ".join(sorted(missing))), file=sys.stderr)
        return 1
    if "NOT TO BE HANDED OUT" in said.upper():
        print("pack: made of source that is not committed, so these files are for trying alone", file=sys.stderr)
    version = version.group(1)
    when = a.when or int(subprocess.run(["git", "-C", REPO, "log", "-1", "--format=%ct"], capture_output=True, text=True, check=True).stdout)
    os.makedirs(a.to, exist_ok=True)
    made = {"weaveros-%s-linux-x64.tar.gz" % version: tar_gz(a.folder, version, when), "weaveros_%s_amd64.deb" % version: deb(a.folder, version, when)}
    unpacked = sum(os.path.getsize(path) for _, path in files_of(a.folder)) / 1e6
    script = read(os.path.join(HERE, "install.sh")).decode()
    for key, value in (("@VERSION@", version), ("@MEGABYTES@", "%.0f" % (max(map(len, made.values())) / 1e6)), ("@UNPACKED@", "%.0f" % unpacked),
                       *zip(("@GLIBC@", "@GLIBCXX@"), wanted(a.folder))):
        script = script.replace(key, value)
    made["install.sh"] = script.encode()
    made["NOTES.md"] = read(os.path.join(HERE, "NOTES.md"))  # for the release's own notes
    for name, data in made.items():
        with open(os.path.join(a.to, name), "wb") as f:
            f.write(data)
        print("%s  %s  (%.1f MB)" % (hashlib.sha256(data).hexdigest(), name, len(data) / 1e6))
    return 0


if __name__ == "__main__":
    sys.exit(main())
