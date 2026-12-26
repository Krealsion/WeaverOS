"""record: what a build has left behind, read and never changed: which file read which, what is linked from what, and who calls whom. It is known for
three makers of builds, Visual Studio's MSBuild, Ninja and make, and asked of nobody else.

What was read of the object files is kept in the build's own folder (`map.json`), so that only what is new is read the next time.
"""
import glob
import hashlib
import json
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import objects  # noqa: E402


def _form():
    """What is kept was read by these two files: once one of them is another, all is read anew."""
    whole = hashlib.sha256()
    for name in ("objects.py", "record.py"):
        with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), name), "rb") as f:
            whole.update(f.read().replace(b"\r", b""))
    return whole.hexdigest()[:16]


FORM = _form()
OBJECT, LIBRARY, PROGRAM = (".obj", ".o"), (".lib", ".a"), (".exe", ".dll", ".so", ".wasm")


def one(path):
    """A path as it is compared: Windows takes two that differ in capitals for one."""
    return os.path.normcase(os.path.normpath(path))


def _stem(path):
    return os.path.basename(path).split(".")[0].lower()


def find(root):
    """The build of this project that was made last, by the folder: `build`, or what `weaveros.py make` calls its two."""
    there = [os.path.dirname(f) for f in glob.glob(os.path.join(glob.escape(root), "build*", "CMakeCache.txt"))]
    return max(there, key=lambda b: max([os.path.getmtime(f) for f in _marks(b)] or [0]), default="")


def _marks(build):
    """Files whose time is that of the last build."""
    some = [os.path.join(build, f) for f in (".ninja_deps", ".ninja_log", "CMakeFiles/TargetDirectories.txt")]
    return [f for f in some if os.path.exists(f)] + glob.glob(os.path.join(glob.escape(build), "**", "*.lastbuildstate"), recursive=True)


def _unseen():
    """Folders of which MSBuild writes down nothing, whatever is read there: Windows' own for passing things, and those of programs' data."""
    return tuple(one(os.environ[k]) + os.sep for k in ("TEMP", "TMP", "LOCALAPPDATA", "APPDATA") if os.environ.get(k))


def _included(source):
    """What a file takes in by `#include "..."`, and what that takes in: only what lies beside it, as it is written."""
    out, todo = set(), [source]
    while todo:
        file = todo.pop()
        try:
            with open(file, encoding="utf-8", errors="replace") as f:
                named = re.findall(r'^[ \t]*#[ \t]*include[ \t]*"([^"]+)"', f.read(), re.M)
        except OSError:
            continue
        for n in named:
            path = os.path.normpath(os.path.join(os.path.dirname(file), n))
            if path not in out and os.path.isfile(path):
                out.add(path)
                todo.append(path)
    return out


class Unit:
    """One source, compiled once: `object`, `source`, `reads` (all files that went into it) and `target`."""
    __slots__ = ("object", "source", "reads", "target", "programs", "older")

    def __init__(self, object_, source, reads):
        self.object, self.source, self.reads, self.programs, self.older = object_, source, reads, (), ""
        m = re.search(r"[\\/]([^\\/]+)\.dir[\\/]", object_, re.I)
        self.target = (m[1] if m else os.path.basename(os.path.dirname(object_)))


