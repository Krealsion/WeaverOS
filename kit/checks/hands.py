"""hands: six things that a person does with a hand, done by three that are as clumsy as real ones: a click on a command in a letter,
a place pulled to another by its title, a small sign in a title, a menu, a word typed right behind the key that opens where it
goes, a double click. What each hand is to go for it reads from the picture (hand.py); what came of it is asked from the terminal,
which is for this check to know and not for the hand. For terminal/hands, title, editor, show_place and window. On a desktop that
is not shown.

A hand that misses is no fault of WeaverOS's, and is said. One is it when the button went down and up on the thing itself, as a
person sees it, and nothing came of it; or when what was typed is not there.

    python weaveros.py test --only hands.twice --show              three rounds by each hand
    WEAVEROS_HANDS=unsure WEAVEROS_HAND_SEEDS=1-20                 which hands, and which rounds
    WEAVEROS_HAND_OTHER={"slip":[0,0]}                             the same rounds by a hand that differs in that alone
    WEAVEROS_HAND_KEEP=<folder>                                    a row for each round, and of one that went wrong its tape and a picture
"""
CHECK = {"seconds": 90, "limit": 1500, "needs": ["desk", "eyes"], "parts": {"itself": {"needs": ["nothing"], "limit": 120}, "covered": {"seconds": 40, "limit": 300}, "word": {}, "pull": {}, "sign": {}, "menu": {}, "behind": {}, "twice": {}}}

import json
import math
import os
import random
import statistics
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import hand  # noqa: E402
import own  # noqa: E402
from hand import PERSONS, Hand, inside  # noqa: E402


# ---- the hand itself, on paper ----

class Paper:
    """Where a hand of the check below moves: no window, and a clock that goes on as it says."""

    def __init__(self):
        self.now, self.did = 0.0, []

    def size(self):
        return 1920, 1080

    def does(self, *what):
        self.did.append((round(self.now * 1000), *what))

    def perf_counter(self):
        return self.now

    monotonic = perf_counter

    def sleep(self, seconds):
        self.now += max(0.0, seconds)

    def still(self, spot):
        return True


def on_paper(who, seed, **other):
    paper = Paper()
    hand.time = paper  # its clock
    return Hand(None, who, seed, body=paper, eyes=paper, **other), paper


def a_line(points):
    """The straight line nearest to them: where it begins, and how it rises."""
    xs, ys = [p[0] for p in points], [p[1] for p in points]
    mx, my = statistics.fmean(xs), statistics.fmean(ys)
    rise = sum((x - mx) * (y - my) for x, y in points) / sum((x - mx) ** 2 for x in xs)
    return my - rise * mx, rise


