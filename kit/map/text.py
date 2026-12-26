"""text: what stands in C++ source, read as text and compiled by nobody: which kinds there are (class, struct) and what each is made from, and which
function stands where. It knows brackets and not the language, so a macro that opens one is not understood, and it can read any commit.
"""
import bisect
import io
import os
import re
import subprocess
import sys
import tarfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import system  # noqa: E402

ENDS = (".cpp", ".hpp", ".h", ".cc", ".cxx", ".hxx", ".hh", ".ipp", ".inl")
_NO_TEXT = re.compile(r'//[^\n]*|/\*.*?\*/|R"([^(\s]*)\(.*?\)\1"|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])+\'|^[ \t]*#(?:[^\n\\]|\\.|\\\n)*', re.S | re.M)
_KIND = re.compile(r"\b(?:class|struct)\s+(?:\[\[[^\]]*\]\]\s*|alignas\([^)]*\)\s*)*([\w:]+)(?:\s*<[^{]*>)?\s*(?:final\s*)?(?::(?!:)\s*(.*))?$", re.S)
_FUNCTION = re.compile(r"((?:[\w]+(?:<[^<>;(){}]*(?:<[^<>]*>)?[^<>;(){}]*>)?::)*~?(?:operator\s*(?:\(\)|\[\]|[^\s\w(]+|[\w:]+)|\w+))\s*\(")
_NOT_ONE = {"if", "for", "while", "switch", "catch", "return", "sizeof", "decltype", "noexcept", "alignas", "requires", "constexpr", "defined", "explicit", "throw", "new", "co_await"}


def git(folder, *args, raw=False):
    r = subprocess.run(["git", "--no-optional-locks", "-c", "safe.directory=*", "-C", folder, *args], capture_output=True, **system.NO_WINDOW)
    return (r.stdout if raw else r.stdout.decode("utf-8", "replace")) if r.returncode == 0 else b"" if raw else ""


def files(root, commit=""):
    """{path in it: text} of the C++ in a folder, as it stands there, or as a commit has it."""
    out = {}
    if commit:
        whole = git(root, "archive", "--format=tar", commit, raw=True)
        if not whole:
            raise LookupError("there is no commit %s in %s" % (commit, root))
        with tarfile.open(fileobj=io.BytesIO(whole)) as t:
            for m in t:
                if m.isfile() and m.name.endswith(ENDS):
                    out[m.name] = t.extractfile(m).read().decode("utf-8", "replace").replace("\r\n", "\n")
        return out
    listed = [f for f in git(root, "ls-files", "-co", "--exclude-standard", "-z").split("\0") if f]
    if not listed:
        for at, folders, names in os.walk(root):
            folders[:] = [d for d in folders if not d.startswith((".", "build"))]
            listed += [os.path.relpath(os.path.join(at, n), root).replace("\\", "/") for n in names]
    for f in listed:
        if f.endswith(ENDS):
            try:
                with open(os.path.join(root, f), encoding="utf-8", errors="replace") as g:
                    out[f] = g.read()
            except OSError:
                pass  # taken away, and not yet from Git
    return out


class Function:
    """`first`: where its head begins, `start` and `end`: its brackets."""
    __slots__ = ("name", "file", "row", "first", "start", "end", "head")

    def __init__(self, name, file, row, first, start, end, head):
        self.name, self.file, self.row, self.first, self.start, self.end, self.head = name, file, row, first, start, end, head


class Kind:
    __slots__ = ("name", "file", "row", "bases", "start", "end")

    def __init__(self, name, file, row, bases, start, end):
        self.name, self.file, self.row, self.bases, self.start, self.end = name, file, row, bases, start, end


