"""A hand as a person's is: it goes a way, misses by a little, slips while it presses, types with gaps and with keys that overlap.
It works over the seats of apart.py and apart_linux.py, and it knows what is on the picture and no more: its eyes read the words
that stand there, by the system's own reader of pictures (Windows' own; tesseract on Linux), and the hand aims at them, with a
spread. What is covered, gone or too small it misses, as a person would. Nothing here asks the program what it shows.

    h = Hand(t, "unsure", seed=7)          # or "steady", "hurried", or "perfect", which is what the checks had before
    h.clicks(h.sees("who ada", last=True))
    h.types("river")

All that a hand does comes out of its name and its seed, one act after the other, so that a red run is played again by the same
two words. What was sent, and when, is its `tape`; `play(tape)` sends just that once more, at the same moments, whatever is on the picture.

THREE HANDS. Where a number is from. What has no name behind it is a guess, and says so. What is starred was not read for this: it is
known from elsewhere, or as another cites it.
  way         MT = a + b log2(D/W + 1); for the mouse -107 and 223 ms, while a button is held 135 and 249 (MacKenzie, Sellen,
              Buxton 1991). ISO 9241-9 studies of the mouse agree on 3.7 to 4.9 bits a second (Soukoreff, MacKenzie 2004). A touchpad
              has about six tenths of a mouse's: `Hand(..., touchpad=True)` (guess; such studies have it at 3 or a little less).
  how         one large movement that is quickest near its middle (minimum jerk: Flash, Hogan 1985*), which seldom ends in the
              target, and small ones after it (Meyer and others 1988*). Older people cover 10 to 70 percent less with the first
              (Keates, Trewin 2005*), and take 1.9 times as long for all of it (Hollinworth, Hwang 2008).
  spread      3.5 percent of clicks beside the target, and 10.8 of what is dragged (MacKenzie, Sellen, Buxton 1991).
  slip        while the button is down. Older people who slip off a target do it by 12 pixels, half of them by 9 or less, one in ten by
              25 or more (Moffatt, McGrenere 2007, a pen); between the two presses of a double click that failed they moved 11
              pixels, 6 to 30, and younger ones 18, 8 to 28, less often (Hollinworth, Hwang 2008). How often: guess.
  twice       152 ms from press to press for the younger, 233 for the older; those that failed took 610 to 875 (the same). `steady`
              lies between them: guess.
  tremor      4 to 12 times a second where it is an illness*, 8 to 12 in everybody*. How many pixels: guess.
  press       a key is down for 116 ms (SD 24), 20 less for the quickest (Dhakal, Feit, Kristensson, Oulasvirta 2018, 168,000
              people). A mouse's button: guess, from that.
  keys        239 ms from key to key; 122 for the quickest tenth and 481 for the slowest; the same letter twice 176, 145 and 231. The
              next key goes down before the last is up in 25 percent of all, 50 of the quick ones', 8 of the slow ones'. Wrong
              letters 1.65 percent, left out 0.8, too many 0.67; 6.3 percent of all presses are Backspace (the same). How far the gaps vary
              within one person is not in it: it is taken so that as many keys overlap as in people.
  a look      0.25 s from what is seen to what is done, and the time before a press in which one sees that one is there: guess.
"""
import atexit
import difflib
import json
import math
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from dataclasses import dataclass, field, replace

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
from system import WINDOWS  # noqa: E402


@dataclass(frozen=True)
class Person:
    """Times in milliseconds, ways in pixels."""
    a: float = -107         # the way to a target: MT = a + b log2(D/W + 1)
    b: float = 223
    held_a: float = 135     # and with the button down
    held_b: float = 249
    first: tuple = (0.95, 0.05)   # how much of the way the first movement has, and how far that varies
    aside: float = 0.03     # and how far it ends beside the way
    waits: float = 80       # between one movement and the next
    beside: float = 0.035   # of so many clicks the pointer is beside the target as the button goes down
    held_beside: float = 0.108
    sure: tuple = (150, 40)       # it is there, and sees that it is
    down: tuple = (85, 20)        # how long a button is down
    slip: tuple = (0.5, 0.8)      # median and spread (of the logarithm) of the way while it is
    leaves: float = 0             # so often it is off to what comes next before the button is up
    twice: tuple = (190, 40)      # from press to press
    late_twice: float = 0         # so often it takes 610 to 875
    grips: tuple = (150, 50)      # the button is down, and the hand does not go yet
    drops: float = 0              # so often the finger lets go on the way
    tremor: tuple = (0.3, 9)      # pixels, times a second
    gap: tuple = (239, 0.70)      # from key to key, and how far that varies
    same: float = 176             # the same key once more
    key: tuple = (116, 24)
    wrong: float = 0.031          # of so many letters another comes, none, or one too many
    reacts: tuple = (250, 40)
    looks: bool = True            # before it presses it sees whether what it goes for is still there


PERSONS = {
    "steady": Person(),
    "hurried": Person(a=-60, b=170, held_a=60, held_b=190, first=(1.0, 0.08), aside=0.05, waits=50, beside=0.10, held_beside=0.17, sure=(40, 20), down=(65, 15), slip=(1.0, 0.9), leaves=0.04,
                      twice=(152, 30), grips=(50, 25), drops=0.01, gap=(122, 0.63), same=145, key=(100, 20), wrong=0.035, reacts=(190, 40), looks=False),
    "unsure": Person(a=60, b=417, held_a=300, held_b=466, first=(0.72, 0.13), aside=0.06, waits=180, beside=0.05, held_beside=0.13, sure=(420, 150), down=(140, 45), slip=(2.5, 0.9), twice=(260, 60),
                     late_twice=0.10, grips=(350, 120), drops=0.02, tremor=(1.6, 5.5), gap=(481, 0.75), same=231, key=(125, 30), wrong=0.045, reacts=(450, 120)),
}
PERSONS["perfect"] = None  # five jumps, the very middle, no slip: what the checks do else, to set beside the others

NEAR = {"a": "qsz", "b": "vn", "c": "xv", "d": "sf", "e": "wr", "f": "dg", "g": "fh", "h": "gj", "i": "uo", "j": "hk", "k": "jl", "l": "k", "m": "n", "n": "bm", "o": "ip", "p": "o", "q": "w", "r": "et",
        "s": "ad", "t": "ry", "u": "yi", "v": "cb", "w": "qe", "x": "zc", "y": "tu", "z": "x", " ": "nb"}
