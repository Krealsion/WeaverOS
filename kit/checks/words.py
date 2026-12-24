"""words: lines as somebody in a hurry types them, wrong, half or odd, in a session of its own. Each is answered with
what is wrong with it and what to type instead, does nothing, and leaves an exit code that is not 0.

    python kit/checks/words.py [--port 7712]

For the guest tool (kit/guest/guest.py) and what the session's desk answers (session/session.cpp).
"""
import argparse
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from boxed import png  # noqa: E402
from trial import GUEST, PIECE, WEAVE, until  # noqa: E402


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--port", default="7712")
    a = p.parse_args()
    c = trial.Check()
    s = trial.Trial(a.port, "words")

    def guest(*args, who="ada", home=None, cwd=None):
        r = subprocess.run([sys.executable, "-B", GUEST, "--home", home or s.home, "--as", who, *args], capture_output=True, text=True, encoding="utf-8", timeout=60, cwd=cwd)
        return r.returncode, r.stdout + r.stderr

    def wrong(args, *words, code=1, **how):
        got, said = guest(*args, **how)
        c.that("%-34s %s" % (" ".join(args)[:34], words[0]), got == code and all(w in said for w in words) and "Traceback" not in said, "%s: %s" % (got, said))
    try:
        # ---- no session, or not one's own ----
        nowhere = os.path.join(s.home, "nowhere")
        wrong(["status"], "there is no such folder", code=3, home=nowhere)
        wrong(["status"], "`start` in the terminal", code=3)
        if not s.start():
            raise RuntimeError(s.read("said.txt"))
        wrong(["status"], "the guests there are ada, grace", "`add bob`", code=3, who="bob")
        door = s.read("door.json")

        # ---- loading ----
        piece, weave = s.lib(PIECE, "piece.dll"), s.lib(WEAVE, "weave.dll")
        libs, words = os.path.dirname(piece), os.path.join(s.home, "guests.json")
        wrong(["load", "box", libs], "is a folder: name the library in it")
        wrong(["load", "box", words], "is no library, which is a %s" % trial.where.system.library(""))
        wrong(["load", "box", os.path.join(libs, "none.dll")], "there is no library at")
        wrong(["load", "box", weave], "is no piece", "`load-weave box <path> <role>`")
        wrong(["load-weave", "helper", piece, "check.helper"], "is a piece", "`load helper <path>`")
        wrong(["load", "box", piece, "--assets", os.path.join(s.home, "none")], "there is no folder at")
        c.that("none of them is there", s.guest("who", "box").startswith("nobody and nothing"), s.guest("status"))
        guest("load", "box", piece)
        guest("load-weave", "tally", weave, "check.tally")
        got, said = guest("load", "plain", piece, "--assets", os.path.join(libs, "assets"))
        c.that("`assets` beside the library need not be there, as `take` has it", got == 0 and "is loaded" in said, said)
        guest("unload", "plain")
        c.that("one that is right is", until(lambda: s.runs("box") and "Count: 0" in s.guest("read", "box")), s.guest("status"))
        for line in (["read"], ["do"], ["drive"], ["reload"], ["unload"]):
            more = {"do": ["press:Space"], "drive": ["pause"]}.get(line[0], [])
            wrong(line + ["bx"] + more, "there is no piece called 'bx'; those that run here are box")
        wrong(["read", "tally"], "'tally' is a weave, which has no window")
        wrong(["unload", "tally"], "`unload-weave tally`")
        wrong(["unload-weave", "box"], "`unload box`")
        wrong(["hand-over", piece, "why"], "is no session core")

        # ---- what a player does ----
        for act, *said in (("Space", "press:Space"), ("press:", "press wants a key"), ("press:Spcae", "there is no key called 'Spcae'", "Enter"), ("press:Space press:X", "each thing to do is said by itself"),
                           ("click:", "click wants words"), ("click", "click wants words"), ("click:9999,20", "outside of box's window, which is 320 wide"), ("click:Buy", "`read box`"),
                           ("wheel:up", "wheel:-3"), ("type:", "type wants words"), ("move:10", "move wants a place"), ("jump:", "is not press:")):
            wrong(["do", "box", act], *said)
        c.that("and nothing was done by any of it", "Count: 0" in s.guest("read", "box"), s.guest("read", "box"))
        guest("drive", "box", "pause")
        got, said = guest("do", "box", "press:Space")
        c.that("a paused piece has not seen what it is given, and that is said", got == 0 and "has not seen it" in said and "`drive box play`" in said, said)
        guest("drive", "box", "play")
        c.that("until it goes on", until(lambda: "Count: 1" in s.guest("read", "box")), s.guest("read", "box"))
        wrong(["picture", "box", os.path.join(nowhere, "x.png")], "could not be copied to")
        got, said = guest("picture", "box", libs)
        c.that("a picture goes into a folder that is named", got == 0 and os.path.dirname(said.split("  ")[0]) == libs, said)

        # ---- a folder as whoever types sees it ----
        made = tempfile.mkdtemp(prefix="weaveros-words-check-")
        os.makedirs(os.path.join(made, "pictures"))
        with open(os.path.join(made, "pictures", "ship.png"), "wb") as f:
            f.write(png(48, 24))
        guest("load", "near", piece, "--assets", "pictures", cwd=made)
        c.that("a folder is where it is for whoever types it, and not for the session", os.path.join(made, "pictures").replace("\\", "\\\\") in s.read("pieces.json"), s.read("pieces.json"))

        # ---- nothing, said as nothing ----
        for line, said in ((["notes", "bx"], "nothing is noted of 'bx'"), (["mail"], "(no letters)"), (["store-get", "k"], "nothing is kept under 'k'"),
                           (["post", "garce", "hello"], "garce (no guest is called so here)")):
            got, out = guest(*line)
            c.that("%-34s %s" % (" ".join(line), said), got == 0 and said in out, out)
        wrong(["log", "5", "words"], "log [<how many>] | find <words>", code=2)
        wrong(["approvals", "list", "box"], "`approvals wait box`", code=2)
        got, out = guest("read", "box", "--timeout", "20", "--as", "grace")
        c.that("who one is, and how long to wait, may stand behind the command", got == 0 and "Count: 1" in out, out)
        s.stop()
        s.write("door.json", door)  # as after a session that did not end by itself
        wrong(["status"], "the session is not running now", "`start` in the terminal", code=3)
        s.start(asking=True)
        guest("load", "asked", s.lib(PIECE, "asked.dll"))
        wrong(["approvals", "wait", "asked", "--timeout", "1"], "the person has not answered about 'asked' within 1 seconds", "`approvals list`")
        wrong(["read", "asked"], "waits for the person's decision")
    finally:
        s.stop()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
