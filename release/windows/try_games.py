"""try_games: what is handed out, from the card of what there is to begin with to a game that runs, with GitHub played on this PC:

    python release/windows/try_games.py dist-with-games/weaveros-<v>-windows-x64.zip --releases <a folder with field/ and realm/>

`--releases` has what goes onto GitHub for each game: a folder by its name, with release.json and the .zip that it names. Nothing
is asked of GitHub, and nothing is installed. The terminal is on a desktop that is not shown, and the session has no window.
"""
import argparse
import json
import os
import shutil
import sys
import tempfile
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(HERE, "..", "..", "kit", "checks"))
import places  # noqa: E402
import terminal  # noqa: E402
import trial  # noqa: E402

apart = terminal.apart


def tile(t):
    """Which one the card has chosen now."""
    return (t.shows().get("card", "").split(" | ") + ["", ""])[1]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("zip")
    p.add_argument("--releases", required=True)
    p.add_argument("--picture", default="", help="a folder for a picture of each game")
    a = p.parse_args()
    top = os.path.realpath(tempfile.mkdtemp(prefix="weaveros-games-"))
    with zipfile.ZipFile(a.zip) as z:
        z.extractall(top)
    app = os.path.join(top, "WeaverOS")
    trial.PROGRAM, terminal.PROGRAM = os.path.join(app, "session", "living-session.exe"), os.path.join(app, "weaveros.exe")
    with open(os.path.join(app, "applications", "places.json"), encoding="utf-8") as f:
        listed = {row["name"]: row for row in json.load(f)["all"] if not row.get("soon")}
    there, c = places.GitHub(), terminal.Part("games", up=False)
    try:
        for name, row in listed.items():
            folder = os.path.join(a.releases, name)
            with open(os.path.join(folder, "release.json"), encoding="utf-8") as f:
                says = json.load(f)
            with open(os.path.join(folder, says["file"]), "rb") as f:
                there.repos[row["repo"].split("github.com/")[1].lower()] = {"releases": [("v" + says["version"], {"release.json": json.dumps(says).encode(), says["file"]: f.read()})]}
            c.that("%s is called on the card what its release calls it, and has a picture" % name,
                   (row["title"], row["is"]) == (says["title"], says["is"]) and os.path.isfile(os.path.join(app, "applications", name + ".png")), (row, says))
        c.that("there is a game on the list", listed, app)
        c.s.asks += ["--stand-in", there.at]
        if not c.s.start(asking=True):
            raise RuntimeError(c.s.last_words())
        t = c.begin()
        for name, row in listed.items():
            if not t.shown():
                t.hotkey(), t.until(t.shown)
            t.enter("begin", "begin"), t.until(lambda: "|" in t.shows()["card"] and "(waits)" not in t.shows()["card"])
            for _ in range(8):
                if tile(t) == name:
                    break
                t.key(apart.TAB), time.sleep(0.2)
            c.that("the card has %s" % row["title"], tile(t) == name, t.shows()["card"])
            t.key(apart.ENTER)
            c.that("Enter has it looked for, and the person is asked", t.until(lambda: name in c.s.asked(), 20), (t.shows()["card"], t.said()[-400:]))  # noqa: B023
            c.s.answer(name, "allow")
            c.that("after the yes it runs, and the terminal makes room for it", t.until(lambda: c.s.runs(name) and not t.shown(), 30), (t.shows()["card"], t.said()[-400:]))  # noqa: B023
            words = c.s.guest("read", name)
            c.that("and it shows something", len(words.split()) > 5, words[:400])
            if a.picture:
                file = c.s.guest("picture", name).split(".png")[0] + ".png"
                shutil.copyfile(file, os.path.join(a.picture, name + "-as-it-began.png"))
        c.that("nobody but the stand-in was asked for anything", there.heard and all(h[1].split("/")[1] in ("github.com", "release-assets.githubusercontent.com") for h in there.heard), [h[1] for h in there.heard][:6])
    finally:
        c.end()
        there.close()
        time.sleep(0.5)
        shutil.rmtree(top, ignore_errors=True)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