def itself():
    """Whether it is as strict as it says: what comes out is measured, and set beside what the sources measured in people."""
    c, dice = own.Check(), random.Random(1)
    near = lambda is_, want, by: abs(is_ - want) <= by  # noqa: E731

    def acts(h):
        h.clicks(hand.Spot("a", (300, 300, 40, 12))), h.pulls(hand.Spot("b", (900, 100, 90, 14)), (200, 800, 200, 100)), h.types("Is the river up?", behind=("f", "ctrl"))
        return h.tape
    for who in PERSONS:
        a, b, other = acts(on_paper(who, 3)[0]), acts(on_paper(who, 3)[0]), acts(on_paper(who, 4)[0])
        c.that("%s: one seed gives one and the same, to the millisecond" % who, a == b and len(a) > 40, (len(a), len(b)))
        c.that("%s: and another seed something else" % who, a != other or who == "perfect")
        again, paper = on_paper(who, 99)
        again.play(a)
        c.that("%s: a tape sends the same at the same moments" % who, [tuple(e[1:]) for e in a] == [e[1:] for e in paper.did] and all(abs(x[0] - y[0]) < 2 for x, y in zip(a, paper.did)), (a[:3], paper.did[:3]))

    for who, (a, b), beside, dragged in (("steady", (-107, 223), 0.035, 0.108), ("hurried", (-60, 170), 0.10, 0.17), ("unsure", (60, 417), None, None)):
        ways, on, slipped, quick, first, straight = [], [], [], [], [], []
        for i in range(1500):
            h, paper = on_paper(who, i)
            size, far, turn = dice.choice((12, 16, 24, 40)), dice.uniform(60, 700), dice.uniform(0, 6.28)
            x, y = h.at[0] + far * math.cos(turn), h.at[1] + far * math.sin(turn)
            began = h.at
            shakes = hand.Shakes(random.Random(i), h.who)
            path, _ = h._go(random.Random(i), (x - size / 2, y - size / 2, size, size))
            assert shakes
            ways.append((math.log2(far / size + 1), path[-1][0]))
            gone = [math.dist(began, p[1:]) for p in path]
            speeds = [(math.dist(p[1:], q[1:]) / (q[0] - p[0]), q[0] / path[-1][0]) for p, q in zip(path, path[1:]) if q[0] > p[0]]
            quick.append(max(speeds)[1])
            straight.append(max(gone) / far)
            did = h.clicks(hand.Spot("it", (x - size / 2, y - size / 2, size, size)))
            on.append(did.on), slipped.append(did.slip)
        begins, rises = a_line(ways)
        c.that("%s: the time of a way is %d + %d ms for each bit of how hard it is" % (who, a, b), near(rises, b, b * 0.12) and near(begins, a, 60), (round(begins), round(rises)))
        c.that("%s: it is quickest in the first half" % who, 0.1 < statistics.median(quick) < 0.5, statistics.median(quick))
        missed = 1 - sum(on) / len(on)
        if beside:
            c.that("%s: %.1f of 100 presses are beside the target" % (who, 100 * beside), near(missed, beside, 0.02), missed)
        else:
            c.that("%s: more of them are beside a small target than of a steady one" % who, 0.05 < missed < 0.35, missed)
        print("        %s: beside %.1f %%, slip median %.1f, over 4 pixels %.1f %%, over 9 %.1f %%, over 25 %.1f %%" % (who, 100 * missed, statistics.median(slipped), *[100 * sum(s > n for s in slipped) / len(slipped) for n in (4, 9, 25)]))
        if dragged:
            rng = random.Random(5)
            off = sum(not inside((0, 0, 60, 60), hand.ends(rng, PERSONS[who], (0, 0, 60, 60), True)) for _ in range(4000)) / 4000
            c.that("%s: of what is dragged %.1f of 100 end beside" % (who, 100 * dragged), near(off, dragged, 0.02), off)
    slip_off = [s for i in range(6000) if (s := math.hypot(*hand.slips(random.Random(i), PERSONS["unsure"]))) > 6]
    c.that("unsure: who slips off something does it by 9 pixels in the middle, 12 on average, and seldom by over 25", near(statistics.median(slip_off), 9, 2) and near(statistics.fmean(slip_off), 12, 2.5) and sum(s > 25 for s in slip_off) < 0.1 * len(slip_off),
           (statistics.median(slip_off), statistics.fmean(slip_off), sum(s > 25 for s in slip_off) / len(slip_off)))

    # What nobody told it, and what comes of the times alone: how many keys go down before the last is up.
    text = "the river is up and the mill turns again as it did in the spring of that year before anybody had come to look at it "
    for who, gap, over, back in (("steady", 239, 0.25, 0.063), ("hurried", 122, 0.50, None), ("unsure", 481, 0.08, None)):
        gaps, overlaps, rolled, presses, backs = [], [], 0, 0, 0
        for i in range(40):
            h, paper = on_paper(who, i)
            d = h.types(text)
            c.that("%s: what stands there in the end is what it meant" % who, d.typed == d.meant == text, (d.meant, d.typed)) if i == 0 else None
            down, last, over_since = set(), None, None
            for t, _, key, on_ in paper.did:
                if key == "shift":
                    continue
                if on_:
                    presses, rolled, backs = presses + 1, rolled + bool(down), backs + (key == "back")
                    over_since = t if down else None
                    gaps += [t - last] if last is not None else []
                    last = t
                    down.add(key)
                else:
                    down.discard(key)
                    if over_since is not None and down:
                        overlaps, over_since = [*overlaps, t - over_since], None
        c.that("%s: %d ms from key to key" % (who, gap), near(statistics.fmean(gaps), gap, gap * 0.12), statistics.fmean(gaps))
        c.that("%s: about %d of 100 keys go down before the last is up" % (who, 100 * over), near(rolled / presses, over, 0.06), rolled / presses)
        c.that("%s: and then two are down for some 30 ms, which nobody told it" % who, near(statistics.fmean(overlaps), 32, 18), statistics.fmean(overlaps))
        if back:
            c.that("%s: and %.1f of 100 are Backspace" % (who, 100 * back), near(backs / presses, back, 0.025), backs / presses)
    for who, apart_ in (("hurried", 152), ("unsure", 233)):
        all_ = [on_paper(who, i)[0].clicks(hand.Spot("it", (500, 500, 60, 14)), times=2).apart for i in range(600)]
        good = [a for a in all_ if a < 550]
        c.that("%s: a double click that is one has %d ms from press to press" % (who, apart_), near(statistics.fmean(good), apart_, 35), statistics.fmean(good))
    return c.done()


