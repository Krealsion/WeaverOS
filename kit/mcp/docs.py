"""docs: the checkout's manuals for an agent, through the MCP: listed, found, read, written.

    docs [list [<folder> | talk | reports | wishes | all]]
    docs toc <doc>                         its headings, each with the name to read it by
    docs read <doc>[#<section>] [from N]   a section (or the whole), 120 lines at a time
    docs search <words>                    the sections that say them, best first
    docs missed                            searches that found nothing, most asked first
    docs new <doc> [<title>]               with text: a new manual, the text under its title
    docs edit <doc>#<section>              with text: the section's words, its heading kept
    docs append <doc>#<section>            with text: added at the end of the section
    docs add <doc>#<section> <heading>     with text: a section of its own after that one

A doc is any Markdown file of the checkout, named by its path or by enough of its end to be
the only one (`making-a-game`, `kit/README`). A section is named by its heading's slug as `toc`
gives it, or by words of its heading that only it has. Manuals come first in a search; talk,
reports and wishes after them, as what was said rather than what is so.

Zengine's pages and examples are docs too, where its source is, and are called `zengine/docs/input.md` and
`zengine/examples/garden.cpp`; they are only read. `docs list zengine` lists them.

Writing is in your own checkout, and not committed: commit it as any change of yours. A doc that
is not yours is changed as another's code is.

A search that finds no section with every word is kept (`missed`), with how often it was asked,
so a search asked again and again without an answer is seen: a doc or a section is owed there.
"""

import os
import re

SKIP_DIRS = {".git", ".universes", ".own", ".trial", "node_modules", "third_party", "__pycache__",
             ".vs", "out"}
SAID_FOLDERS = {"talk": 0.5, "reports": 0.4, "wishes": 0.5}  # what was said, not what is so
STOP = {"the", "a", "an", "of", "to", "in", "is", "it", "and", "or", "for", "on", "how", "do", "i",
        "what", "does", "with", "by", "be", "as", "at", "can", "my", "this", "that"}
PAGE = 120


class DocsSaid(Exception):
    """What cannot be done, in words for the asker."""


def slug(heading):
    s = re.sub(r"[`*_~\[\]()<>\"'.,:;!?/\\|{}=+&^%$#@]", "", heading.strip().lower())
    return re.sub(r"\s+", "-", s).strip("-")


def asked_for(text):
    """The words of a search: `buttons` finds `button` as well, as a word is found by how it begins."""
    return [w[:-1] if len(w) > 4 and w.endswith("s") and not w.endswith("ss") else w for w in words_of(text)]


def words_of(text):
    return [w for w in re.findall(r"[a-z0-9_]+", text.lower()) if len(w) > 1 and w not in STOP]


class Section:
    def __init__(self, doc, level, heading, start):
        self.doc, self.level, self.heading, self.start = doc, level, heading, start
        self.end = start  # the line after its last, filled in by Doc
        self.slug = slug(heading) if heading else ""


class Doc:
    """One Markdown file, cut at its headings (not inside fenced code)."""

    def __init__(self, root, rel, file=None):
        self.root, self.rel = root, rel.replace("\\", "/")
        top = self.rel.split("/", 1)[0]
        self.weight = SAID_FOLDERS.get(top, 0.5 if rel.endswith(".cpp") else 1.0)
        self.kind = top if top in SAID_FOLDERS else "manual"
        with open(file or os.path.join(root, rel), encoding="utf-8", errors="replace") as f:
            self.lines = f.read().split("\n")
        self.sections = [Section(self, 0, "", 0)]  # what stands before the first heading
        fenced = False
        for i, line in enumerate(self.lines):
            if line.lstrip().startswith(("```", "~~~")):
                fenced = not fenced
            m = None if fenced else re.match(r"^(#{1,6})\s+(.+?)\s*#*\s*$", line)
            if m:
                self.sections.append(Section(self, len(m.group(1)), m.group(2), i))
        seen = {}
        for s in self.sections[1:]:
            n = seen.get(s.slug, 0)
            seen[s.slug] = n + 1
            if n:
                s.slug = "%s-%d" % (s.slug, n)  # as GitHub names a heading said twice
        for i, s in enumerate(self.sections):
            s.end = len(self.lines)
            for t in self.sections[i + 1:]:
                if s.level == 0 or t.level <= s.level:
                    s.end = t.start
                    break
        if self.sections[0].end == 0:
            self.sections.pop(0)
        self.title = next((s.heading for s in self.sections if s.level), os.path.basename(rel))

    def own_lines(self, s):
        """The section's own body: up to its first subsection."""
        sub = next((t.start for t in self.sections if t.start > s.start and t.start < s.end), s.end)
        return self.lines[s.start + (1 if s.level else 0):sub]

    def section(self, name):
        if not name:
            return None
        want = slug(name)
        exact = [s for s in self.sections if s.slug == want]
        if exact:
            return exact[0]
        ws = words_of(name)
        found = [s for s in self.sections if s.level and ws and
                 all(w in words_of(s.heading) for w in ws)]
        if len(found) == 1:
            return found[0]
        if not found:
            raise DocsSaid("%s has no section '%s': `docs toc %s` says its sections" % (
                self.rel, name, self.rel))
        raise DocsSaid("'%s' is more than one section of %s: %s" % (
            name, self.rel, ", ".join("#" + s.slug for s in found)))