SHIFTED = dict(zip("!@#$%^&*()_+{}|:\"~<>?", "1234567890-=[]\\;'`,./"))
NAMED = {"enter": 40, "escape": 41, "back": 42, "tab": 43, "space": 44, "right": 79, "left": 80, "down": 81, "up": 82, "home": 74, "end": 77, "pageup": 75, "pagedown": 78, "ctrl": 224, "shift": 225, "alt": 226,
         **{"f%d" % n: 57 + n for n in range(1, 13)}, **{c: 4 + i for i, c in enumerate("abcdefghijklmnopqrstuvwxyz")}, **{c: 30 + i for i, c in enumerate("1234567890")},
         **{c: 45 + i for i, c in enumerate("-=[]\\")}, **{c: 51 + i for i, c in enumerate(";'`,./")}, " ": 44}  # each key by its number, which both systems' seats know


class Unseen(Exception):
    """What a hand was to go for is not to be seen."""


# ---- what a hand does, as times and places: nothing here sends anything ----

def _some(rng, mean_and_spread, least=8.0):
    return max(least, rng.gauss(*mean_and_spread))


def _spread(share):
    """How many of the target's halves lie within one standard deviation, when so large a share of all falls beside it: of a target
    with two sides, half of it on each."""
    want, lo, hi = 1 - share / 2, 0.0, 6.0
    for _ in range(40):
        mid = (lo + hi) / 2
        lo, hi = (mid, hi) if math.erf(mid / math.sqrt(2)) < want else (lo, mid)
    return lo


def quickest(u):
    """How much of a movement is done after that part of its time: slow, quick, slow, and longer in slowing down."""
    u = min(1.0, max(0.0, u)) ** 0.88
    return u * u * u * (10 - 15 * u + 6 * u * u)


def ends(rng, who, box, held=False):
    """Where in what it sees it will end: about the middle, and beside it as often as its kind does."""
    x, y, w, h = box
    z = _spread(who.held_beside if held else who.beside)
    # In a long word nobody uses all its length.
    return x + w / 2 + rng.gauss(0, min(w, 5 * h) / 2 / z), y + h / 2 + rng.gauss(0, min(h, 5 * w) / 2 / z)


def way(rng, who, at, to, size, held=False, slower=1.0):
    """[(ms, x, y)]: from here to there, as a pointer goes. `size`: how large what it goes for is."""
    far = math.dist(at, to)
    if far < 1:
        return [(0, *to)]
    bits = math.log2(far / max(4.0, min(size)) + 1)
    takes = max(110.0, ((who.held_a + who.held_b * bits) if held else (who.a + who.b * bits)) * rng.lognormvariate(0, 0.13)) * slower
    ways, here, left = [], at, far
    ux, uy = (to[0] - at[0]) / far, (to[1] - at[1]) / far
    if far > 12:
        share, off = max(0.3, rng.gauss(*who.first)), rng.gauss(0, who.aside) * far
        here = (at[0] + ux * far * share - uy * off, at[1] + uy * far * share + ux * off)
        ways.append((at, here))
        while (left := math.dist(here, to)) > max(3.0, min(size) / 2) and len(ways) < 6:
            part = max(0.4, rng.gauss(0.92, 0.12))
            there = (here[0] + (to[0] - here[0]) * part + rng.gauss(0, left * 0.06), here[1] + (to[1] - here[1]) * part + rng.gauss(0, left * 0.06))
            ways.append((here, there))
            here = there
    ways.append((here, to))
    weights = [0.35 + math.log2(1 + math.dist(*each) / 6) for each in ways]
    stops = [max(0.0, rng.gauss(who.waits, who.waits / 3)) * slower for _ in ways[1:]]
    moving = max(takes * 0.55, takes - sum(stops))
    out, t = [], 0.0
    bend = rng.gauss(0, 0.025) * far
    for i, (a, b) in enumerate(ways):
        lasts = moving * weights[i] / sum(weights)
        for k in range(1, max(2, int(lasts / 8)) + 1):  # a mouse says where it is 125 times a second
            u = k / max(2, int(lasts / 8))
            s = quickest(u)
            arc = math.sin(math.pi * u) * bend if i == 0 else 0
            out.append((t + lasts * u, a[0] + (b[0] - a[0]) * s - uy * arc, a[1] + (b[1] - a[1]) * s + ux * arc))
        t += lasts + (stops[i] if i < len(stops) else 0)
    return out


def slips(rng, who):
    """How far, and where to, the pointer goes while the button is down."""
    if rng.random() < who.leaves:
        far = rng.uniform(8, 28)
    else:
        far = who.slip[0] * math.exp(rng.gauss(0, who.slip[1]))
    turn = rng.uniform(0, 2 * math.pi)
    return far * math.cos(turn), far * math.sin(turn)


class Shakes:
    """The tremor of one act: it goes on whether the hand moves or stands."""

    def __init__(self, rng, who):
        self.far, self.often = who.tremor[0] * rng.uniform(0.6, 1.4), who.tremor[1] * rng.uniform(0.85, 1.15)
        self.a, self.b, self.turn = rng.uniform(0, 6.28), rng.uniform(0, 6.28), rng.uniform(0, math.pi)

    def at(self, ms):
        s, c = math.sin(2 * math.pi * self.often * ms / 1000 + self.a), 0.4 * math.sin(2 * math.pi * self.often * 1.07 * ms / 1000 + self.b)
        return self.far * (s * math.cos(self.turn) - c * math.sin(self.turn)), self.far * (s * math.sin(self.turn) + c * math.cos(self.turn))


# ---- the hand ----

@dataclass
class Did:
    """One act: what it was for, where the button went down and up, and whether that was on what it saw."""
    act: str
    of: str = ""
    box: tuple = ()
    down: tuple = ()
    up: tuple = ()
    goal: tuple = ()
    slip: float = 0
    apart: float = 0     # ms from press to press
    late: float = 0      # ms by which something was sent later than it was meant: more than a few, and the seat was not the hand's fault
    meant: str = ""      # the letters it meant to have there, after all its slips
    typed: str = ""      # and those that the keys come to, as they went down and up
    downs: list = field(default_factory=list)
    ups: list = field(default_factory=list)
    when: list = field(default_factory=list)  # each of these, by the clock
    on: bool = False     # the button went down on it
    off: bool = False    # and up on it

    def __str__(self):
        said = "%s %s" % (self.act, self.of)
        if self.down:
            said += ": down at %d,%d, up at %d,%d, of %s" % (*self.down, *self.up, "%d,%d %dx%d" % tuple(self.box) if self.box else "?")
            said += ", %s" % ("on it" if self.on and self.off else "slipped off it" if self.on else "beside it") + ", slip %.0f" % self.slip
        return said + (", %.0f ms apart" % self.apart if self.apart else "") + (", %.0f ms late" % self.late if self.late > 25 else "")


