"""objects: what one object file says of its functions. A compiler leaves one for each source, and in it each function names all that it
refers to: other functions, tables, what is kept. Nothing is built or run to read it. Three formats: Windows' (COFF), Linux' (ELF) and the box's (wasm).

`read(path)` gives {"functions": [[name, own, [names], handed]], "tables": {name: [names]}, "kept": [names], "fixed": [names]}, the names as the
compiler writes them: `own` is whether no other file can see it, `handed` whether it seems to call something that it was given, a stored function or a
virtual one, `kept` what can be written to and outlives a call, and `fixed` what is only read, as a table of numbers. `plain` makes the names readable, and `owner` says in which function of the source it was written.
"""
import ctypes
import os
import re
import shutil
import struct
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import system  # noqa: E402

TABLE = ("??_7", "_ZTV")


def read(path):
    with open(path, "rb") as f:
        b = f.read()
    if b[:4] == b"\x7fELF":
        return _elf(b)
    if b[:4] == b"\0asm":
        return _wasm(b)
    if b[:2] == b"\x64\x86" or b[:4] == b"\0\0\xff\xff":
        return _coff(b)
    raise ValueError("%s is no object file that this can read" % path)


class _Found:
    def __init__(self):
        self.functions, self.tables, self.kept, self.fixed = {}, {}, set(), set()

    def refers(self, who, own, to):
        if not to.startswith(("$", "__real@", "__xmm@", "__ymm@", "_TI", "_CT", "??_C@", ".L")):  # a mark within a function, a number, what a thrown thing is, words
            self.functions.setdefault(who, [own, set(), False])[1].add(to)

    def done(self):
        return {"functions": [[n, own, sorted(to), handed] for n, (own, to, handed) in self.functions.items()],
                "tables": {n: [t[at] for at in sorted(t)] for n, t in self.tables.items()}, "kept": sorted(self.kept), "fixed": sorted(self.fixed - self.kept)}


#: A call by way of an address that is looked up as it runs: `call [rax+8]`, `call rax`. It is looked for in the bytes, so it is a likeness and no proof.
_HANDED = re.compile(rb"(?<!\xff)\xff[\x10-\x13\x16\x17\x50-\x57\x90-\x97\xd0-\xd7]")


def _coff(b):
    big = b[:4] == b"\0\0\xff\xff"
    sections, symbols, n, at = (*struct.unpack_from("<III", b, 44), 56) if big else (struct.unpack_from("<H", b, 2)[0], *struct.unpack_from("<II", b, 8), 20)
    size = 20 if big else 18
    strings, form = symbols + n * size, struct.Struct("<IiHBB" if big else "<IhHBB")
    names, starts, own, i = [""] * n, {}, set(), 0
    while i < n:
        o = symbols + i * size
        value, section, _, kind, more = form.unpack_from(b, o + 8)
        if b[o:o + 4] == b"\0\0\0\0":
            q = strings + struct.unpack_from("<I", b, o + 4)[0]
            names[i] = b[q:b.index(b"\0", q)].decode("latin1")
        else:
            names[i] = b[o:o + 8].rstrip(b"\0").decode("latin1")
        if section > 0 and kind in (2, 3) and not (kind == 3 and more) and not names[i].startswith("$"):  # that with more is the section itself, and $ a mark within a function
            starts.setdefault(section, []).append((value, names[i]))
            if kind == 3:
                own.add(names[i])
        i += 1 + more
    out = _Found()
    for s in range(1, sections + 1):
        o = at + (s - 1) * 40
        kind, flags = b[o:o + 8].rstrip(b"\0"), struct.unpack_from("<I", b, o + 36)[0]
        if s not in starts:
            continue
        mine = sorted(starts[s])
        if flags & 0x80000000 and flags & 0xC0 and not kind.startswith((b".CRT", b".rdata")):
            out.kept.update(name for _, name in mine)
        code, table = bool(flags & 0x20), any(name.startswith(TABLE) for _, name in mine)
        if not code and not flags & 0x80000000:
            out.fixed.update(name for _, name in mine if not name.startswith(("??_", "_TI", "_CT", "__real@", "__xmm@")))
        if not code and not table:
            continue
        length, raw, refs = struct.unpack_from("<III", b, o + 16)
        count = struct.unpack_from("<H", b, o + 32)[0]
        if flags & 0x01000000 and count == 0xffff:
            count = struct.unpack_from("<I", b, refs)[0]
        if code:
            for k, (value, name) in enumerate(mine):
                f = out.functions.setdefault(name, [name in own, set(), False])
                f[2] = f[2] or bool(_HANDED.search(b, raw + value, raw + (mine[k + 1][0] if k + 1 < len(mine) else length)))
        for r in range(count):
            va, symbol = struct.unpack_from("<II", b, refs + r * 10)
            who = next((name for value, name in reversed(mine) if value <= va), mine[0][1])
            if code:
                out.refers(who, who in own, names[symbol])
            elif who.startswith(TABLE) and not names[symbol].startswith("??_R"):
                out.tables.setdefault(who, {})[va] = names[symbol]
    return out.done()


