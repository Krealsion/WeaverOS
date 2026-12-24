"""A page of cells, and what is written to a terminal so that it shows it.

Every word that comes onto the page goes through `plain` here, whoever wrote it, so nothing but this file ever says
anything to the terminal but letters. A cell is (letter, ink, paper); inks and papers are names, and `LOOK` says what
each is. No meaning is told by colour alone: what is drawn has a sign or a word for it too.
"""
from .words import cells, cut, plain, wide

# name: (red green blue, one of the sixteen, bold). None is the terminal's own.
LOOK = {
    "": (None, None, False),
    "strong": (None, None, True),
    "dim": ((0x97, 0x9e, 0xa8), 7, False),
    "rule": ((0x56, 0x5e, 0x69), 8, False),
    "head": ((0xe4, 0xe7, 0xeb), 15, True),
    "ask": ((0xff, 0xb8, 0x5c), 11, True),
    "bad": ((0xff, 0x7b, 0x72), 9, True),
    "good": ((0x7e, 0xd8, 0x8f), 10, False),
    "going": ((0x74, 0xb9, 0xff), 12, False),
    "vision": ((0x62, 0xd2, 0xe0), 14, False),
    "you": ((0xd2, 0xb0, 0xff), 13, False),
    "key": ((0xff, 0xd8, 0x80), 11, True),
    "gone": ((0xff, 0x9a, 0x92), 9, False),
    "place": ((0x74, 0xc4, 0xd6), 14, False),
    "picked": ((0x14, 0x18, 0x1e), 0, True),
}
PAPER = {
    "": (None, None),
    "bar": ((0x20, 0x2a, 0x36), 0),
    "chosen": ((0x2b, 0x3b, 0x4f), 4),
    "line": ((0x1b, 0x20, 0x27), 0),
    "sure": ((0x4a, 0x35, 0x12), 0),
    "trouble": ((0x5a, 0x1f, 0x1f), 1),
    "picked": ((0xff, 0xc4, 0x5c), 11),
}
BLANK = (" ", "", "")
MOST_IN_A_ROW = 4000   # letters of a line that are looked at; no row has so many cells


def harmless(words):
    """Words for one row."""
    return plain(words if len(words) <= MOST_IN_A_ROW else words[:MOST_IN_A_ROW] + "\u2026")


class Canvas:
    """A page of so many cells. `hits` are the places that do something when they are clicked."""

    def __init__(self, width, height):
        self.width, self.height = width, height
        self.rows = [[BLANK] * width for _ in range(height)]
        self.hits = []        # (x, y, width, height, what)
        self.words = []       # (x, y, a line that knows which words it shows), for what can be picked in them
        self.cursor = None    # (x, y) where words are typed

    def area(self, x=0, y=0, width=None, height=None):
        return Area(self, x, y, self.width - x if width is None else width, self.height - y if height is None else height)

    def text(self):
        return "\n".join("".join(c[0] for c in row).rstrip() for row in self.rows)


class Area:
    """A part of a page: nothing put into it stands outside it."""

    def __init__(self, page, x, y, width, height):
        self.page = page
        self.x, self.y = max(x, 0), max(y, 0)
        self.width = max(min(x + width, page.width) - self.x, 0)
        self.height = max(min(y + height, page.height) - self.y, 0)

    def part(self, x=0, y=0, width=None, height=None):
        width = self.width - x if width is None else width
        height = self.height - y if height is None else height
        return Area(self.page, self.x + x, self.y + y, min(width, self.width - x), min(height, self.height - y))

    def put(self, x, y, words, ink="", paper=None, most=None):
        """Words at a place, cut to what fits; how many cells they took."""
        if not 0 <= y < self.height or x >= self.width or x < 0:
            return 0
        room = self.width - x if most is None else min(most, self.width - x)
        words = cut(harmless(words), room)
        row, at = self.page.rows[self.y + y], self.x + x
        began = at
        if words and row[at][0] == "":   # the first half of a wide letter would be left alone
            row[at - 1] = (" ",) + row[at - 1][1:]
        for c in words:
            w = 1 if c < "\u0300" else wide(c)
            if w == 0:   # it stands on the letter before
                if at > began:
                    i = at - 1 if row[at - 1][0] else at - 2
                    row[i] = (row[i][0] + c,) + row[i][1:]
                continue
            p = row[at][2] if paper is None else paper
            row[at] = (c, ink, p)
            if w == 2:
                row[at + 1] = ("", ink, p)
            at += w
        if at < len(row) and row[at][0] == "":
            row[at] = (" ",) + row[at][1:]
        return at - began

    def spans(self, x, y, spans, paper=None, most=None):
        """Words of several inks, one after another: [(words, ink)]. The one that does not fit is cut, and nothing of
        those after it stands there."""
        began, room = x, self.width - x if most is None else min(most, self.width - x)
        spans = [s for s in spans if s[0]]
        for i, (words, ink) in enumerate(spans):
            left = room - (x - began)
            if left <= 0:
                break
            words = harmless(words)
            if i + 1 < len(spans) and cells(words) == left:   # there is more, and no room to say so but here
                words = words + "\u2026"
            took = cells(words)
            x += self.put(x, y, words, ink, paper, left)
            if took > left:
                break
        return x - began

    def paint(self, y, paper, x=0, width=None, height=1):
        """Another paper under what stands there."""
        for row in self.page.rows[self.y + max(y, 0):self.y + min(y + height, self.height)]:
            for i in range(self.x + x, self.x + (self.width if width is None else min(x + width, self.width))):
                c, ink, _ = row[i]
                row[i] = (c, ink, paper)

    def clear(self, paper=""):
        for row in self.page.rows[self.y:self.y + self.height]:
            row[self.x:self.x + self.width] = [(" ", "", paper)] * self.width

    def click(self, y, what, x=0, width=None, height=1):
        width = self.width - x if width is None else min(width, self.width - x)
        if width > 0 and 0 <= y < self.height:
            self.page.hits.append((self.x + x, self.y + y, width, min(height, self.height - y), what))

    def cursor(self, x, y):
        if 0 <= x < self.width and 0 <= y < self.height:
            self.page.cursor = (self.x + x, self.y + y)