class Record:
    def __init__(self, build, keep=True):
        self.build, self.by, self.keep = os.path.abspath(build), "", keep
        self.cache = self._cache()
        self.linked = {}   # {what was made: what it was made of}
        self.units = []
        self.beforehand = {}  # {the folder of a header that GCC compiled beforehand: what went into it}
        reader = (self._ninja if os.path.exists(os.path.join(self.build, ".ninja_deps")) else
                  self._visual_studio if glob.glob(os.path.join(glob.escape(self.build), "*.vcxproj")) else self._make)
        reader()
        # Who reads a header that was compiled beforehand has read all that went into that one, also where it is another target's.
        beforehand = dict(self.beforehand)
        for v in self.units:
            if "cmake_pch" in v.source.lower():
                beforehand.setdefault(os.path.dirname(one(v.object)), set()).update(v.reads)
        for u in self.units:
            for p in [p for p in u.reads if p.lower().endswith((".pch", ".gch"))]:
                u.reads |= beforehand.get(os.path.dirname(one(p)), set())
        self._programs()
        self._ages()

    # ---- what the three of them leave ----

    def _cache(self):
        try:
            with open(os.path.join(self.build, "CMakeCache.txt"), encoding="utf-8", errors="replace") as f:
                return dict(re.findall(r"^([\w.-]+):\w+=(.*)$", f.read(), re.M))
        except OSError:
            return {}

    def _at(self, path):
        return os.path.normpath(os.path.join(self.build, path))

    def _ninja(self):
        self.by = "Ninja"
        with open(os.path.join(self.build, ".ninja_deps"), "rb") as f:
            b = f.read()
        at, paths, reads = b.index(b"\n") + 5, [], {}
        while at + 4 <= len(b):
            n, = struct.unpack_from("<I", b, at)
            at += 4
            size = n & 0x7fffffff
            if at + size > len(b):
                break  # it was ended while it wrote
            if n >> 31:
                of, *_ = ids = struct.unpack_from("<%dI" % (size // 4), b, at)
                reads[paths[of]] = [paths[i] for i in ids[3:]]
            else:
                paths.append(b[at:at + size - 4].rstrip(b"\0").decode("utf-8", "replace"))
            at += size
        name = self.cache.get("CMAKE_CONFIGURATION_TYPES") and "Release"
        rows = os.path.join(self.build, "CMakeFiles", "impl-%s.ninja" % name) if name else os.path.join(self.build, "build.ninja")
        with open(rows, encoding="utf-8", errors="replace") as f:
            text = f.read().replace("$\n", "")
        known = {one(self._at(k)): v for k, v in reads.items()}
        for row in re.findall(r"^build (.*)$", text, re.M):
            words = [w.replace("$:", ":").replace("$ ", " ").replace("$$", "$") for w in re.findall(r"(?:\$.|[^\s$:]|:(?=\S))+|[:|]+", row)]
            if ":" not in words:
                continue
            cut = words.index(":")
            made = [w for w in words[:cut] if not w.startswith("|") and "${" not in w]
            of = words[cut + 2:]
            of = [w for w in (of[:of.index("||")] if "||" in of else of) if w != "|"]
            if words[cut + 1:cut + 2] == ["phony"] or not made:
                continue
            first = self._at(made[0])
            if first.endswith(OBJECT):
                source = next((self._at(w) for w in of if not w.endswith(OBJECT + LIBRARY)), "")
                got = known.get(one(first))
                if source and (got is not None or os.path.exists(first)):
                    self.units.append(Unit(first, source, {self._at(p) for p in got or ()} | {source}))
            elif first.endswith(".gch"):
                self.beforehand[os.path.dirname(one(first))] = {self._at(p) for p in known.get(one(first), ())}
            else:
                parts = [self._at(w) for w in of if w.endswith(OBJECT + LIBRARY)]
                for w in made if parts else ():
                    if w.endswith(LIBRARY + PROGRAM) or "." not in os.path.basename(w):
                        self.linked[self._at(w)] = parts

    def _visual_studio(self):
        self.by = "Visual Studio's MSBuild"
        for f in self._compiled():
            made, reads, now = {}, {}, []
            # What the last build wrote stands by itself, with the number of its process, until the next one takes it in.
            wrote = [f.replace("CL.read.1", "CL.write.1"), *glob.glob(f.replace("CL.read.1", "CL.*.write.1"))]
            for path, into in (*((w, made) for w in wrote), (f, reads)):
                for row in self._rows(path):
                    if row.startswith("^"):
                        now = row[1:].split("|")
                    else:
                        for source in now:
                            into.setdefault(source, set()).add(row)
            for source, those in reads.items():
                # What several were compiled to at once is written down for all of them together: its own has its name.
                objects = sorted(o for o in made.get(source, ()) if o.lower().endswith(OBJECT))
                file = next((o for o in objects if _stem(o) == _stem(source)), next(iter(objects), ""))
                if file:
                    self.units.append(Unit(self._written(file), self._written(source), {self._written(p) for p in those} | {self._written(source)}))
        for u in self.units:
            if one(u.source).startswith(_unseen()):
                u.reads |= _included(u.source)
        for f in glob.glob(os.path.join(glob.escape(self.build), "**", "*.write.1.tlog"), recursive=True):
            kind = os.path.basename(f).split(".")[0].lower()
            if not re.match(r"(link|lib)", kind):
                continue
            made = [self._written(r) for r in self._rows(f) if r.lower().endswith((*LIBRARY, *PROGRAM)) and not r.startswith("^")]
            of = [self._written(p) for r in self._rows(f.replace(".write.1", ".read.1")) for p in r.lstrip("^").split("|") if p.lower().endswith((*OBJECT, *LIBRARY))]
            for each in made:
                self.linked.setdefault(each, []).extend(p for p in of if one(p) != one(each))

    def _compiled(self):
        """What the compiler read, target by target. It is called otherwise where each source was read once more beforehand, in search of
        C++ modules. A build that did so once and does no more has both: the newer one holds."""
        newest = {}
        for name in ("CL.read.1.tlog", "Microsoft.Build.CPPTasks.CL.read.1.tlog"):
            for f in glob.glob(os.path.join(glob.escape(self.build), "**", name), recursive=True):
                folder = os.path.dirname(f)
                if folder.endswith("_MD.tlog") or os.sep + "CMakeFiles" + os.sep in folder:  # that look itself, and CMake's trial of the compiler
                    continue
                if folder not in newest or os.path.getmtime(f) > os.path.getmtime(newest[folder]):
                    newest[folder] = f
        return [newest[folder] for folder in sorted(newest)]

    @staticmethod
    def _rows(path):
        try:
            with open(path, encoding="utf-16", errors="replace") as f:
                return [r.strip() for r in f if r.strip() and not r.startswith("#")]
        except (OSError, UnicodeError):
            return []

    @staticmethod
    def _written(path):
        return os.path.normpath(path.removeprefix("\\\\?\\"))

    def _make(self):
        self.by = "make"
        for f in glob.glob(os.path.join(glob.escape(self.build), "**", "*.o.d"), recursive=True):
            with open(f, encoding="utf-8", errors="replace") as g:
                words = re.findall(r"(?:\\ |\S)+", g.read().replace("\\\n", " "))
            words = [w.replace("\\ ", " ") for w in words if w != "\\"]
            if len(words) > 1:
                reads = [os.path.normpath(os.path.join(self.build, w)) for w in words[1:]]
                self.units.append(Unit(f[:-2], reads[0], set(reads)))
        for f in glob.glob(os.path.join(glob.escape(self.build), "**", "link.txt"), recursive=True):
            base = os.path.dirname(os.path.dirname(os.path.dirname(f)))
            with open(f, encoding="utf-8", errors="replace") as g:
                words = g.read().split()
            at = lambda w: os.path.normpath(os.path.join(base, w))  # noqa: E731
            made = next((at(w) for w in words if w.endswith(".a")), "") if "-o" not in words else at(words[words.index("-o") + 1])
            if made:
                self.linked[made] = [at(w) for w in words if w.endswith((*OBJECT, *LIBRARY)) and at(w) != made]

    # ---- what comes of it ----

    def _programs(self):
        """Which programs each object ends in, also by way of a library."""
        of, into, self.made = {one(k): [one(p) for p in v] for k, v in self.linked.items()}, {}, {}
        for made in self.linked:
            if made.lower().endswith(LIBRARY):
                continue
            todo, seen = [one(made)], set()
            name = os.path.basename(made).lower() if self.by.startswith("Visual") else os.path.basename(made)
            self.made[name] = made
            while todo:
                for part in of.get(todo.pop(), ()):
                    if part not in seen:
                        seen.add(part)
                        todo.append(part)
                        into.setdefault(part, set()).add(name)
        for u in self.units:
            u.programs = tuple(sorted(into.get(one(u.object), ())))

    def _ages(self):
        """A unit is of before when one of the files that went into it was written since."""
        times = {}

        def time(path):
            if path not in times:
                try:
                    times[path] = os.stat(path).st_mtime
                except OSError:
                    times[path] = None
            return times[path]

        for u in self.units:
            made = time(u.object)
            if made is None:
                u.older = "its object file is gone"
                continue
            since = [p for p in u.reads if (time(p) or 0) > made + 0.001]
            if time(u.source) is None:
                u.older = "%s is gone" % os.path.basename(u.source)
            elif since:
                u.older = "%s was changed since" % os.path.basename(min(since, key=lambda p: (one(p) != one(u.source), p)))
        self.time = max((time(u.object) or 0 for u in self.units), default=0)

    # ---- who calls whom ----

    def called(self, path):
        """A path with the capitals that it has on the disk."""
        return os.path.realpath(path).removeprefix("\\\\?\\") if self.by.startswith("Visual") and os.path.exists(path) else path

    def tools(self):
        """Folders with a program that reads the names of the compiler that made this."""
        return [os.path.join(self.cache.get(k, ""), *more) for k, *more in (("LIVING_WASI_SDK", "bin"),) if self.cache.get(k)] + \
               [os.path.dirname(self.cache[k]) for k in ("CMAKE_CXX_COMPILER_AR", "CMAKE_AR", "CMAKE_CXX_COMPILER") if self.cache.get(k)]

    def calls(self):
        """[(unit, what objects.read said)] for each unit whose object file is there; the names are those of the functions in the source (objects.owner),
        so that one without a name of its own is one with its writer. Each function has a fifth thing then, the functions of which it calls a
        piece: it was handed that, and does not come to that function, and yet what that piece does is done by it. `made` has those of a library that were made for one of these: [[name, writer, [names]]]."""
        file, kept, out, fresh = os.path.join(self.build, "map.json"), {}, [], []
        try:
            with open(file, encoding="utf-8") as f:
                got = json.load(f)
            if got.get("form") == FORM:
                kept = got["files"]
                names = got["names"]
        except (OSError, ValueError, KeyError, AttributeError):
            pass
        now, kept = {}, kept if self.keep else {}
        for u in self.units:
            try:
                s = os.stat(u.object)
            except OSError:
                continue
            key = os.path.relpath(u.object, self.build).replace("\\", "/")
            was = kept.get(key)
            if was and was[:2] == [s.st_size, s.st_mtime_ns]:
                now[key] = was[:2], self._from(was[2], names)
            else:
                try:
                    now[key] = [s.st_size, s.st_mtime_ns], objects.read(u.object)
                    fresh.append(key)
                except (ValueError, IndexError, struct.error, OSError):
                    continue
            out.append((u, key))
        if fresh:
            raw = {n for key in fresh for f in now[key][1]["functions"] for n in (f[0], *f[2])}
            raw |= {n for key in fresh for t, v in now[key][1]["tables"].items() for n in (t, *v)} | {n for key in fresh for n in now[key][1]["kept"] + now[key][1]["fixed"]}
            plain = objects.plain(raw, self.tools())
            data = {n for key in fresh for n in now[key][1]["kept"] + now[key][1]["fixed"]}
            source = {n: (objects.thing(words), False) if n in data else objects.owner(words) for n, words in plain.items()}
            for key in fresh:
                said, one_, made = now[key][1], {}, {}
                for n, own, to, handed in said["functions"]:
                    name, piece = source[n]
                    writer = objects.made_for(plain[n])
                    if name and writer:
                        made.setdefault((name, writer), set()).update(source[t][0] for t in to if not source[t][1])
                        one_.setdefault(writer, [writer, False, set(), False, set()])[4].update(source[t][0] for t in to if source[t][1])
                        to = ()
                    if name:
                        f = one_.setdefault(name, [name, False, set(), False, set()])
                        f[1], f[3] = f[1] or own and not piece and not writer and not re.search(r"^__catch\$|\.(cold|part|constprop|isra|lto_priv)\b", n), f[3] or handed
                        for t in to:
                            f[4 if source[t][1] else 2].add(source[t][0])
                for f in one_.values():
                    f[4] = sorted(f[4] - f[2] - {f[0], ""})
                    f[2] = sorted(f[2] - {f[0], ""})
                said["functions"] = list(one_.values())
                said["made"] = [[name, writer, sorted(refs - {name, writer, ""})] for (name, writer), refs in made.items()]
                said["tables"] = {source[n][0]: [source[t][0] for t in v if source[t][0]] for n, v in said["tables"].items()}
                for each in ("kept", "fixed"):
                    said[each] = sorted({source[n][0] for n in said[each]} - {""})
        if (fresh or set(now) != set(kept)) and self.keep:
            self._put(file, now)
        return [(u, now[key][1]) for u, key in out]

    @staticmethod
    def _from(rows, names):
        functions, tables, kept, fixed, made = rows
        return {"functions": [[names[n], bool(how & 1), [names[t] for t in to], bool(how & 2), [names[t] for t in pieces]] for n, how, to, pieces in functions],
                "tables": {names[n]: [names[t] for t in v] for n, v in tables}, "kept": [names[n] for n in kept], "fixed": [names[n] for n in fixed],
                "made": [[names[n], names[w], [names[t] for t in to]] for n, w, to in made]}

    @staticmethod
    def _put(file, now):
        at = {}
        n = lambda name: at.setdefault(name, len(at))  # noqa: E731
        files = {key: [*size, [[[n(f), own + 2 * handed, [n(t) for t in to], [n(t) for t in pieces]] for f, own, to, handed, pieces in said["functions"]],
                               [[n(t), [n(x) for x in v]] for t, v in said["tables"].items()], [n(k) for k in said["kept"]], [n(k) for k in said["fixed"]], [[n(a), n(w), [n(t) for t in to]] for a, w, to in said["made"]]]] for key, (size, said) in now.items()}
        try:
            with open(file + ".next", "w", encoding="utf-8", newline="\n") as f:
                json.dump({"form": FORM, "names": list(at), "files": files}, f, separators=(",", ":"), ensure_ascii=False)
            os.replace(file + ".next", file)
        except OSError:
            pass  # a build that is somebody else's to write in: it is read anew the next time