class Docs:
    def __init__(self, checkout, missed_file=None, zengine=""):
        """missed_file: where searches that found nothing are counted, one for every agent (the
        MCP gives the shared session's `docs-missed.txt`); by default the checkout's own. zengine: the
        folder with its source, when it is here."""
        self.root, self.zengine = os.path.abspath(checkout), zengine
        self.missed_file = missed_file or os.path.join(self.root, ".docs-missed.txt")

    # ---- finding ---------------------------------------------------------------------------

    def paths(self):
        out = []
        for dirpath, dirs, files in os.walk(self.root):
            dirs[:] = sorted(d for d in dirs if d not in SKIP_DIRS and not d.startswith("build"))
            if dirpath == self.root and not os.path.exists(os.path.join(dirpath, "CMakeLists.txt")):
                dirs[:] = [d for d in dirs if d not in ("source", "tools", "licences")]  # handed out: the same pages once more, and others'
            for f in sorted(files):
                if f.lower().endswith(".md"):
                    out.append(os.path.relpath(os.path.join(dirpath, f), self.root)
                               .replace("\\", "/"))
        for folder in ("docs", "docs/reference", "examples", "games", "starter") if self.zengine else ():
            files = sorted(os.listdir(os.path.join(self.zengine, folder))) if os.path.isdir(os.path.join(self.zengine, folder)) else []
            out += ["zengine/%s/%s" % (folder, f) for f in files if f.endswith((".md", ".cpp")) and not f.startswith("test_")]
        return out

    def _open(self, rel):
        return Doc(self.root, rel, os.path.join(self.zengine, rel[len("zengine/"):]) if self.zengine and rel.startswith("zengine/") else None)

    def doc(self, name):
        name = name.strip().replace("\\", "/").lstrip("./")
        if not name:
            raise DocsSaid("name a doc: its path, or enough of its end (`docs list` says them)")
        paths = self.paths()
        bare = name[:-3] if name.lower().endswith(".md") else name
        for test in (lambda p: p.lower() == name.lower() or p.lower() == bare.lower() + ".md",
                     lambda p: p.lower().endswith("/" + bare.lower() + ".md"),
                     lambda p: bare.lower() in p.lower()):
            found = [p for p in paths if test(p)]
            if len(found) == 1:
                return self._open(found[0])
            if len(found) > 1 and test is not None:
                manuals = [p for p in found if p.split("/", 1)[0] not in SAID_FOLDERS]
                manuals = [p for p in manuals if not p.startswith("zengine/")] or manuals
                if len(manuals) == 1:
                    return self._open(manuals[0])
                raise DocsSaid("'%s' is more than one doc: %s" % (name, ", ".join(found[:12])))
        raise DocsSaid(NO_ZENGINE if name.lower().startswith("zengine") else "no doc called '%s': `docs list` says them, `docs search` finds them" % name)

    def _target(self, name):
        doc_name, _, sec = name.partition("#")
        d = self.doc(doc_name)
        return d, d.section(sec) if sec else None

    # ---- reading ---------------------------------------------------------------------------

    def list(self, which=""):
        which = which.strip().strip("/")
        rows = []
        for p in self.paths():
            top = p.split("/", 1)[0]
            said = top in SAID_FOLDERS
            if which == "all" or (which and (p.startswith(which + "/") or top == which)) or \
                    (not which and not said and top != "zengine"):
                rows.append(p)
        if not rows:
            raise DocsSaid(NO_ZENGINE if which.split("/")[0] == "zengine" else "no docs in '%s'" % which)
        out, last = [], None
        for p in rows:
            folder = os.path.dirname(p) or "."
            if folder != last:
                out.append(folder + "/")
                last = folder
            try:
                title = self._open(p).title
            except OSError:
                title = "?"
            out.append("  %-34s %s" % (os.path.basename(p), title))
        if not which:
            out.append("(manuals only; `docs list talk|reports|wishes|all` for what was said%s)" % ("; `docs list zengine` for its pages and examples" if self.zengine else ""))
        return "\n".join(out)

    def toc(self, name):
        d = self.doc(name)
        out = ["%s: %s (%d lines)" % (d.rel, d.title, len(d.lines))]
        for s in d.sections:
            if s.level:
                out.append("%s%s  #%s  (%d lines)" % ("  " * (s.level - 1), s.heading, s.slug,
                                                       s.end - s.start))
        return "\n".join(out)

    def read(self, rest):
        m = re.match(r"^(\S+)(?:\s+from\s+(\d+))?\s*$", rest.strip())
        if not m:
            raise DocsSaid("docs read <doc>[#<section>] [from N]")
        d, s = self._target(m.group(1))
        start, end = (s.start, s.end) if s else (0, len(d.lines))
        first = start + (int(m.group(2)) - 1 if m.group(2) else 0)
        shown = d.lines[first:min(end, first + PAGE)]
        out = ["%s%s, lines %d to %d of %d" % (d.rel, "#" + s.slug if s else "", first + 1,
                                               first + len(shown), len(d.lines))] + shown
        if first + PAGE < end:
            out.append("(more: docs read %s%s from %d)" % (d.rel, "#" + s.slug if s else "",
                                                          first - start + PAGE + 1))
        return "\n".join(out).rstrip()

    def search(self, query, keep_missed=True):
        terms = asked_for(query)
        if not terms:
            raise DocsSaid("docs search <words>")
        scored, partial = [], []
        for p in self.paths():
            try:
                d = self._open(p)
            except OSError:
                continue
            path_words = set(words_of(p))
            for s in d.sections:
                head = words_of(s.heading)
                body_lines = d.own_lines(s)
                body = words_of("\n".join(body_lines))
                score, have = 0.0, 0
                for t in terms:
                    in_head = sum(1 for w in head if w.startswith(t))
                    in_body = sum(1 for w in body if w.startswith(t))
                    in_path = any(w.startswith(t) for w in path_words)
                    if in_head or in_body or in_path:
                        have += 1
                    score += 6 * in_head + min(in_body, 8) + (3 if in_path else 0)
                if not have:
                    continue
                lit = [(sum(t in l.lower() for t in terms), l.strip()) for l in body_lines
                       if l.strip()]
                hit = max(lit, key=lambda r: r[0], default=(0, ""))
                hit = hit[1] if hit[0] else ""
                row = (score * d.weight, d, s, hit)
                (scored if have == len(terms) else partial).append(row)
        out = []
        if not scored:
            if keep_missed:
                self.keep_missed(query)
            out.append("no section says all of: %s (kept, so it is seen: `docs missed`)" %
                       " ".join(terms))
            scored = partial
            if scored:
                out.append("these say some of it:")
        best = sorted(scored, key=lambda r: -r[0])
        manuals = [r for r in best if r[1].kind == "manual"][:6]
        said = [r for r in best if r[1].kind != "manual"][:8 - len(manuals) if manuals else 6]
        for score, d, s, hit in manuals + said:
            out.append("%s%s  %s%s" % (d.rel, "#" + s.slug if s.slug else "", s.heading or d.title,
                                       "" if d.kind == "manual" else "  (%s)" % d.kind))
            if hit:
                out.append("    " + (hit[:110] + "..." if len(hit) > 110 else hit))
        return "\n".join(out)

    # ---- searches that found nothing -------------------------------------------------------

    def keep_missed(self, query):
        q = " ".join(words_of(query))
        counts = dict((q2, n) for n, q2 in self.missed_rows())
        counts[q] = counts.get(q, 0) + 1
        nxt = "%s.%d" % (self.missed_file, os.getpid())
        os.makedirs(os.path.dirname(self.missed_file) or ".", exist_ok=True)
        with open(nxt, "w", encoding="utf-8") as f:
            for q2, n in sorted(counts.items()):
                f.write("%d\t%s\n" % (n, q2))
        os.replace(nxt, self.missed_file)

    def missed_rows(self):
        """[(count, query)], most asked first."""
        try:
            with open(self.missed_file, encoding="utf-8") as f:
                rows = [(int(n), q) for n, q in (l.rstrip("\n").split("\t", 1) for l in f
                                                 if "\t" in l)]
        except (OSError, ValueError):
            return []
        return sorted(rows, key=lambda r: (-r[0], r[1]))

    def missed(self):
        rows = self.missed_rows()
        if not rows:
            return "no search has missed yet"
        return "\n".join("%3d  %s%s" % (n, q, "   <- asked again: a doc or a section is owed here"
                                         if n > 1 else "") for n, q in rows)

    # ---- writing ---------------------------------------------------------------------------

    def _writable(self, rel):
        rel = rel.strip().replace("\\", "/")
        if not rel.lower().endswith(".md"):
            rel += ".md"
        full = os.path.abspath(os.path.join(self.root, rel))
        if os.path.commonpath([full, self.root]) != self.root or ".." in rel.split("/"):
            raise DocsSaid("a doc is written in your own checkout: %s is outside it" % rel)
        if any(part in SKIP_DIRS or part.startswith("build") for part in rel.split("/")[:-1]):
            raise DocsSaid("%s is in a folder docs are not kept in" % rel)
        return rel, full

    def _write(self, d, lines):
        full = os.path.join(self.root, d.rel)
        with open(full, "w", encoding="utf-8", newline="") as f:
            f.write("\n".join(lines))

    @staticmethod
    def _text_lines(text):
        if text is None or not text.strip():
            raise DocsSaid("give the words as text (the send tool's `text`)")
        return text.replace("\r\n", "\n").strip("\n").split("\n")

    def new(self, rest, text):
        parts = rest.strip().split(None, 1)
        if not parts:
            raise DocsSaid("docs new <doc> [<title>], with the words as text")
        rel, full = self._writable(parts[0])
        if os.path.exists(full):
            raise DocsSaid("%s is there already: `docs edit` or `docs append` writes in it" % rel)
        title = parts[1].strip() if len(parts) > 1 else \
            os.path.splitext(os.path.basename(rel))[0].replace("-", " ").capitalize()
        os.makedirs(os.path.dirname(full), exist_ok=True)
        body = self._text_lines(text) if text and text.strip() else []
        with open(full, "w", encoding="utf-8", newline="") as f:
            f.write("\n".join(["# " + title, ""] + body) + "\n")
        return "%s made: # %s, %d lines; %s" % (rel, title, len(body) + 2, NOT_COMMITTED)

    def edit(self, rest, text, how):
        m = re.match(r"^(\S+?)#(\S+)(?:\s+(.+))?$", rest.strip())
        if not m:
            raise DocsSaid("docs %s <doc>#<section>%s, with the words as text" % (
                how, " <heading>" if how == "add" else ""))
        d, s = self._target(m.group(1) + "#" + m.group(2))
        if self.zengine and d.rel.startswith("zengine/"):
            raise DocsSaid("%s is Zengine's, and only read here" % d.rel)
        new = self._text_lines(text)
        body_from = s.start + (1 if s.level else 0)
        own_end = next((t.start for t in d.sections if s.start < t.start < s.end), s.end)
        lines = d.lines
        if how == "edit":
            # The section's own words, up to its first subsection; its heading and subsections
            # stay as they are.
            had = own_end - body_from
            keep_blank = [""] if own_end < len(lines) else []
            lines = lines[:body_from] + ([""] if s.level else []) + new + keep_blank + \
                lines[own_end:]
            said = "%d line(s) became %d" % (had, len(new))
        elif how == "append":
            at = own_end
            while at > body_from and not lines[at - 1].strip():
                at -= 1
            lines = lines[:at] + [""] + new + lines[at:]
            said = "%d line(s) added" % len(new)
        else:  # add: a section after this one (and its subsections), one level below its parent
            heading = (m.group(3) or "").strip()
            if not heading:
                raise DocsSaid("docs add <doc>#<section> <heading>, with the words as text")
            level = max(s.level, 1)
            at = s.end
            block = ["#" * level + " " + heading, ""] + new + [""]
            if at > 0 and lines[at - 1].strip():
                block = [""] + block
            lines = lines[:at] + block + lines[at:]
            said = "a section '%s' (#%s) after #%s" % (heading, slug(heading), s.slug)
        self._write(d, lines)
        return "%s#%s: %s; %s" % (d.rel, s.slug, said, NOT_COMMITTED)

    # ---- one line --------------------------------------------------------------------------

    def said(self, rest, text=None):
        verb, _, more = rest.strip().partition(" ")
        verb = verb or "list"
        if verb == "list":
            return self.list(more)
        if verb == "toc":
            return self.toc(more)
        if verb == "read":
            return self.read(more)
        if verb in ("search", "find"):
            return self.search(more)
        if verb == "missed":
            return self.missed()
        if verb.lower().endswith((".md", ".cpp")):  # `docs AGENTS.md`
            return self.read(rest)
        if verb == "new":
            return self.new(more, text)
        if verb in ("edit", "append", "add"):
            return self.edit(more, text, verb)
        raise DocsSaid("docs [list | toc <doc> | read <doc>[#<section>] | search <words> | missed |"
                       " new <doc> [<title>] | edit|append <doc>#<section> | add <doc>#<section> "
                       "<heading>]: writing takes its words as text")


NOT_COMMITTED = "in your checkout, not committed"
NO_ZENGINE = "Zengine's source is not here, and so neither are its pages. On the web they are at https://github.com/Krealsion/Zengine/tree/main/docs, and `docs read AGENTS.md` has the parts used most"