def inside(box, at, more=0):
    return bool(box) and box[0] - more <= at[0] < box[0] + box[2] + more and box[1] - more <= at[1] < box[1] + box[3] + more


class Hand:
    def __init__(self, seat, who="steady", seed=1, touchpad=False, body=None, eyes=None, **other):
        """`other`: what is different in this one, as slip=(0, 0): how one finds out what it was that went wrong."""
        self.name, self.seed = who, seed
        self.who = PERSONS[who]
        if self.who and touchpad:
            self.who = replace(self.who, b=self.who.b * 1.6, held_b=self.who.held_b * 1.6, slip=(self.who.slip[0] * 0.5, self.who.slip[1]))
        if self.who and other:
            self.who = replace(self.who, **other)
        self.body = body or body_of(seat)
        self.eyes = eyes or Eyes(self.body)
        wide, tall = self.body.size()
        self.at = (wide * 0.5, tall * 0.45)  # where the mouse lies as it begins
        self.pixel = tuple(map(round, self.at))
        self.acts, self.tape, self.did, self.began = 0, [], [], time.perf_counter()

    def dice(self):
        """Each act has its own: one that took more of them leaves the next as it would be."""
        self.acts += 1
        return random.Random("%s/%s/%d" % (self.name, self.seed, self.acts))

    # -- the eyes --

    def sees(self, words, seconds=3.0, **where):
        """A spot with these words on the picture, looked for until it is there. Then the hand has seen it, and not before."""
        end, spot = time.monotonic() + seconds, None
        while spot is None and time.monotonic() < end:
            spot = self.eyes.find(words, **where) or self.eyes.closer()
        self.eyes.larger = 0
        if spot is None:
            raise Unseen("'%s' is not to be seen" % words)
        self.thinks(spot.picture)
        return spot

    def opens(self, does, words, seconds=3.0):
        """What it does, and then the row with these words in what comes up at the pointer by that, a menu say: one sees at once that something
        new lies there, and reads it, and nothing beside it."""
        before = self.eyes.look()
        did, end = does(), time.monotonic() + seconds
        while time.monotonic() < end:
            box = self.eyes.came_up(before, self.pixel)
            if box and (spot := self.eyes.find(words, within=box, only=True, alone=True)):
                self.thinks(spot.picture)
                return did, spot
            self.eyes.closer()
        raise Unseen("nothing came up with '%s' in it" % words)

    def thinks(self, picture=None):
        """From what one sees to what one does. The reader of pictures takes as long as eyes do, or longer: that is not waited for twice."""
        rng = self.dice()
        since = picture.at if picture else time.perf_counter()
        time.sleep(max(0.0, since + (_some(rng, self.who.reacts) if self.who else 450) / 1000 - time.perf_counter()))

    # -- the pointer --

    def _go(self, rng, box, held=False):
        """[(ms, x, y)] to a spot, and where that ends, without the tremor."""
        if self.who:
            end = ends(rng, self.who, box, held)
            return way(rng, self.who, self.at, end, box[2:], held), end
        x, y = box[0] + box[2] / 2, box[1] + box[3] / 2
        return [(i * 40, self.at[0] + (x - self.at[0]) * i / 5, self.at[1] + (y - self.at[1]) * i / 5) for i in range(1, 6)] if held else [(0, x, y)], (x, y)

    def _send(self, plan, did):
        """In their time. What the program or the PC held up is said, and is no doing of the hand."""
        began, plan = time.perf_counter(), sorted(plan, key=lambda e: e[0])
        for (ms, what, *more), after in zip(plan, [*plan[1:], (0, "")]):
            wait = began + ms / 1000 - time.perf_counter()
            if wait > 0:
                time.sleep(wait)
            self.tape.append([round((began - self.began) * 1000 + ms, 1), what, *more])
            if what == after[1] == "to" and time.perf_counter() > began + after[0] / 1000:
                self.pixel = tuple(more)  # where a program is slow, the system gives it only the last place of the pointer
                continue
            did.late = max(did.late, (time.perf_counter() - began) * 1000 - ms)
            self.body.does(what, *more)
            if what == "to":
                self.pixel = tuple(more)
            elif what in ("down", "up"):
                (did.downs if what == "down" else did.ups).append(self.pixel)
                did.when.append(time.perf_counter() * 1000)

    def _moves(self, plan, spots, shakes, begins=0.0):
        """These places into the plan, in whole pixels, each once."""
        last = None
        for ms, x, y in spots:
            dx, dy = shakes.at(begins + ms) if shakes else (0, 0)
            now = (round(x + dx), round(y + dy))
            if now != last:
                plan.append((begins + ms, "to", *now))
                last = now

    def _stands(self, plan, shakes, begins, lasts, at, by=(0, 0)):
        """The pointer while the hand does not mean to move it: the tremor, and `by`, which is how far it slips meanwhile."""
        n = max(1, int(lasts / 8))
        self._moves(plan, [(lasts * i / n, at[0] + by[0] * quickest(i / n), at[1] + by[1] * quickest(i / n)) for i in range(1, n + 1)], shakes, begins)

    def _there(self, rng, spot, did):
        """The way to it, and the moment in which one sees that one is there. When it has gone meanwhile, whoever looks does not press."""
        box, plan = tuple(spot.box), []
        shakes = Shakes(rng, self.who) if self.who else None
        spots, self.at = self._go(rng, box)
        self._moves(plan, spots, shakes)
        if self.who:
            self._stands(plan, shakes, spots[-1][0], _some(rng, self.who.sure, 15), self.at)
        self._send(plan, did)
        if not self.who:
            time.sleep(0.05)
        elif self.who.looks and not self.eyes.still(spot):
            self._ends(did)
            raise Unseen("%s: as the hand was there, it had gone" % did)
        return shakes

    def _ends(self, did):
        if did.downs:
            did.down, did.up = did.downs[0], did.ups[-1]
            did.on, did.off = inside(did.box, did.down), inside(did.goal or did.box, did.up)
            did.slip = max(math.dist(a, b) for a, b in zip(did.downs, did.ups))
        self.did.append(did)
        return did

    def goes(self, spot):
        """The pointer to it, and no press."""
        did = Did("goes to", spot.words, tuple(spot.box))
        self._there(self.dice(), spot, did)
        return self._ends(did)

    def clicks(self, spot, button=1, times=1):
        """There, and a press. `times`: 2 for a double click."""
        rng, who, plan, t = self.dice(), self.who, [], 0.0
        did = Did("clicks" if times == 1 else "clicks twice", spot.words, tuple(spot.box))
        shakes = self._there(rng, spot, did)
        if not who:
            plan = [(n * 100 + 50 * up, "up" if up else "down", button) for n in range(times) for up in (0, 1)]
            did.apart = 100 * (times - 1)
        else:
            apart = rng.uniform(610, 875) if rng.random() < who.late_twice else _some(rng, who.twice, 90)
            did.apart = apart * (times - 1)
            for n in range(times):
                lasts, by = _some(rng, who.down, 30), slips(rng, who)
                if times > 1:
                    lasts = min(lasts, apart * 0.55)
                plan.append((t, "down", button))
                self._stands(plan, shakes, t, lasts, self.at, by)
                self.at = (self.at[0] + by[0], self.at[1] + by[1])
                plan.append((t + lasts, "up", button))
                if n + 1 < times:
                    self._stands(plan, shakes, t + lasts, apart - lasts - 8, self.at)
                    t += apart
        self._send(plan, did)
        return self._ends(did)

    def pulls(self, spot, to, to_words="", says=""):
        """Down on it, and there with it. `to`: a box on the picture in which it is to be let go. `says`: what the program says beside the
        pointer when it would come to stand right; whoever looks reads that before letting go, and goes on until it is so."""
        rng, who, plan, t = self.dice(), self.who, [], 0.0
        did = Did("pulls", spot.words + (" to " + to_words if to_words else ""), tuple(spot.box), goal=tuple(to))
        shakes = self._there(rng, spot, did)
        plan.append((t, "down", 1))
        if who:
            grips = _some(rng, who.grips, 10)
            self._stands(plan, shakes, t, grips, self.at)
            t += grips
        spots, self.at = self._go(rng, tuple(to), held=True)
        if who and rng.random() < who.drops:  # the finger lets go on the way
            spots = spots[:max(1, int(len(spots) * rng.uniform(0.2, 0.9)))]
            self.at, did.act = spots[-1][1:], "drops"
        self._moves(plan, spots, shakes, t)
        t += spots[-1][0]
        if who:
            sure = _some(rng, who.sure, 20)
            self._stands(plan, shakes, t, sure, self.at)
            t += sure
        self._send(plan, did)
        for _ in range(3 if who and who.looks and says and did.act == "pulls" else 0):
            time.sleep(_some(rng, who.reacts) / 1000)
            x, y = self.pixel
            if self.eyes.find(says, within=(x - 500, y - 120, 1000, 240)):
                break
            plan, (spots, self.at) = [], self._go(rng, (to[0] + to[2] / 4, to[1] + to[3] / 4, to[2] / 2, to[3] / 2), held=True)
            self._moves(plan, spots, shakes), self._stands(plan, shakes, spots[-1][0], _some(rng, who.sure, 20), self.at)
            self._send(plan, did)
        self._send([(0 if who else 40, "up", 1)], did)
        return self._ends(did)

    # -- the keys --

    def presses(self, key, *with_):
        """One key, with others held: down one after the other, and up again in no fixed order."""
        plan, did = [], Did("presses", "+".join([*with_, key]))
        self._chord(self.dice(), plan, 0.0, key, with_)
        self._send(self._each_once(plan), did)
        return self._ends(did)

    def _chord(self, rng, plan, t, key, with_):
        """When the next key can go down behind it: a hand that types on does not wait until these are up."""
        who = self.who
        for m in with_:
            plan.append((t, "key", m, 1))
            t += _some(rng, (90, 25), 25) if who else 50
        lasts = _some(rng, who.key, 40) if who else 50
        plan += [(t, "key", key, 1), (t + lasts, "key", key, 0)]
        for m in reversed(with_):
            plan.append((t + lasts + (max(-lasts * 0.4, rng.gauss(45, 35)) if who else 50), "key", m, 0))
        return t + max(_some(rng, (who.gap[0] * 1.2, who.gap[0] * 0.25), 90) if who else 200, lasts * 0.8)

    def types(self, words, behind=(), right=True):
        """These letters, with its slips, which it sees and puts right. `behind`: a key first, as ("f", "ctrl"), and the words right behind
        it, before anything of what it opens was seen. `right`: it sees every slip; else some stay."""
        rng, plan, t = self.dice(), [], 0.0
        did = Did("types", repr(words) + (" right behind " + "+".join(reversed(behind)) if behind else ""))
        if behind:
            t = self._chord(rng, plan, t, behind[0], behind[1:])
        who, stands, last = self.who, "", ""
        for want in self._with_slips(rng, words, right) if who else list(words):
            if want is None:  # it saw that something is wrong
                t += rng.uniform(150, 450)
                continue
            if who:
                gap = (who.same if want == last else who.gap[0] * (1.15 if last == " " else 0.97)) * rng.lognormvariate(0, who.gap[1]) / math.exp(who.gap[1] ** 2 / 2)
                t += max(28.0, gap) if last else 0
                lasts = _some(rng, who.key, 45)
            else:
                t, lasts = t + 12, 6
            stands = stands[:-1] if want == "back" else stands + want
            if len(want) == 1 and (want.isupper() or want in SHIFTED):
                if last:
                    t += 40 if who else 3
                plan += [(t - (_some(rng, (75, 20), 30) if who else 3), "key", "shift", 1), (t + (max(12.0, rng.gauss(lasts * 0.75, 25)) if who else 7), "key", "shift", 0)]
            key = SHIFTED.get(want, want.lower() if len(want) == 1 else want)
            plan += [(t, "key", key, 1), (t + lasts, "key", key, 0)]
            last = want
        did.meant, plan = stands, self._each_once(plan)
        did.typed = self.writes(plan)
        self._send(plan, did)
        return self._ends(did)

    @staticmethod
    def writes(plan):
        """What a keyboard makes of it: with Ctrl or Alt still down a letter is none, and with Shift still down a large one."""
        held, out = set(), ""
        for _, _, key, on in plan:
            held.add(key) if on else held.discard(key)
            if not on or held & {"ctrl", "alt"}:
                continue
            if key == "back":
                out = out[:-1]
            elif len(key) == 1:
                out += next((big for big, small in SHIFTED.items() if small == key), key.upper()) if "shift" in held else key
        return out

    @staticmethod
    def _each_once(plan):
        """No key goes down that is down already: it comes up first. And nothing is before the beginning."""
        first, down, out = min(e[0] for e in plan), {}, []
        for t, what, key, on in sorted(plan, key=lambda e: e[0]):
            if on and down.get(key):
                out.append((max(0.0, t - first - 1), what, key, 0))
            elif not on and not down.get(key):
                continue
            down[key] = on
            out.append((t - first, what, key, on))
        return out

    def _with_slips(self, rng, words, right):
        """The keys it presses: `back` for Backspace, and None where it stops as it sees a slip."""
        out, i = [], 0
        while i < len(words):
            want = words[i]
            if rng.random() >= self.who.wrong or not (want.isalpha() or want == " "):
                out.append(want)
                i += 1
                continue
            kind = rng.choices(("other", "none", "more"), (1.65, 0.8, 0.67))[0]
            more = words[i + 1:i + 1 + rng.choice((0, 0, 1, 1, 2, 3))]  # so many it goes on before it sees
            beside = rng.choice(NEAR.get(want.lower(), "e"))
            wrote = {"other": beside, "none": "", "more": want + beside}[kind] + more
            out += list(wrote)
            if right or rng.random() < 0.7:
                out += [None] + ["back"] * len(wrote) + list(want + more)
            i += 1 + len(more)
        return out

    # -- once more --

    def play(self, tape):
        """Just this, each at its moment, whatever is on the picture."""
        did = Did("plays")
        self._send([tuple(e) for e in tape], did)
        return self._ends(did)

    def keep(self, path):
        """What a red run leaves: which hand, and all that it sent."""
        with open(path, "w", encoding="utf-8") as f:
            json.dump({"hand": self.name, "seed": self.seed, "did": [str(d) for d in self.did], "tape": self.tape}, f)