# ---- the six ----

def rounds():
    said = os.environ.get("WEAVEROS_HAND_SEEDS") or "1-3"
    a, _, b = said.partition("-")
    return range(int(a), int(b or a) + 1)


def walks():
    """What one hand does twenty times. Each: how it is put right before a round, what the hand does, and whether that came of it."""
    import panels
    from clicks import Clicks
    from terminal import apart, system

    F11 = 68 if system.WINDOWS else "F11"
    Z = 29

    class Walk(Clicks):
        def __init__(self, name):
            super().__init__(name)
            if not system.WINDOWS:  # as large as a screen is: where five places have little room their titles have no signs
                self.desktop.close()
                self.desktop = apart.Desktop(name, size="1920x1080")
                self.t = apart.Seat(self.t.program, self.data, self.home, self.desktop)

        def up(self):
            panels.write_face(self, panels.FIVE, full=True)
            for who, words in (("vision", "Shall I go on with the garden?"), ("ada", "The river is up."), ("vision", "Ask who is here by `who ada`, or have a look with `status`.")):
                self.s.guest("post", "joshua", words, who=who)
            t = self.begin()
            t.key(F11)
            t.until(lambda: t.shows()["full"] and len(t.shows()["places"]) == 5)
            time.sleep(1.2)
            return t

        def soon(self, test, seconds=2.5):
            """Waited for as long as a person would, and no longer on a busy PC: what is late is said by the hand itself."""
            end = time.monotonic() + seconds
            while not (got := test()) and time.monotonic() < end:
                time.sleep(0.03)
            return got

        def calm(self):
            """As it was: no page, no menu, nothing on the line, no change that could be taken back."""
            t = self.t
            for _ in range(12):
                s = t.shows()
                if s["alone"]:
                    t.key(apart.ENTER, apart.ALT)
                elif s["menu"] or self.page_of("shown") or s["block"]:
                    t.key(apart.ESCAPE)
                elif s["line"]:
                    t.clear()
                elif s["back"]:
                    t.key(Z, apart.ALT, apart.SHIFT)
                elif any(x.get("minimised") for x in s["places"]):
                    t.key(Z, apart.ALT, apart.SHIFT)
                elif s["at"] != "you":
                    t.key(apart.ESCAPE)
                else:
                    break
                time.sleep(0.12)
            t.point(960, 480), time.sleep(0.3)

        def place(self, what):
            return next((x for x in self.t.shows()["places"] if x["what"] == what), None)

        def order(self):
            return [(x["what"], [round(n) for n in x.get("box", [])], x.get("minimised")) for x in self.t.shows()["places"]]

    # Where the titles of the upper places stand, and that of Letters: what was done just now is said at the top with the same words, and nobody takes that for a title.
    TITLES, LEFT = (0, 28, 5000, 32), (0, 560, 540, 120)

    def pull(p, h):
        """Agents under Letters, by its title."""
        before = p.order()
        goal = h.eyes.place(h.sees("Letters", within=LEFT))
        title = h.sees("Agents", within=TITLES)
        did = h.pulls(title, (goal[0] + goal[2] * 0.3, goal[1] + goal[3] * 0.80, goal[2] * 0.4, goal[3] * 0.16), "under Letters", says="Agents below Letters")
        under = lambda: (a := p.place("agents")) and (b := p.place("letters")) and abs(a["box"][0] - b["box"][0]) < 3 and a["box"][1] > b["box"][1]  # noqa: E731
        ok = p.soon(under)
        (x, y, w, _), (a, b, c, d) = (next(box for n, box, _ in before if n == of) for of in ("agents", "letters"))
        # Under it is its lowest quarter, as far as no side is nearer.
        left = (b + d - did.up[1]) / d
        under = 0 <= left < 0.25 and left < (did.up[0] - a) / c and left < (a + c - did.up[0]) / c
        return ok, did, inside((x, y, w - 120, 25), did.down), under, "nothing" if p.order() == before else p.t.shows()["back"]

    def sign(p, h, which="Maximise"):
        """The small square in the title of Status."""
        before, true = p.order(), next(s for s in p.place("status")["signs"] if s[0] == which)
        box = (true[1] - true[3] / 2, true[2] - true[4] / 2, true[3], true[4])
        signs = h.eyes.signs(h.sees("Status", last=True, within=(1300, 600, 700, 120)))
        if len(signs) != 4:
            raise hand.Unseen("%d signs in that title, and not 4" % len(signs))
        did = h.clicks(signs[2])
        ok = p.soon(lambda: p.t.shows()["alone"] == "status")
        return ok, did, inside(box, did.down), inside(box, did.up), "nothing" if p.order() == before and not p.t.shows()["alone"] else p.t.shows()["back"] or "another"

    def word(p, h):
        """A click on a command in a letter, which puts it on the line."""
        t = p.t
        spot = h.sees("who ada", last=True, within=h.eyes.place(h.sees("You", within=TITLES)))
        thing = [x for x in t.shows()["things"] if x[4] == "you" and x[1] == "who ada"][-1]
        box = (thing[2] - 31, thing[3] - 8, 62, 16)
        did = h.clicks(spot)
        ok = p.soon(lambda: p.line == "who ada")
        return ok, did, inside(box, did.down), inside(box, did.up), "line: %r" % p.line

    def menu(p, h):
        """The right button on a command in a letter, and `Run it` in what opens."""
        t = p.t
        p.s.guest("post", "joshua", "Once more: `who ada`, or `status`.", who="vision")
        time.sleep(0.5)
        you = h.eyes.place(h.sees("You", within=TITLES))
        spot = h.sees("who ada", last=True, within=you)
        ran = lambda: t.said().count("joshua: who ada")  # noqa: E731
        had = ran()
        first = h.clicks(spot, button=3)
        try:
            run = h.sees("Run it", seconds=2.5, near=first.up, alone=True)
        except hand.Unseen:
            on = any(x[4] == "you" and x[1] == "who ada" and abs(x[2] - first.down[0]) < 31 and abs(x[3] - first.down[1]) < 8 for x in t.shows()["things"])
            return False, first, on, on, "no menu"
        opened = first.when[0]
        row = next((r for r in t.shows()["menu"] if r[0] == "Run it"), None)
        did = h.clicks(run)
        p.margins.append(round(did.when[0] - opened))
        ok = p.soon(lambda: ran() == had + 1)
        on = bool(row) and abs(row[1] - did.down[0]) < 320 and abs(row[2] - did.down[1]) < 16
        off = bool(row) and abs(row[1] - did.up[0]) < 320 and abs(row[2] - did.up[1]) < 16
        return ok, did, on, off, "the menu stays" if t.shows()["menu"] else "line: " + p.line if p.line else "nothing"

    def behind(p, h):
        """Ctrl+F, and at once what is looked for."""
        t = p.t
        did = h.types("river", behind=("f", "ctrl"))
        looks_for = lambda: ((p.page_of("shown") or {"words": "find > nothing opened|"})["words"].split("find > ") + [""])[1].split("|")[0]  # noqa: E731
        true = p.soon(lambda: looks_for() == did.typed and p.line == "")
        # A letter that goes down while Ctrl is not up yet is no letter, in any program: that is the hand's.
        return true and did.typed == "river", did, not true, not true, "it looks for %r, the line has %r, and the keys came to %r" % (looks_for(), p.line, did.typed)

    def twice(p, h):
        """A double click on the title of Letters, which makes it as large as the window."""
        before = p.order()
        did = h.clicks(h.sees("Letters", within=LEFT), times=2)
        ok = p.soon(lambda: p.t.shows()["alone"] == "letters")
        x, y, w, _ = next(b for n, b, _ in before if n == "letters")
        title, (a, b), (c, d) = (x, y, w - 120, 25), did.downs, did.ups
        # What Windows itself takes for a double click: the second press within its time (500 ms, as it is set at first) and within two pixels of the first to each side.
        # Where the pointer was as the button came up has no part in it.
        soon = did.when[2] - did.when[0] <= 500
        did.windows = soon and abs(a[0] - b[0]) <= 2 and abs(a[1] - b[1]) <= 2
        # Slower than that it is two clicks, in any program: that is the hand's.
        return ok, did, soon and inside(title, a) and inside(title, b), inside(title, c) and inside(title, d), "nothing" + ("" if soon else ", and it took %d ms" % (did.when[2] - did.when[0])) if p.order() == before else p.t.shows()["back"]

    def covered(p, t):
        """The hand knows what is on the picture, and no more: beside it, what a check knows that asks the program."""
        p.s.guest("post", "joshua", "Far along in this row there is one more of them: `who grace`.", who="vision"), p.s.guest("post", "joshua", "Then `status`.", who="vision")
        time.sleep(0.8)
        h = Hand(t, "steady", 1)
        inner = h.eyes.place(h.sees("You", within=TITLES))
        p.that("(a command in a row is seen)", h.sees("who grace", within=inner))
        h.clicks(h.sees("status", last=True, within=inner), button=3)
        h.sees("Run it", alone=True)
        knows = [x for x in t.shows()["things"] if x[1] == "who grace"]
        p.that("under a menu it is not seen, and the program says all the same where it is", h.eyes.find("who grace", within=inner) is None and knows, (h.eyes.says(inner)[-300:], knows))
        row, real = h.eyes.find("Copy it", alone=True), h.eyes.still
        h.eyes.still = lambda spot: (t.key(apart.ESCAPE), time.sleep(0.3), real(spot))[-1]  # as it is on its way there
        try:
            did = h.clicks(row)
            p.that("what goes away while the hand is on its way is not pressed", False, did)
        except hand.Unseen:
            p.that("what goes away while the hand is on its way is not pressed", not h.did[-1].downs, h.did[-1])
        h.eyes.still = real
        p.that("and once nothing lies over it, it is seen again", h.sees("who grace", within=inner))
        p.that("what is nowhere is not seen", h.eyes.find("who nobody") is None)

    return Walk, {"covered": covered, "word": word, "pull": pull, "sign": sign, "menu": menu, "behind": behind, "twice": twice}