def _elf(b):
    at, each, count, strings = struct.unpack_from("<Q", b, 40)[0], *struct.unpack_from("<HHH", b, 58)
    if b[4] != 2 or b[5] != 1:
        raise ValueError("an ELF file of another kind of machine")
    head = [struct.unpack_from("<IIQQQQIIQQ", b, at + i * each) for i in range(count)]  # name, kind, flags, address, offset, size, link, info, align, entry
    word = lambda base, i: b[base + i:b.index(b"\0", base + i)].decode("latin1")  # noqa: E731
    title = [word(head[strings][4], h[0]) for h in head]
    out, symbols, starts = _Found(), [], {}
    for h in head:
        if h[1] == 2:
            for i in range(h[5] // 24):
                name, info, _, section, value, size = struct.unpack_from("<IBBHQQ", b, h[4] + i * 24)
                symbols.append((word(head[h[6]][4], name), info & 15, info >> 4 == 0, section, value, size))
    for name, kind, own, section, value, size in symbols:
        if 0 < section < count and name and kind in (0, 1, 2, 10):
            starts.setdefault(section, []).append((value, size, name, kind, own))
    for section, mine in starts.items():
        mine.sort()
        flags, base = head[section][2], head[section][4]
        if flags & 1 and not flags & 4 and ".rel.ro" not in title[section]:
            out.kept.update(name for _, _, name, kind, _ in mine if kind == 1)
        elif not flags & 4:
            out.fixed.update(name for _, _, name, kind, _ in mine if kind == 1 and not name.startswith("_Z" + "T"))
        if flags & 4:
            begins = {value: name for value, _, name, kind, _ in mine if kind in (2, 10)}
            for value, size, name, kind, own in mine:
                if kind not in (2, 10):
                    continue
                f = out.functions.setdefault(name, [own, set(), False])
                body = b[base + value:base + value + size]
                f[2] = f[2] or bool(_HANDED.search(body))
                for m in re.finditer(rb"[\xe8\xe9]", body[:-4]):  # to one of the same file and section the assembler writes the way itself
                    far, = struct.unpack_from("<i", body, m.end())  # nought where the linker is to fill it in: that one has a row of its own, below
                    to = far and begins.get(value + m.end() + 4 + far)
                    if to and to != name:
                        f[1].add(to)
    for h in head:
        if h[1] != 4 or h[7] not in starts:
            continue
        mine, code = starts[h[7]], head[h[7]][2] & 4
        for i in range(h[5] // 24):
            va, info, add = struct.unpack_from("<QQq", b, h[4] + i * 24)
            name, kind, _, section, value, _ = symbols[info >> 32]
            if kind == 3:  # a place in a section: whoever begins there
                name = next((n for v, _, n, _, _ in starts.get(section, ()) if v in (add, add + 4)), "")
            who = next((m for m in reversed(mine) if m[0] <= va), None)
            if not name or not who:
                continue
            if code:
                out.refers(who[2], who[4], name)
            elif who[2].startswith(TABLE):
                out.tables.setdefault(who[2], {})[va] = name
    return out.done()


def _wasm(b):
    def leb(a):
        r = s = 0
        while True:
            c = b[a]
            a, r, s = a + 1, r | (c & 127) << s, s + 7
            if c < 128:
                return r, a

    def text(a):
        n, a = leb(a)
        return b[a:a + n].decode("utf-8", "replace"), a + n

    def limits(a):
        flag, a = leb(a)
        _, a = leb(a)
        return leb(a)[1] if flag & 1 else a

    at, parts, order = 8, {}, []
    while at < len(b):
        kind = b[at]
        size, at = leb(at + 1)
        name, start = text(at) if kind == 0 else (kind, at)
        parts[name] = (start, at + size)
        order.append(name)
        at += size
    imported, bodies, segments = [], [], []
    if 2 in parts:
        n, a = leb(parts[2][0])
        for _ in range(n):
            _, a = text(a)
            field, a = text(a)
            kind, a = b[a], a + 1
            if kind == 0:
                imported.append(field)
                _, a = leb(a)
            elif kind == 1:
                a = limits(a + 1)
            elif kind == 2:
                a = limits(a)
            elif kind == 3:
                a += 2
            else:
                _, a = leb(a + 1)
    if 10 in parts:
        n, a = leb(parts[10][0])
        for _ in range(n):
            size, inner = leb(a)
            bodies.append((a - parts[10][0], inner + size - parts[10][0]))
            a = inner + size
    if 11 in parts:
        n, a = leb(parts[11][0])
        for _ in range(n):
            flag, a = leb(a)
            if flag == 0:  # where it lies: a number, or a name of the linker's, and an end
                a = leb(a + 1)[1] + 1
            size, a = leb(a)
            segments.append((a - parts[11][0], a + size - parts[11][0]))
            a += size
    symbols, titles = [], []
    if "linking" in parts:
        a, end = parts["linking"]
        _, a = leb(a)
        while a < end:
            kind = b[a]
            size, a = leb(a + 1)
            stop, q = a + size, a
            if kind == 5:
                n, q = leb(q)
                for _ in range(n):
                    name, q = text(q)
                    titles.append(name)
                    _, q = leb(q)
                    _, q = leb(q)
            elif kind == 8:
                n, q = leb(q)
                for _ in range(n):
                    what, q = b[q], q + 1
                    flags, q = leb(q)
                    name, where = "", None
                    if what == 1:
                        name, q = text(q)
                        if not flags & 0x10:
                            segment, q = leb(q)
                            offset, q = leb(q)
                            _, q = leb(q)
                            where = (segment, offset)
                    elif what == 3:
                        _, q = leb(q)
                    else:
                        where, q = leb(q)
                        if not flags & 0x10 or flags & 0x40:
                            name, q = text(q)
                        elif what == 0 and where < len(imported):
                            name = imported[where]
                    symbols.append((what, flags, name, where))
            a = stop
    out = _Found()
    names = {where - len(imported): (name, bool(flags & 2)) for what, flags, name, where in symbols if what == 0 and not flags & 0x10}
    for i in range(len(bodies)):
        name, own = names.get(i, ("", True))
        if name:
            out.functions.setdefault(name, [own, set(), False])
    data = {}
    for what, flags, name, where in symbols:
        if what == 1 and where:
            data.setdefault(where[0], []).append((where[1], name))
            if where[0] < len(titles) and titles[where[0]].startswith((".data", ".bss", ".tdata", ".tbss")) and ".rel.ro" not in titles[where[0]]:
                out.kept.add(name)
            elif not name.startswith(("_ZT", ".L")):
                out.fixed.add(name)

    def refers(part):
        a = parts[part][0]
        _, a = leb(a)
        n, a = leb(a)
        for _ in range(n):
            kind, a = b[a], a + 1
            va, a = leb(a)
            index, a = leb(a)
            if kind in (3, 4, 5, 8, 9, 11, 14, 15, 16, 17, 21, 22, 23, 25):  # these have a number behind them that is added
                _, a = leb(a)
            yield kind, va, index

    if "reloc.CODE" in parts:
        i = 0
        for kind, va, index in refers("reloc.CODE"):
            while i + 1 < len(bodies) and va >= bodies[i][1]:
                i += 1
            name, own = names.get(i, ("", True))
            if not name:
                continue
            if kind == 6:  # it says of which form that is what it calls, and not which it is
                out.functions[name][2] = True
            elif index < len(symbols) and symbols[index][0] in (0, 1) and symbols[index][2]:
                out.refers(name, own, symbols[index][2])
    if "reloc.DATA" in parts:
        for kind, va, index in refers("reloc.DATA"):
            segment = next((i for i, (x, y) in enumerate(segments) if x <= va < y), None)
            who = segment is not None and next((name for offset, name in sorted(data.get(segment, ()), reverse=True) if segments[segment][0] + offset <= va), "")
            if who and who.startswith(TABLE) and index < len(symbols) and symbols[index][2]:
                out.tables.setdefault(who, {})[va] = symbols[index][2]
    return out.done()


# ---- their names ----

def _windows(names):
    help_ = ctypes.WinDLL("dbghelp")
    room, out = ctypes.create_string_buffer(16384), {}
    for n in names:
        # Of one that takes a message it is kept which one, as they often all have one name: `on`.
        how = 0x1000 if not n.startswith("?on@") and "@msg@" not in n else 0x80 | 0x2 | 0x4 | 0x200 | 0x100
        whole = re.sub(r"^__catch\$(.*)\$\d+$", r"\1", n)  # what a function does when something was thrown is a piece of it
        said = lambda how: room.value.decode("latin1") if help_.UnDecorateSymbolName(whole.encode("latin1"), room, len(room), how) else n  # noqa: E731, B023 - used at once
        out[n] = said(how)
        if how != 0x1000 and "(" not in out[n]:  # no function, and then its type stands before it
            out[n] = said(0x1000)
    return out


def filter_of(tools=()):
    """The program that reads the names that GCC and Clang write, or nothing."""
    for folder in tools:
        for name in ("llvm-cxxfilt", "c++filt"):
            if os.path.isfile(os.path.join(folder, system.program(name))):
                return os.path.join(folder, system.program(name))
    return shutil.which("c++filt") or shutil.which("llvm-cxxfilt")


def plain(names, tools=()):
    """{as the compiler writes it: as a person reads it}. `tools`: folders where a program for it may be. One that nothing here can read stays as it is."""
    names = set(names)
    theirs = sorted(n for n in names if n.startswith(("?", "__catch$?")))
    ours = sorted(n for n in names if n.startswith("_Z"))
    out = {n: n for n in names}
    if theirs and system.WINDOWS:
        out.update(_windows(theirs))
    program = filter_of(tools) if ours else None
    if program:
        takes = {n for n in ours if "2onE" in n or "3msg" in n}  # a message, as above
        for some, how in (([n for n in ours if n not in takes], ["-p"]), ([n for n in ours if n in takes], [])):
            if some:
                r = subprocess.run([program, *how], input="\n".join(some) + "\n", capture_output=True, text=True, encoding="utf-8", errors="replace", **system.NO_WINDOW)
                read_ = r.stdout.splitlines()
                if r.returncode == 0 and len(read_) == len(some):
                    out.update(zip(some, read_))
    return out


def _closing(n, i):
    """Where the quote that opens at `i` is closed: Windows' names open with ` and close with '."""
    deep = 0
    for k in range(i, len(n)):
        deep += (n[k] == "`") - (n[k] == "'")
        if deep == 0:
            return k
    return -1


def _opening(n, i):
    deep = 0
    for k in range(i, -1, -1):
        deep += (n[k] == "'") - (n[k] == "`")
        if deep == 0:
            return k
    return -1


_OPERATOR = re.compile(r"operator(?:<=>|<<=|>>=|->\*?|<<|>>|<=|>=|<|>|\(\))")


def without_lists(n):
    """`zen::Layout::add<zen::Text>` as `zen::Layout::add`: what it is made for is one function in the source."""
    out, deep, i = [], 0, 0
    while i < len(n):
        m = _OPERATOR.match(n, i)
        if m:
            if deep == 0:
                out.append(m[0])
            i = m.end()
            continue
        c = n[i]
        if c == "<":
            deep += 1
        elif c == ">":
            deep -= deep > 0
        elif deep == 0:
            out.append(c)
        i += 1
    return "".join(out)


def _given(n):
    """`zen::Screen::on(struct zen::msg::WindowWays const &,...)` as `zen::Screen::on(zen::msg::WindowWays)`; without what is given for any other."""
    deep = 0
    for i, c in enumerate(n):
        m = _OPERATOR.match(n, i)
        if m and m[0] == "operator()" and deep == 0:
            return n[:m.end()]
        deep += (c in "<") - (c in ">")
        if c == "(" and deep == 0 and not n.startswith("(anonymous", i):
            first = re.split(r",|\)", n[i + 1:], maxsplit=1)[0]
            name = re.sub(r"\b(struct|class|enum|const)\b|[&*]|__ptr64", "", without_lists(first)).strip()
            return "%s(%s)" % (n[:i], name) if name and (n[:i].endswith("::on") or "msg::" in first) else n[:i]
    return n


_WRITTEN_IN = re.compile(r"::(?:'lambda|\{lambda|\$_)")


def made_for(n):
    """Whose nameless function this one of a library was made for, `zen::Live::Live<`Garden::Garden'::`2'::<lambda_1> >`, or nothing. The compiler may
    have put that function into it, and then it names what its writer calls."""
    if n.startswith("std::") or "<lambda_" not in n and not _WRITTEN_IN.search(n):
        return ""
    writer = owner("std::" + n)[0]
    return writer if writer != owner(n)[0] else ""


def thing(n):
    """The name of what is kept: a `static` in a function has that function's name with it."""
    m = re.match(r"^(`.*'|.*\))::([\w$]+)$", n)
    return "%s, in %s" % (m[2], owner(n)[0]) if m and owner(n)[0] and not n.startswith("(anonymous") else owner(n)[0]


def owner(n):
    """(the function of the source in which this was written, whether this is no more than a piece of it): a function without a name of its own is its
    writer's, and so is what the library makes to carry it about. No name where nobody can say."""
    piece, n = False, re.sub(r"\[abi:\w+\]| \[clone [^\]]*\]", "", n)  # a mark of the library's, and a copy that GCC made of it for one of its uses
    i = n.find("`")
    if i > 0 and n[i - 1] == " " and not n.startswith(("dynamic ", "guard ", "vtable ")):  # the type of what stands in a function, before that function's name
        n = n[i:]
    for _ in range(40):
        if n.startswith("`") and not n.startswith("`anonymous namespace'"):
            end = _closing(n, 0)
            if end < 0:
                return "", True
            n, piece = n[1:end], True
            continue
        i = n.find("<lambda_")
        m = None if i >= 0 else _WRITTEN_IN.search(n)
        if i < 0 and not m:
            break
        k = i if i >= 0 else m.start()
        inside = n.count("<", 0, k) > n.count(">", 0, k)
        if inside and not n.startswith("std::"):
            n = without_lists(n)
            continue
        if i >= 0:  # `F'::`2'::<lambda_1>
            end, piece = n.rfind("'", 0, i), True
            if end < 0:
                return "", True
            start = _opening(n, end)
            if re.fullmatch(r"`\d+'", n[start:end + 1]):  # which of its blocks
                end = n.rfind("'", 0, start)
                start = _opening(n, end) if end >= 0 else -1
            if start < 0 or n[start:end + 1] == "`anonymous namespace'":
                return "", True
            n = n[start + 1:end]
        else:
            deep, start, piece = 0, 0, True
            for q in range(k - 1, -1, -1):
                deep += (n[q] in ")>") - (n[q] in "(<")
                if deep < 0 or deep == 0 and n[q] == ",":
                    start = q + 1
                    break
            n = n[start:k].strip()
    n = n.replace("`anonymous namespace'::", "").replace("(anonymous namespace)::", "").replace("std::__1::", "std::").replace("std::__2::", "std::")
    sent = re.match(r"(loom::(?:Mail::\w+|Bus::\w+|to_value))<(?:struct |class )?([\w:]+)", n)
    if sent:  # what is sent is a message of its own for each
        return "%s<%s>" % sent.groups(), piece
    if not n.startswith(("std::", "loom::WeaveBase<")):
        n = without_lists(n) if "(" not in n else _given(without_lists(n))
    n = re.sub(r"(\w+)::`(?:scalar|vector) deleting destructor'$", r"\1::~\1", n)
    return re.sub(r"\bconst$", "", n).strip(), piece