# ---- what it sees ----

@dataclass
class Spot:
    words: str
    box: tuple          # what is drawn of it: x, y, wide, tall
    read: str = ""      # as the reader had it
    picture: object = None


class Picture:
    def __init__(self, wide, tall, data):
        self.wide, self.tall, self.data, self.at = wide, tall, data, time.perf_counter()

    def gray(self, x, y):
        return self.data[(y * self.wide + x) * 4 + 1]

    def cut(self, box):
        x, y, w, h = box
        return b"".join(self.data[(r * self.wide + x) * 4:(r * self.wide + x + w) * 4] for r in range(y, y + h))

    def within(self, box):
        x, y = max(0, int(box[0])), max(0, int(box[1]))
        return x, y, max(1, min(self.wide, int(box[0] + box[2])) - x), max(1, min(self.tall, int(box[1] + box[3])) - y)

    def png(self, path, marks=()):
        """Kept to be looked at. `marks`: places with a small cross on them."""
        import zlib
        a, b = bytearray(self.wide * self.tall * 3), self.data
        a[0::3], a[1::3], a[2::3] = b[2::4], b[1::4], b[0::4]
        for x, y in marks:
            for i in range(-7, 8):
                for px, py in ((x + i, y), (x, y + i)):
                    if 0 <= px < self.wide and 0 <= py < self.tall and abs(i) > 1:
                        at = (int(py) * self.wide + int(px)) * 3
                        a[at:at + 3] = b"\xff\x40\xc0"
        part = lambda k, d: struct.pack(">I", len(d)) + k + d + struct.pack(">I", zlib.crc32(k + d))  # noqa: E731
        rows = b"".join(b"\0" + bytes(a[y * self.wide * 3:(y + 1) * self.wide * 3]) for y in range(self.tall))
        with open(path, "wb") as f:
            f.write(b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", self.wide, self.tall, 8, 2, 0, 0, 0)) + part(b"IDAT", zlib.compress(rows, 5)) + part(b"IEND", b""))


class Eyes:
    def __init__(self, body):
        self.body, self.reader, self.read, self.looks, self.larger = body, None, {}, 0, 0

    def look(self):
        self.looks += 1
        return Picture(*self.body.picture())

    def closer(self):
        """What it did not read it looks at once more, and otherwise: a reader takes one size for well that it does not take another."""
        self.larger += 1

    def came_up(self, before, at, least=200):
        """Where another picture stands now than before, beside that place and over a breadth of at least so many pixels: the box of it, or None."""
        now, wide = self.look(), before.wide * 4
        if now.wide != before.wide or now.tall != before.tall:
            return None
        rows = []
        for y in range(now.tall):
            a, b = before.data[y * wide:(y + 1) * wide], now.data[y * wide:(y + 1) * wide]
            if a == b:
                continue
            run, best = 0, (0, 0)
            for x in range(0, wide, 32):  # eight pixels at a time
                run = run + 1 if a[x:x + 32] != b[x:x + 32] else 0
                if run and x // 4 - run * 8 - 24 < at[0] < x // 4 + 32:
                    best = max(best, (run, x))
            if best[0] * 8 >= least:
                rows.append((y, (best[1] // 32 - best[0] + 1) * 8, best[1] // 4 + 8))
        if len(rows) < 30:
            return None
        lefts, rights = sorted(r[1] for r in rows), sorted(r[2] for r in rows)
        x, right = lefts[len(rows) // 2], rights[len(rows) // 2]
        return x, rows[0][0], right - x, rows[-1][0] - rows[0][0] + 1

    def words(self, picture, box=None, only=False):
        """[(word, x, y, wide, tall)] of what stands in it. Somewhat more is read than that: a reader is lost in a narrow strip. `only`: just that."""
        if box and only:
            return self._reads(picture, picture.within(box))
        if box:
            more = (box[0] - 40, box[1] - 40, box[2] + 80, box[3] + 80)
            return [w for w in self._reads(picture, picture.within(more)) if inside(box, (w[1] + w[3] / 2, w[2] + w[4] / 2))]
        return self._reads(picture, (0, 0, picture.wide, picture.tall))

    def _reads(self, picture, box):
        data = picture.cut(box) if box[2:] != (picture.wide, picture.tall) else picture.data
        key = (box, hash(data), self.larger % 3)
        if key not in self.read:
            self.reader = self.reader or (WindowsReader if WINDOWS else Tesseract)()
            self.read = {**dict(list(self.read.items())[-8:]), key: [(w, x + box[0], y + box[1], wide, tall) for w, x, y, wide, tall in self.reader.reads(box[2], box[3], data, self.larger % 3)]}
        return self.read[key]

    def rows(self, picture, box=None, only=False):
        """The words that stand side by side, as one reads them: [[(word, x, y, wide, tall)]]. What stands on another ground begins anew,
        as a menu that lies over a letter."""
        ground = lambda x, y: picture.gray(max(0, min(picture.wide - 1, x)), y)  # noqa: E731
        out = []
        for w in sorted(self.words(picture, box, only), key=lambda w: w[2] + w[4] / 2):
            row = next((r for r in reversed(out[-6:]) if abs(r[0][2] + r[0][4] / 2 - w[2] - w[4] / 2) < 6), None)
            row.append(w) if row else out.append([w])
        cut = []
        for row in out:
            row.sort(key=lambda w: w[1])
            cut.append([row[0]])
            for a, b in zip(row, row[1:]):
                y = a[2] + a[4] // 2
                cut[-1].append(b) if b[1] - a[1] - a[3] < 30 and abs(ground(a[1] + a[3] + 2, y) - ground(b[1] - 3, y)) < 5 else cut.append([b])
        return cut

    def find(self, words, within=None, last=False, near=None, alone=False, only=False, picture=None):
        """The spot where these words stand, or None. Of several the first; with `last` the last; or the one nearest to `near`. `alone`: with
        nothing beside them, as a row of a menu stands. `only`: nothing outside of `within` is looked at."""
        picture = picture or self.look()
        plain = lambda s: re.sub(r"[^\w]+", " ", s.lower()).strip()  # noqa: E731 - it reads a ` as a ' or as a *
        want, found = plain(words), []
        for row in self.rows(picture, within, only):
            for i in range(len(row)):
                for n in range(max(1, len(words.split()) - 1), len(words.split()) + 2):
                    these = row[i:i + n]
                    is_ = plain("".join((" " if k and w[1] - these[k - 1][1] - these[k - 1][3] > 3 else "") + w[0] for k, w in enumerate(these)))
                    like = difflib.SequenceMatcher(None, is_, want, False).ratio()
                    if alone and len(these) < len(row):
                        continue
                    if len(these) == n and (like > 0.99 or like >= 0.8 and len(want) > 3):
                        same = words in " ".join(w[0] for w in these)  # Letters is a title, and letters is not
                        found.append((round(like, 2) + 0.005 * same, these, is_))
        if not found:
            return None
        best = [f for f in found if f[0] == max(g[0] for g in found)] if max(g[0] for g in found) > 0.99 and not last and not near else found
        # Of those that overlap the one that is most like it.
        best.sort(key=lambda f: -f[0])
        each = []
        for f in best:
            if not any(abs(f[1][0][2] - g[1][0][2]) < 6 and f[1][0][1] < g[1][-1][1] + g[1][-1][3] and g[1][0][1] < f[1][-1][1] + f[1][-1][3] for g in each):
                each.append(f)
        each.sort(key=lambda f: (f[1][0][2], f[1][0][1]))
        _, these, is_ = min(each, key=lambda f: math.dist(near, f[1][0][1:3])) if near else each[-1 if last else 0]
        # The signs around a word are none of it: `who ada`, stands there with three more than one goes for.
        (a, x, _, wa, _), (b, xb, _, wb, _) = these[0], these[-1]
        x, right = x + wa * (len(a) - len(a.lstrip("`'\"*(|,.\u2018\u201c"))) / len(a), xb + wb - wb * (len(b) - len(b.rstrip("`'\"*)|,.\u2019\u201d"))) / len(b)
        y = min(w[2] for w in these)
        return Spot(words, (round(x), y, max(4, round(right - x)), max(w[2] + w[4] for w in these) - y), is_, picture)

    def whole(self):
        """The window itself, as something to go to: the middle of it."""
        p = self.look()
        return Spot("the window", (p.wide * 0.35, p.tall * 0.35, p.wide * 0.3, p.tall * 0.3), "", None)

    def says(self, within=None, picture=None):
        """All of it as one text, row by row."""
        return "\n".join(" ".join(w[0] for w in row) for row in self.rows(picture or self.look(), within))

    def still(self, spot):
        """Whether what one saw there is still there: most of what is drawn of it."""
        if not spot.picture:
            return True
        box = spot.picture.within(spot.box)
        was, now = spot.picture.cut(box)[1::4], self.look().cut(box)[1::4]
        ground = max(set(was), key=was.count)
        ink = [i for i, v in enumerate(was) if abs(v - ground) > 40] or [i for i, v in enumerate(was) if abs(v - ground) > 12]
        common = max(set(now), key=now.count)
        return not ink or sum(abs(now[i] - common) > 12 for i in ink) > 0.6 * len(ink)

    def _edge(self, picture, x, y, dx, dy, wants=9):
        """How far the ground goes on in that direction, before it is another for some pixels."""
        ground, other, at = picture.gray(x, y), 0, 0
        while 0 <= x + dx * at < picture.wide and 0 <= y + dy * at < picture.tall:
            other = other + 1 if abs(picture.gray(x + dx * at, y + dy * at) - ground) > 2 else 0
            if other >= wants:
                return at - other
            at += 1
        return at - 1 - other

    def _title(self, title):
        """Its top, and from where to where its ground goes, looked at in its first row: a sign under the pointer has a ground of its own below that."""
        p, (x, y, _, _) = title.picture, tuple(map(int, title.box))
        top = max(0, y - 4 - self._edge(p, x, max(0, y - 4), 0, -1, 2)) + 1
        return top, x - self._edge(p, x, top, -1, 0), x + self._edge(p, x, top, 1, 0)

    def place(self, title):
        """The place that has this title, as one sees it: as far as its ground goes. x, y, wide, tall."""
        top, left, right = self._title(title)
        under = int(title.box[1] + title.box[3]) + 14
        return left, top, right - left + 1, under + self._edge(title.picture, left + 6, under, 0, 1, 5) - top

    def signs(self, title):
        """What is drawn right of the words of a title, up to its end: from left to right, each a spot."""
        p, (x, y, w, h), (top, _, end), out, last = title.picture, tuple(map(int, title.box)), self._title(title), [], -99
        for c in range(x + w + 8, end + 1):
            ground = p.gray(c, y - 3) if abs(p.gray(c, y - 3) - p.gray(c, y + h + 3)) < 3 else p.gray(x, top)
            ink = [r for r in range(y - 3, y + h + 4) if abs(p.gray(c, r) - ground) > 14]
            if ink and len(ink) < h + 5:
                if c - last > 5:
                    out.append([c, min(ink), c, max(ink)])
                out[-1] = [out[-1][0], min(out[-1][1], *ink), c, max(out[-1][3], *ink)]
                last = c
        return [Spot("sign %d right of %s" % (i + 1, title.words), (a, b, c - a + 1, d - b + 1), "", p) for i, (a, b, c, d) in enumerate(out)]


class WindowsReader:
    """The reader of pictures that Windows brings, in a PowerShell that goes with us. It sees a file with a picture and nothing else."""
    SAYS = r"""
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Runtime.WindowsRuntime
[void][Windows.Media.Ocr.OcrEngine,Windows.Foundation,ContentType=WindowsRuntime]
[void][Windows.Graphics.Imaging.BitmapDecoder,Windows.Foundation,ContentType=WindowsRuntime]
[void][Windows.Graphics.Imaging.SoftwareBitmap,Windows.Foundation,ContentType=WindowsRuntime]
[void][Windows.Storage.StorageFile,Windows.Foundation,ContentType=WindowsRuntime]
$as = ([System.WindowsRuntimeSystemExtensions].GetMethods() | ? { $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' })[0]
function Get-Done($op, $of) { $t = $as.MakeGenericMethod($of).Invoke($null, @($op)); [void]$t.Wait(-1); $t.Result }
$eyes = [Windows.Media.Ocr.OcrEngine]::TryCreateFromUserProfileLanguages()
[Console]::OutputEncoding = [Text.Encoding]::UTF8
[Console]::Out.WriteLine("ready"); [Console]::Out.Flush()
while ($null -ne ($line = [Console]::In.ReadLine())) {
  $k = [int]$line.Substring(0, 1); $path = $line.Substring(2)
  $f = Get-Done ([Windows.Storage.StorageFile]::GetFileFromPathAsync($path)) ([Windows.Storage.StorageFile])
  $s = Get-Done ($f.OpenAsync([Windows.Storage.FileAccessMode]::Read)) ([Windows.Storage.Streams.IRandomAccessStream])
  $d = Get-Done ([Windows.Graphics.Imaging.BitmapDecoder]::CreateAsync($s)) ([Windows.Graphics.Imaging.BitmapDecoder])
  $as2 = New-Object Windows.Graphics.Imaging.BitmapTransform
  $as2.ScaledWidth = $d.PixelWidth * $k; $as2.ScaledHeight = $d.PixelHeight * $k; $as2.InterpolationMode = 3
  $b = Get-Done ($d.GetSoftwareBitmapAsync([Windows.Graphics.Imaging.BitmapPixelFormat]::Bgra8, [Windows.Graphics.Imaging.BitmapAlphaMode]::Ignore, $as2, 0, 0)) ([Windows.Graphics.Imaging.SoftwareBitmap])
  $r = Get-Done ($eyes.RecognizeAsync($b)) ([Windows.Media.Ocr.OcrResult])
  $s.Dispose(); $b.Dispose()
  foreach ($l in $r.Lines) { foreach ($w in $l.Words) { $q = $w.BoundingRect; [Console]::Out.WriteLine(("{0} {1} {2} {3} {4}" -f [int]($q.X / $k), [int]($q.Y / $k), [int]($q.Width / $k), [int]($q.Height / $k), $w.Text)) } }
  [Console]::Out.WriteLine("."); [Console]::Out.Flush()
}
"""

    def __init__(self):
        self.folder = tempfile.mkdtemp(prefix="eyes-")
        script = os.path.join(self.folder, "reads.ps1")
        with open(script, "w", encoding="utf-8-sig") as f:
            f.write(self.SAYS)
        self.p = subprocess.Popen(["powershell", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", script], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                                  creationflags=0x08000000)  # with no window
        atexit.register(self.end)
        if self.p.stdout.readline().strip() != b"ready":
            raise RuntimeError("Windows' reader of pictures did not come up: is there an English one? Settings, Time & language, Language")

    def reads(self, wide, tall, data, closer=0):
        self.n = getattr(self, "n", 0) + 1
        path = os.path.join(self.folder, "seen-%d.bmp" % self.n)  # it may hold the one before for a while
        for old in os.listdir(self.folder):
            if old.endswith(".bmp"):
                try:
                    os.remove(os.path.join(self.folder, old))
                except OSError:
                    pass
        with open(path, "wb") as f:
            f.write(b"BM" + struct.pack("<IHHI", 54 + len(data), 0, 0, 54) + struct.pack("<IiiHHIIiiII", 40, wide, -tall, 1, 32, 0, len(data), 2835, 2835, 0, 0) + data)
        self.p.stdin.write(("%d %s\n" % ((2, 3, 1)[closer], path)).encode("utf-8")), self.p.stdin.flush()
        out = []
        while (line := self.p.stdout.readline().decode("utf-8").strip("\r\n")) != ".":
            if not line and self.p.poll() is not None:
                raise RuntimeError("Windows' reader of pictures ended")
            x, y, w, h, words = line.split(" ", 4)
            out.append((words, int(x), int(y), int(w), int(h)))
        return out

    def end(self):
        if self.p.poll() is None:
            self.p.stdin.close()
            try:
                self.p.wait(3)
            except subprocess.TimeoutExpired:
                self.p.kill()
        shutil.rmtree(self.folder, ignore_errors=True)


class Tesseract:
    """`sudo apt install tesseract-ocr imagemagick`"""

    def reads(self, wide, tall, data, closer=0):
        larger = (3, 2, 4)[closer]
        gray = data[1::4]
        dark = sum(gray[::97]) < 128 * len(gray[::97])
        big = subprocess.run(["convert", "-size", "%dx%d" % (wide, tall), "-depth", "8", "gray:-", *(["-negate"] if dark else []), "-filter", "Mitchell", "-resize", "%d%%" % (100 * larger), "pgm:-"], input=gray, stdout=subprocess.PIPE).stdout
        said = subprocess.run(["tesseract", "stdin", "stdout", "--psm", "11", "-l", "eng", "tsv"], input=big, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env={**os.environ, "OMP_THREAD_LIMIT": "2"}).stdout.decode("utf-8", "replace")
        out = []
        for line in said.splitlines()[1:]:
            c = line.split("\t")
            if len(c) == 12 and c[0] == "5" and c[11].strip():
                out.append((c[11].strip(), *(int(int(n) / larger) for n in c[6:10])))
        return out


# ---- what moves the pointer and presses the keys ----

def drawn_on_windows(w, wide, tall):
    """That window as Windows has it drawn, also what a graphics card drew: four bytes for each pixel, blue, green, red and nothing."""
    import ctypes as C
    import ctypes.wintypes as W
    u, g = C.WinDLL("user32"), C.WinDLL("gdi32")
    for name in ("CreateCompatibleDC", "CreateCompatibleBitmap", "SelectObject"):
        getattr(g, name).restype = W.HANDLE
    u.GetDC.restype, u.GetDC.argtypes, u.ReleaseDC.argtypes, u.PrintWindow.argtypes = W.HDC, [W.HWND], [W.HWND, W.HDC], [W.HWND, W.HDC, W.UINT]
    g.CreateCompatibleDC.argtypes, g.CreateCompatibleBitmap.argtypes, g.SelectObject.argtypes = [W.HDC], [W.HDC, C.c_int, C.c_int], [W.HDC, W.HANDLE]
    g.GetDIBits.argtypes, g.DeleteObject.argtypes, g.DeleteDC.argtypes = [W.HDC, W.HANDLE, W.UINT, W.UINT, C.c_void_p, C.c_void_p, W.UINT], [W.HANDLE], [W.HDC]
    dc = u.GetDC(w)
    m, b = g.CreateCompatibleDC(dc), g.CreateCompatibleBitmap(dc, wide, tall)
    was = g.SelectObject(m, b)
    u.PrintWindow(w, m, 3)  # what is in it, without a frame
    head, out = struct.pack("<IiiHHIIiiII", 40, wide, -tall, 1, 32, 0, 0, 0, 0, 0, 0), C.create_string_buffer(wide * tall * 4)
    g.GetDIBits(m, b, 0, tall, out, head, 0)
    g.SelectObject(m, was), g.DeleteObject(b), g.DeleteDC(m), u.ReleaseDC(w, dc)
    return out.raw


class WindowsBody:
    """Over the seat of apart.py: messages to a terminal on a desktop that is not shown, and nothing of this PC's own mouse or keyboard."""

    def __init__(self, seat):
        import apart
        import ctypes as C
        import ctypes.wintypes as W
        self.t, self.apart, self.C, self.W = seat, apart, C, W
        self.x, self.y, self.held = 0, 0, set()
        self.u = apart.u
        self.u.GetClientRect.argtypes = [W.HWND, C.POINTER(W.RECT)]

    def size(self):
        r = self.W.RECT()
        self.u.GetClientRect(self.W.HWND(self.t.window()[0]), self.C.byref(r))
        return r.right, r.bottom

    def picture(self):
        w, (wide, tall) = self.t.window()[0], self.size()
        return wide, tall, self.t.desktop.there.submit(drawn_on_windows, w, wide, tall).result()

    def does(self, what, *more):
        if what == "to":
            self.x, self.y = more
            self.t.send(3, "%d %d -1" % (self.x, self.y))
        elif what in ("down", "up"):
            self.t.send(3, "%d %d %d %d" % (self.x, self.y, what == "down", more[0]))
        elif what == "key":
            self._key(*more)

    def _key(self, name, down):
        code = NAMED[name]
        self.held.add(name) if down else self.held.discard(name)
        mods = (0x40 if "ctrl" in self.held else 0) | (1 if "shift" in self.held else 0) | (0x100 if "alt" in self.held else 0)
        self.t.at_once((2, "%d %d 0 %d" % (code, down, mods if down or code >= 224 else 0)))
        # What a keyboard writes comes behind the key, and with Ctrl or Alt held it writes nothing.
        if down and not self.held & {"ctrl", "alt"} and (len(name) == 1 or name == "space"):
            letter = " " if name == "space" else name
            if "shift" in self.held:
                letter = next((big for big, small in SHIFTED.items() if small == letter), letter.upper())
            self.t.at_once((1, letter))


class X11Body:
    """The pointer and the keyboard of a display. `as_program`: what it sends is marked as a program's, as on a display where a person
    sits it has to be; else it comes from the mouse and the keyboard that such a display without a screen has (unseen.py)."""

    def __init__(self, seat, as_program=False):
        import ctypes as C
        import apart_linux
        self.C, self.d, self.codes, self.names = C, seat.desktop.display if hasattr(seat, "desktop") else seat, apart_linux.CODES, apart_linux.BY_NUMBER
        x, i, t = self.lib = [C.CDLL(n) for n in ("libX11.so.6", "libXi.so.6", "libXtst.so.6")]
        x.XOpenDisplay.restype = i.XOpenDevice.restype = C.c_void_p
        x.XDefaultRootWindow.restype = C.c_ulong
        self.on = C.c_void_p(x.XOpenDisplay(self.d.env["DISPLAY"].encode()))
        self.root = x.XDefaultRootWindow(self.on)
        self.wide, self.tall = x.XDisplayWidth(self.on, 0), x.XDisplayHeight(self.on, 0)
        ids = {n: int(self.d.ask("xinput", "list", "--id-only", "Xvfb " + n)) for n in ("mouse", "keyboard")} if not as_program else {}
        self.of = {n: C.c_void_p(i.XOpenDevice(self.on, C.c_ulong(at))) for n, at in ids.items()}
        self.x, self.y = 0, 0

    def size(self):
        return self.wide, self.tall

    def picture(self):
        """All that the display shows, with whatever lies over a window."""
        C, x = self.C, self.lib[0]

        class Image(C.Structure):
            _fields_ = [(n, C.c_int) for n in ("width", "height", "xoffset", "format")] + [("data", C.c_void_p)] + [(n, C.c_int) for n in ("byte_order", "unit", "bit_order", "pad", "depth", "row", "bits")]
        x.XGetImage.restype = C.POINTER(Image)
        got = x.XGetImage(self.on, C.c_ulong(self.root), 0, 0, self.wide, self.tall, C.c_ulong(~0 & 0xFFFFFFFF), 2)
        out = C.string_at(got.contents.data, got.contents.row * self.tall)
        x.XDestroyImage(got)
        return self.wide, self.tall, out

    def does(self, what, *more):
        x, _, t = self.lib
        if what == "to":
            self.x, self.y = more
            t.XTestFakeMotionEvent(self.on, -1, int(self.x), int(self.y), self.C.c_ulong(0))
        elif what in ("down", "up"):
            self._gives("mouse", more[0], int(what == "down"))
        elif what == "key":
            name = self.names[NAMED[more[0]]] if NAMED[more[0]] in self.names else more[0]
            code = self.codes.get(name) or {"[": 26, "]": 27, "\\": 43, ";": 39, "'": 40, "`": 41, ",": 51, ".": 52, "/": 53, "0": 11}[name]
            self._gives("keyboard", code + 8, int(bool(more[1])))
        x.XSync(self.on, 0)

    def _gives(self, device, which, down):
        C, t = self.C, self.lib[2]
        if device in self.of:
            (t.XTestFakeDeviceButtonEvent if device == "mouse" else t.XTestFakeDeviceKeyEvent)(self.on, self.of[device], C.c_uint(which), down, None, 0, C.c_ulong(0))
        else:
            (t.XTestFakeButtonEvent if device == "mouse" else t.XTestFakeKeyEvent)(self.on, C.c_uint(which), down, C.c_ulong(0))


def body_of(seat):
    if WINDOWS:
        return WindowsBody(seat)
    if seat.desktop.kind != "x11":
        raise NotImplementedError("this hand has no way into Wayland yet: unseen.Hands has one that stands still for 50 ms after each step")
    return X11Body(seat)
