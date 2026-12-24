"""Where words are typed: one line that grows, or a page of them."""
from .words import plain, wide


class Line:
    def __init__(self, text="", many=True):
        self.text, self.at, self.many = text, len(text), many
        self.top = 0        # the first of its rows in sight
        self.width = 40     # as it was drawn last; Up and Down go by it

    def set(self, text):
        self.text, self.at = text, len(text)

    def put(self, words):
        words = plain(words, lines=self.many)
        self.text, self.at = self.text[:self.at] + words + self.text[self.at:], self.at + len(words)

    def word(self, by):
        """Where the word before or after begins."""
        i, t = self.at, self.text
        if by < 0:
            while i > 0 and t[i - 1].isspace():
                i -= 1
            while i > 0 and not t[i - 1].isspace():
                i -= 1
        else:
            while i < len(t) and not t[i].isspace():
                i += 1
            while i < len(t) and t[i].isspace():
                i += 1
        return i

    def press(self, key):
        """Whether the key was one of its own."""
        t, i = self.text, self.at
        begin, end = t.rfind("\n", 0, i) + 1, t.find("\n", i)
        end = len(t) if end < 0 else end
        if len(key) == 1:
            self.put(key)
        elif key in ("newline", "alt-enter", "shift-enter", "ctrl-enter") and self.many:
            self.put("\n")
        elif key == "back" and i:
            self.text, self.at = t[:i - 1] + t[i:], i - 1
        elif key == "delete":
            self.text = t[:i] + t[i + 1:]
        elif key == "left":
            self.at = max(i - 1, 0)
        elif key == "right":
            self.at = min(i + 1, len(t))
        elif key in ("ctrl-left", "alt-b", "alt-left"):
            self.at = self.word(-1)
        elif key in ("ctrl-right", "alt-f", "alt-right"):
            self.at = self.word(1)
        elif key in ("home", "ctrl-a"):
            self.at = begin
        elif key in ("end", "ctrl-e"):
            self.at = end
        elif key in ("ctrl-w", "alt-back"):
            j = self.word(-1)
            self.text, self.at = t[:j] + t[i:], j
        elif key == "ctrl-u":
            self.text, self.at = t[:begin] + t[i:], begin
        elif key == "ctrl-k":
            self.text = t[:i] + t[end:]
        elif key in ("up", "down", "pgup", "pgdn"):
            return self.go({"up": -1, "down": 1, "pgup": -10, "pgdn": 10}[key])
        else:
            return False
        return True

    def rows(self, width):
        """[(where it begins in the text, its words)], as they stand in so many cells; a row for the cursor after the last
        letter too. Words are not lost at an end of a row, nor moved: what is typed stays where it was typed."""
        width, out = max(width, 4), []
        begin = 0
        for line in self.text.split("\n"):
            at = 0
            while True:
                n = i = 0
                while at + i < len(line) and n + wide(line[at + i]) <= width - 1:
                    n, i = n + wide(line[at + i]), i + 1
                if at + i >= len(line):
                    out.append((begin + at, line[at:]))
                    break
                space = line.rfind(" ", at, at + i + 1)
                cut = space + 1 if space > at + i // 3 else at + max(i, 1)
                out.append((begin + at, line[at:cut]))
                at = cut
            begin += len(line) + 1
        return out

    def place(self, rows=None):
        """(row, column in letters) of the cursor."""
        rows = rows or self.rows(self.width)
        y = max((i for i, (b, _) in enumerate(rows) if b <= self.at), default=0)
        return y, self.at - rows[y][0]

    def go(self, by):
        rows = self.rows(self.width)
        y, x = self.place(rows)
        if not 0 <= y + by < len(rows) and abs(by) == 1:
            return False
        y = max(0, min(y + by, len(rows) - 1))
        self.at = rows[y][0] + min(x, len(rows[y][1].rstrip("\n")))
        return True

    def draw(self, area, ink="", empty=""):
        """Into an area, its cursor always in sight."""
        self.width = max(area.width, 4)
        rows = self.rows(self.width)
        y, x = self.place(rows)
        self.top = max(min(self.top, y, max(len(rows) - area.height, 0)), y - area.height + 1, 0)
        for i, (_, words) in enumerate(rows[self.top:self.top + area.height]):
            area.put(0, i, words, ink)
        if not self.text and empty:
            area.put(0, 0, empty, "dim")
        area.cursor(sum(map(wide, rows[y][1][:x])), y - self.top)