def tried(name):
    Walk, all_ = walks()
    p, does, keep = Walk("hands-" + name), all_[name], os.environ.get("WEAVEROS_HAND_KEEP")
    other = {k: tuple(v) if isinstance(v, list) else v for k, v in json.loads(os.environ.get("WEAVEROS_HAND_OTHER") or "{}").items()}
    p.margins = []
    try:
        t, eyes = p.up(), None
        if name == "covered":
            does(p, t)
            return p.done()
        for who in (os.environ.get("WEAVEROS_HANDS") or "perfect,steady,hurried,unsure").split(","):
            rows = []
            for seed in rounds() if who != "perfect" else [1]:
                p.calm()
                h = Hand(t, who, seed, eyes=eyes, **(other if who != "perfect" else {}))
                eyes = h.eyes
                try:
                    ok, did, on, off, harm = does(p, h)
                    came = "did it" if ok else "FAULT" if on and off else "slipped" if on else "beside"
                except hand.Unseen as e:
                    ok, did, on, off, harm, came = False, h.did[-1] if h.did else hand.Did("sees nothing"), False, False, str(e), "unseen"
                row = {"task": name, "hand": who, "seed": seed, "came": came, "harm": harm, "late": round(did.late), "did": str(did), "slip": round(did.slip, 1), "apart": round(did.when[2] - did.when[0]) if len(did.when) > 3 else 0,
                       "windows": getattr(did, "windows", None), "downs": did.downs, "ups": did.ups}
                rows.append(row)
                print("        %s %d: %s%s; %s" % (who, seed, came, "" if ok else " (%s)" % harm, did), flush=True)
                if keep:
                    os.makedirs(keep, exist_ok=True)
                    with open(os.path.join(keep, "rounds.jsonl"), "a", encoding="utf-8") as f:
                        f.write(json.dumps(row) + "\n")
                    if not ok:
                        base = os.path.join(keep, "%s-%s-%d" % (name, who, seed))
                        h.keep(base + ".tape.json"), eyes.look().png(base + ".png", [*did.downs, *did.ups])
            count = lambda what: sum(r["came"] == what for r in rows)  # noqa: E731, B023
            print("        %s, %s: %d did it, %d beside, %d slipped off, %d did not see it, %d where nothing came of it" % (name, who, count("did it"), count("beside"), count("slipped"), count("unseen"), count("FAULT")))
            p.that("%s, by a %s hand: whatever it does on the thing itself is done" % (name, who), not count("FAULT") and count("did it"), [(r["seed"], r["harm"], r["did"]) for r in rows if r["came"] == "FAULT"] or "none of them did it")
        if p.margins:
            print("        from the press that opens the menu to the one in it: %s ms" % sorted(p.margins))
    finally:
        p.end()
    return p.done()


if __name__ == "__main__":
    name, _ = own.part(CHECK["parts"])
    sys.exit(itself() if name == "itself" else tried(name))
