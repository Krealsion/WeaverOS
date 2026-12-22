"""test_docs: the MCP's docs line on a checkout of its own, made here (no Loom needed).

    python kit/mcp/test_docs.py
"""

import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, HERE)

import docs  # noqa: E402

GUIDE = """# Making a widget

What stands before the first section.

## Windows

A widget's window may stay above others.

```
# not a heading: inside code
```

### The hotkey

Pressed anywhere, it shows the window.

## Windows

The second section with this heading.

## Keeping things

Saves go in the store.
"""
TALK = """# ada: about windows and the hotkey

The hotkey, the hotkey, windows, windows, windows: said many times, in talk.
"""


def main():
    root = tempfile.mkdtemp(prefix="docs-check-")
    held = failed = 0

    def check(what, ok, said=""):
        nonlocal held, failed
        print(("ok      " if ok else "FAILED  ") + what + ("" if ok else "\n        " +
                                                          str(said).replace("\n", "\n        ")))
        held, failed = held + bool(ok), failed + (not ok)

    def said(line, text=None):
        try:
            return d.said(line, text)
        except docs.DocsSaid as e:
            return "SAID: %s" % e

    try:
        for rel, text in (("docs/guide/making-a-widget.md", GUIDE), ("talk/1200-ada.md", TALK),
                          ("build/stale/README.md", "# built\n"), ("README.md", "# Top\n\nHi.\n")):
            os.makedirs(os.path.dirname(os.path.join(root, rel)) or root, exist_ok=True)
            with open(os.path.join(root, rel), "w", encoding="utf-8") as f:
                f.write(text)
        d = docs.Docs(root)

        out = said("list")
        check("list: the manuals with their titles, not talk, not build folders",
              "making-a-widget.md" in out and "Making a widget" in out and "1200-ada" not in out
              and "built" not in out, out)
        check("list talk: what was said", "1200-ada.md" in said("list talk"), said("list talk"))
        out = said("toc making-a-widget")
        check("toc: headings by level, a code line is not one, a heading said twice is -1",
              "#windows " in out and "#windows-1" in out and "  The hotkey  #the-hotkey" in out
              and "not a heading" not in out, out)
        out = said("read widget#the-hotkey")
        check("read a section, named by its slug, the doc by a piece of its name",
              "Pressed anywhere" in out and "Saves" not in out, out)
        out = said("read making-a-widget#keeping")
        check("a section named by a word of its heading", "Saves go in the store" in out, out)
        out = said("read making-a-widget#windows-1")
        check("the second of two headings alike", "The second section" in out, out)
        check("a section that is not there is said so, with the way to see them",
              "docs toc" in said("read making-a-widget#nothing-here"))
        long = "# Long\n\n" + "\n".join("line %d" % i for i in range(300))
        with open(os.path.join(root, "long.md"), "w", encoding="utf-8") as f:
            f.write(long)
        out = said("read long")
        check("a long doc in pages, with the line for the next",
              "line 117" in out and "line 119" not in out and "from 121" in out, out[-200:])
        check("from N goes on", "line 119" in said("read long from 121"))

        out = said("search hotkey window")
        lines = out.splitlines()
        check("search: the manual's section first, though talk says the words more often",
              lines and lines[0].startswith("docs/guide/making-a-widget.md#the-hotkey"), out)
        check("and talk after it, marked", any("(talk)" in l for l in lines[1:]), out)
        out = said("search teleporter recipes")
        check("a search with no answer says so", "no section says all of" in out, out)
        said("search teleporter recipes")
        out = said("missed")
        check("and is kept, with how often, and flagged when asked again",
              "2  teleporter recipes" in out and "owed here" in out, out)

        out = said("new docs/guide/keeping", "How a piece keeps its things.")
        check("new: a manual made in the checkout, with a title from its name",
              "made" in out and "not committed" in out and
              open(os.path.join(root, "docs/guide/keeping.md")).read().startswith(
                  "# Keeping\n\nHow a piece keeps"), out)
        check("new refuses one that is there", "there already" in said("new README", "x"))
        check("new refuses outside the checkout", "outside" in said("new ../elsewhere", "x"))
        check("new refuses a build folder", "not kept" in said("new build/x", "x"))

        out = said("edit making-a-widget#windows", "Windows stay above others when asked.")
        text = open(os.path.join(root, "docs/guide/making-a-widget.md")).read()
        check("edit: the section's own words, its heading and subsection kept",
              "## Windows\n\nWindows stay above others when asked.\n\n### The hotkey" in text
              and "may stay above" not in text and "Pressed anywhere" in text, text)
        said("append making-a-widget#keeping", "And taken back after a restart.")
        text = open(os.path.join(root, "docs/guide/making-a-widget.md")).read()
        check("append: at the end of the section",
              text.rstrip().endswith("Saves go in the store.\n\nAnd taken back after a restart."),
              text[-120:])
        out = said("add making-a-widget#the-hotkey Hiding it", "Escape puts it away.")
        text = open(os.path.join(root, "docs/guide/making-a-widget.md")).read()
        check("add: a section after that one, at its level",
              "Pressed anywhere, it shows the window.\n\n### Hiding it\n\nEscape puts it away."
              in text and "#hiding-it" in out, text)
        check("and it is found by toc", "#hiding-it" in said("toc making-a-widget"))
        check("writing without words is said so", "as text" in said("edit making-a-widget#windows"))
        check("an unknown verb says the line", "docs [list" in said("frobnicate"))
    finally:
        shutil.rmtree(root, ignore_errors=True)
    print("%d of %d held" % (held, held + failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