class Text:
    """`of`: {the name of a source, as it is to be shown before its files, or "": {path: text}}."""

    def __init__(self, of):
        self.text, self.bare, self.functions, self.kinds, self._rows = {}, {}, [], {}, {}
        for source, those in of.items():
            for path, words in those.items():
                name = "%s/%s" % (source, path) if source else path
                self.text[name] = words
                self.bare[name] = _NO_TEXT.sub(lambda m: re.sub(r"[^\n]", " ", m[0]), words)
                self._read(name)
        self.functions.sort(key=lambda f: (f.file, f.start))
        self._in = {}
        for f in self.functions:
            self._in.setdefault(f.file, []).append(f)

    def row(self, file, at):
        rows = self._rows.get(file)
        if rows is None:
            rows = self._rows[file] = [m.start() for m in re.finditer("\n", self.text[file])]
        return bisect.bisect_left(rows, at) + 1

    def line(self, file, row):
        return self.text[file].split("\n")[row - 1].strip()

    def _read(self, file):
        bare, stack, begins, deep = self.bare[file], [], 0, 0
        for m in re.finditer(r"[{}();]", bare):
            c, at = m[0], m.start()
            if c == "(":
                deep += 1
            elif c == ")":
                deep = max(0, deep - 1)
            elif c == ";":
                if deep == 0:
                    begins = at + 1
            elif c == "{":
                head = bare[begins:at]
                what, name, bases = self._what(head, deep, stack)
                stack.append((what, name, begins, at, deep, bases))
                if what != "values":
                    begins = at + 1
                deep = 0
            elif stack:
                what, name, begun, opened, deep, bases = stack.pop()
                if what == "values":
                    continue  # `: _a{1}, _b{2} {`: what belongs to the head of a function goes on
                begins = at + 1
                around = [s[1] for s in stack if s[0] in ("space", "kind") and s[1]]
                if what == "kind":
                    row = self.row(file, begun + len(bare[begun:opened]) - len(bare[begun:opened].lstrip()))
                    self.kinds.setdefault(name.split("::")[-1], []).append(Kind("::".join([*around, name]), file, row, bases, opened, at))
                elif what == "function":
                    first = begun + len(bare[begun:opened]) - len(bare[begun:opened].lstrip())
                    self.functions.append(Function("::".join([*around, name]), file, self.row(file, bare.find(name.split("::")[-1], first, opened)), first, opened, at,
                                                   " ".join(self.text[file][first:opened].split())))

    @staticmethod
    def _what(head, deep, stack):
        if deep or any(s[0] in ("function", "block") for s in stack):
            m = _KIND.search(head) if not deep and "(" not in head.split("struct")[-1].split("class")[-1] else None
            return ("kind", m[1], Text._bases(m[2])) if m else ("block", "", ())
        text = re.sub(r"\[\[[^\]]*\]\]", " ", head)
        m = re.search(r"\bnamespace\b\s*([\w:]*)\s*$", text)
        if m or re.search(r"\bextern\s*$", text):
            return "space", m[1] if m else "", ()
        if re.search(r"\benum\b[^()]*$", text):
            return "block", "", ()
        f = next((f for f in _FUNCTION.finditer(text) if f[1].split("::")[-1] not in _NOT_ONE and not re.search(r"\b(?:alignas|decltype|requires|noexcept)\s*\([^)]*$", text[:f.start()])), None)
        m = _KIND.search(text)
        if m and (not f or m.start() < f.start() and ")" not in text[m.end(1):]):
            return "kind", m[1], Text._bases(m[2])
        if not f or re.search(r"(?<![=!<>+*/|&^-])=(?!=)", text[:f.start()].split("operator")[0]):
            return "block", "", ()
        after = text[f.end():]
        # `: _a{1} {`: a word or a > right before the bracket, in the list behind the colon, begins a value and not the function.
        if re.search(r"\)[\w\s]*:(?!:)", after) and re.search(r"[\w>]$", text) and not re.search(r"\b(?:const|override|noexcept|final|mutable|try)$", text):
            return "values", "", ()
        return "function", re.sub(r"\s+", "", f[1]) if "operator" not in f[1] else f[1], ()

    @staticmethod
    def _bases(words):
        out, deep, now = [], 0, ""
        for c in (words or "") + ",":
            deep += (c in "<(") - (c in ">)")
            if c == "," and deep == 0:
                b = re.sub(r"<.*", "", re.sub(r"\b(public|private|protected|virtual)\b", "", now), flags=re.S).strip()
                if b:
                    out.append(b)
                now = ""
            else:
                now += c
        return tuple(out)

    # ---- what is asked of it ----

    def around(self, file, at):
        """The function in which this place is, the innermost, or None."""
        return max((f for f in self._in.get(file, ()) if f.first <= at <= f.end), key=lambda f: f.start, default=None)

    def named(self, name):
        """The functions of this name: all of it, or how it ends."""
        want = name.split("(")[0]
        return [f for f in self.functions if f.name == want or f.name.endswith("::" + want)]

    def calls(self, word):
        """[(file, place)] where `word(` stands and is no function's own head."""
        out = []
        heads = {(f.file, f.row) for f in self.functions if f.name.split("::")[-1] == word}
        for file, bare in self.bare.items():
            for m in re.finditer(r"(?<![\w~])%s\s*(?:<[^;(){}]*>)?\s*\(" % re.escape(word), bare):
                row = self.row(file, m.start())
                if (file, row) in heads and re.search(r"[\w&*>]\s+(?:[\w<>]+::)*$|^\s*(?:[\w<>]+::)*$", bare[bare.rfind("\n", 0, m.start()) + 1:m.start()]):
                    continue
                before = bare[:m.start()].rstrip()[-24:]
                if re.search(r"(?:\b(?:void|bool|int|double|float|auto|char|string|size_t)|[&*])$", before) and re.match(r"[^;{]*\)[^;{(]*;", bare[m.end():m.end() + 400]):
                    continue  # it is only said there that there is such a one
                out.append((file, m.start()))
        return out

    def kind(self, name):
        """The kind of this name; of several, the one that is made from something."""
        those = self.kinds.get(name.split("::")[-1], ())
        return max(those, key=lambda k: (k.name.endswith(name), bool(k.bases)), default=None)

    def line_of(self, name):
        """A kind and what it is made from, up to the first."""
        out, todo = [], [name.split("::")[-1]]
        while todo:
            n = todo.pop(0)
            k = self.kind(n)
            if n in out:
                continue
            out.append(n)
            if k:
                todo += [b.split("::")[-1] for b in k.bases]
        return out
