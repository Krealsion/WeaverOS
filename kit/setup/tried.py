"""tried: an application that `make` built, begun where no screen shows it, played, and looked at.

    python weaveros.py try <folder> [<act>...]

It has a session of its own, in the system's folder for temporary files, which is gone afterwards: nothing of the person's is
touched, and nobody is asked. The application begins with nothing in it each time, so say every act that leads to what you want to see. Each act is what a player does, as kit/guest/README.md spells them: `click:Add`, `type:Ada`, `press:Enter`, `click:120,80`,
`down:`, `move:`, `up:`, `wheel:1`. Then it says which words are on the window, whether anything went wrong, whether the same is there
once the application was begun anew with what it keeps, and where a picture of the window is.

Exit codes: 0 it did all that, 1 it did not (what stood in the way is printed), 2 the command line.
"""
import json
import os
import shutil
import socket
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..")))
sys.path.insert(0, HERE)
import made  # noqa: E402
import system  # noqa: E402
import where  # noqa: E402
from made import PYTHON, say  # noqa: E402


def pieces_of(at):
    """{its name: its library}, of the build that was made last."""
    out = {}
    for build in sorted((os.path.join(at, b) for b in ("build-native", "build-boxed") if os.path.isdir(os.path.join(at, b, "pieces"))), key=lambda b: os.path.getmtime(os.path.join(b, "pieces"))):
        for name in (f[:-4] for f in os.listdir(os.path.join(build, "pieces")) if f.endswith(".zip")):
            library = os.path.join(build, "pieces", name + ".wasm") if build.endswith("boxed") else made.built_native(build, name)
            out.update({name: library} if os.path.isfile(library) else {})
    return out


class Unseen:
    """A session with no window, in a home of its own, in which nothing is asked."""

    def __init__(self):
        self.home = tempfile.mkdtemp(prefix="weaveros-try-")
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            port = s.getsockname()[1]
        with open(os.path.join(self.home, "guests.json"), "w", encoding="utf-8") as f:
            json.dump({"listen": str(port), "guests": [{"name": "you", "credential": os.urandom(16).hex()}]}, f)
        self.said = os.path.join(self.home, "said.txt")
        with open(self.said, "wb") as out:
            self.run = subprocess.Popen([os.path.join(where.built(), system.program("living-session")), "--home", self.home, "--headless", "--developer"], stdin=subprocess.DEVNULL, stdout=out, stderr=out, **system.NO_WINDOW)
        end = time.monotonic() + 60
        while not os.path.exists(os.path.join(self.home, "door.json")):
            if self.run.poll() is not None or time.monotonic() > end:
                with open(self.said, encoding="utf-8", errors="replace") as f:
                    raise OSError("no session could be begun: " + " / ".join(f.read().strip().splitlines()[-2:]))
            time.sleep(0.05)

    def ask(self, *words):
        r = subprocess.run([sys.executable, "-B", os.path.join(where.REPO, "kit", "guest", "guest.py"), "--home", self.home, "--as", "you", *words],
                           capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=120)
        return r.returncode == 0, (r.stdout + r.stderr).strip()

    def words(self, name):
        """What the window shows, once two looks agree, or after three seconds for one that never rests."""
        before, end = None, time.monotonic() + 3
        while True:
            now = self.ask("read", name)[1]
            if now == before or time.monotonic() > end:
                return now
            before = now
            time.sleep(0.25)

    def end(self):
        if self.run.poll() is None:
            self.ask("shutdown", "tried")
            try:
                self.run.wait(timeout=30)
            except subprocess.TimeoutExpired:
                self.run.kill()
                self.run.wait()
        shutil.rmtree(self.home, ignore_errors=True)


def indented(words):
    return "\n".join("    " + line for line in words.splitlines()) or "    (no words)"


def try_it(folder, repo, acts):
    at = made.find(folder, repo)
    if not at:
        return say("weaveros: there is no application in %s" % os.path.abspath(folder), True)
    pieces = pieces_of(at)
    if not pieces:
        return say("weaveros: it is not built yet: `%s weaveros.py make %s`" % (PYTHON, folder), True)
    if not os.path.isfile(os.path.join(where.built(), system.program("living-session"))):
        return say("weaveros: there is no session here to try it in: it comes with an installed WeaverOS, or with `%s weaveros.py build`" % PYTHON, True)
    try:
        s = Unseen()
    except OSError as e:
        return say("weaveros: %s" % e, True)
    try:
        for name, library in pieces.items():
            newer = [f for f in os.listdir(at) if f.endswith((".cpp", ".hpp", ".h")) and os.path.getmtime(os.path.join(at, f)) > os.path.getmtime(library)]
            if newer:
                say("(%s was changed after it was built, and this is what was built: `make` first)" % newer[0])
            assets = os.path.join(at, "assets")
            ok, said = s.ask("load", name, library, *(["--assets", assets] if os.path.isdir(assets) else []))
            if not ok:
                return say(said, True)
            say("%s begins, in a session of its own that no screen shows. On its window:\n%s" % (name, indented(s.words(name))))
            for act in acts:
                ok, said = s.ask("do", name, act)
                if not ok:
                    return say("%s: %s\nOn its window then:\n%s" % (act, said, indented(s.words(name))), True)
                time.sleep(0.1)
            shown = s.words(name)
            if acts:
                say("After %s:\n%s" % (" ".join(acts), indented(shown)))
            picture = os.path.join(os.path.dirname(library), name + ".png")
            ok, said = s.ask("picture", name, picture)
            s.ask("unload", name), s.ask("load", name, library, *(["--assets", assets] if os.path.isdir(assets) else []))
            again = s.words(name)
            say("Closed and opened again, it shows the same: what matters is kept." if again == shown else
                "Closed and opened again, it shows this. What is not as before is missing in ZEN_KEEP, unless it is for the moment alone, as an open question is:\n" + indented(again))
            say("A picture of it, to look at: %s" % picture if ok else said)
            trouble = [line for line in s.ask("notes", name)[1].splitlines() if "TROUBLE" in line]
            if trouble:
                return say("Something went wrong in it:\n" + "\n".join(trouble), True)
    finally:
        s.end()
    return 0