def hit(page, x, y):
    """What is clicked at a place: what was put there last."""
    for hx, hy, w, h, what in reversed(page.hits):
        if hx <= x < hx + w and hy <= y < hy + h:
            return what
    return None


# ---- to a terminal ---------------------------------------------------------------------------------

def colours_of(env, windows):
    """How many colours a terminal has: "all", "256", "16" or "none", as its surroundings say."""
    if env.get("NO_COLOR"):
        return "none"
    if windows or env.get("COLORTERM", "").lower() in ("truecolor", "24bit"):
        return "all"
    term = env.get("TERM", "")
    return "256" if "256" in term or term.startswith(("xterm", "tmux", "screen")) else "none" if term == "dumb" else "16"


def nearest(rgb):
    """The one of the 256 that is nearest."""
    steps = (0, 95, 135, 175, 215, 255)
    r, g, b = (min(range(6), key=lambda i: abs(steps[i] - v)) for v in rgb)
    grey = max(0, min(23, round((sum(rgb) / 3 - 8) / 10)))
    far = lambda c: sum((a - b) ** 2 for a, b in zip(c, rgb))  # noqa: E731
    return 16 + 36 * r + 6 * g + b if far((steps[r], steps[g], steps[b])) <= far((8 + 10 * grey,) * 3) else 232 + grey


class Pen:
    """Says in a terminal's own words how letters look."""

    def __init__(self, colours="all"):
        self.colours, self.known = colours, {}

    def __call__(self, ink, paper):
        how = self.known.get((ink, paper))
        if how is None:
            how = self.known[ink, paper] = self.made(ink, paper)
        return how

    def made(self, ink, paper):
        rgb, one, bold = LOOK[ink]
        under, one_under = PAPER[paper]
        out = ["0"] + ["1"] * bold
        if self.colours == "none":
            return "\x1b[%sm" % ";".join(out + ["7"] * bool(paper))
        for base, mixed, number in ((38, rgb, one), (48, under, one_under)):
            if mixed is None:
                continue
            if self.colours == "all":
                out.append("%d;2;%d;%d;%d" % (base, *mixed))
            elif self.colours == "256":
                out.append("%d;5;%d" % (base, nearest(mixed)))
            elif number or base == 38:
                out.append(str(base - 8 + number if number < 8 else base + 52 + number - 8))
            else:
                out.append("7" if paper else "49")
        return "\x1b[%sm" % ";".join(out)


class Screen:
    """What stands in a terminal now. It is told only what is another than before, all of it at once, so nothing
    flickers."""

    def __init__(self, write, colours="all", windows=False):
        self.write, self.pen = write, Pen(colours)
        # Marks around what belongs together. Windows' console takes one write as a whole, and hands these marks on before what
        # stands between them, where they are of no use.
        self.marks = ("", "") if windows else ("\x1b[?2026h", "\x1b[?2026l")
        self.shown, self.cursor = None, None

    def forget(self):
        """Something else wrote there: the next page is written whole."""
        self.shown = None

    def show(self, page):
        out, now, pen = [], None, self.pen
        whole = self.shown is None or len(self.shown) != page.height or len(self.shown[0]) != page.width
        if whole:
            out.append("\x1b[m\x1b[2J")
        for y, row in enumerate(page.rows):
            was = [BLANK] * page.width if whole else self.shown[y]
            if row == was:
                continue
            x, at = 0, -1
            while x < page.width:
                if row[x] == was[x]:
                    x += 1
                    continue
                if row[x][0] == "" and x:   # the second half of a wide letter goes with its first
                    x -= 1
                if at != x:
                    if 0 <= at < x and x - at <= 4 and all(row[i] == was[i] and row[i][0].isascii() and row[i][0] and row[i][1:] == now for i in range(at, x)):
                        out.append("".join(row[i][0] for i in range(at, x)))   # shorter than to go there
                    else:
                        out.append("\x1b[%d;%dH" % (y + 1, x + 1))
                letter, ink, paper = row[x]
                if (ink, paper) != now:
                    now = ink, paper
                    out.append(pen(ink, paper))
                out.append(letter)
                at = x + 1 if x + 1 >= page.width or row[x + 1][0] else x + 2
                x = at
                if not letter.isascii() and not "\u2500" <= letter <= "\u25ff":
                    at = -1   # a terminal may take it for wider or narrower than this does
        moved = page.cursor != self.cursor
        if out or moved or whole:
            out.append("\x1b[%d;%dH\x1b[?25h" % (page.cursor[1] + 1, page.cursor[0] + 1) if page.cursor else "\x1b[?25l")
            self.write(self.marks[0] + ("\x1b[?25l" if whole or moved else "") + "".join(out) + "\x1b[m" + self.marks[1])
        self.shown, self.cursor = page.rows, page.cursor
        return len(out)
