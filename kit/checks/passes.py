"""passes: a guest from another account. It is tried from one account, with a data folder of the
guest's own and the session's home never named, as that account could not read it.

    python kit/checks/passes.py [--port 7709]

For kit/where.py, guest.py, lock.py, the MCP, weaveros.py's `pass` and the door (session/session.cpp).
"""
import argparse
import getpass
import hashlib
import json
import os
import shutil
import socket
import stat
import subprocess
import sys
import tempfile
import threading
import time
from multiprocessing import connection

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from trial import GUEST, REPO, system  # noqa: E402


def closed_to_others(file):
    """(whether the system lets nobody but its account, its maker and the system itself open it, what it says)"""
    if system.WINDOWS:
        rights = subprocess.run(["icacls", file], capture_output=True, text=True).stdout
        return "Users:" not in rights and "Everyone:" not in rights and "(I)" not in rights, rights
    modes = [stat.S_IMODE(os.stat(f).st_mode) for f in (file, os.path.dirname(file))]
    return modes == [0o600, 0o700], [oct(m) for m in modes]


def inbox(name, got):
    """An inbox as Claude Code has one, by that name; what comes is put into `got`. What this gives ends it."""
    if system.WINDOWS:
        listener = connection.Listener(name)

        def one():
            with listener.accept() as c:
                return c.recv_bytes()
    else:
        listener = socket.socket(socket.AF_UNIX)
        listener.bind(name)
        listener.listen()

        def one():
            with listener.accept()[0] as c:
                return b"".join(iter(lambda: c.recv(65536), b""))

    def hear():
        while True:
            try:
                got.append(one().decode("utf-8"))
            except (OSError, EOFError):
                return
    threading.Thread(target=hear, daemon=True).start()
    return listener.close


def a_claude(folder):
    """A program that is called as Claude Code is and runs Python: its file."""
    base = os.path.dirname(sys.executable)
    if not system.WINDOWS:
        return shutil.copy(os.path.realpath(sys.executable), os.path.join(folder, "claude"))
    for f in os.listdir(base):
        if f.lower() == "python.exe" or f.lower().endswith(".dll"):
            shutil.copy(os.path.join(base, f), os.path.join(folder, "claude.exe" if f.lower() == "python.exe" else f))
    return os.path.join(folder, "claude.exe")


def write_no_more(folder):
    """This account may write nothing in this folder, until what this gives is called."""
    if not system.WINDOWS:
        os.chmod(folder, 0o500)
        for each in os.listdir(folder):
            os.chmod(os.path.join(folder, each), 0o500)
        return lambda: [os.chmod(f, 0o700) for f in (folder, *(os.path.join(folder, each) for each in os.listdir(folder)))]
    me = getpass.getuser()
    subprocess.run(["icacls", folder, "/deny", me + ":(OI)(CI)(WD,AD)"], capture_output=True)
    return lambda: subprocess.run(["icacls", folder, "/remove:d", me], capture_output=True)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--port", default="7709")
    a = p.parse_args()
    c = trial.Check()
    s = trial.Trial(a.port, "passes", guests=("joshua", "ada", "vision"))
    theirs = tempfile.mkdtemp(prefix="weaveros-other-account-")
    env = {k: v for k, v in os.environ.items() if k not in ("WEAVEROS_HOME", "GUEST_HOME", "GUEST_AS", "LOOM_SHARED",
                                                              "CLAUDE_CODE_MESSAGING_SOCKET", "CLAUDE_CODE_MESSAGING_TOKEN")}  # a try wakes nobody real
    env.update(WEAVEROS_DATA=theirs, PYTHONIOENCODING="utf-8")

    def there(*args, script=GUEST, text=None):
        """Said in the other account."""
        r = subprocess.run([sys.executable, "-B", script, *args], env=env, capture_output=True, text=True, encoding="utf-8", timeout=60, input=text)
        return r.stdout + r.stderr

    def mcp(*lines, checkout=None):
        """What the MCP answers each line, as a harness in that account asks it."""
        asks = [{"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}}]
        for i, line in enumerate(lines):
            words = {"line": line} if isinstance(line, str) else {"line": line[0], "text": line[1]}
            asks.append({"jsonrpc": "2.0", "id": i + 2, "method": "tools/call", "params": {"name": "send", "arguments": words}})
        said = there("--as", "vision", "--shared-only", *(["--checkout", checkout] if checkout else []), script=os.path.join(REPO, "kit", "mcp", "loom_mcp.py"),
                     text="".join(json.dumps(m) + "\n" for m in asks))
        answers = {m["id"]: m["result"] for m in map(json.loads, filter(lambda l: l.startswith("{"), said.splitlines()))}
        return [answers[i + 2]["content"][0]["text"] if i + 2 in answers else "(no answer)" for i in range(len(lines))]

    def make(*args):
        r = subprocess.run([sys.executable, "-B", os.path.join(REPO, "weaveros.py"), "--home", s.home, "pass", *args], capture_output=True, text=True, timeout=60)
        return r.returncode, r.stdout + r.stderr

    def row():
        return next(g for g in json.loads(s.read("guests.json"))["guests"] if g["name"] == "vision")

    rows = json.loads(s.read("guests.json"))
    rows["guests"][0]["person"] = True
    s.write("guests.json", rows)
    me = getpass.getuser()
    file = os.path.join(s.home, "passes", "vision.json")
    try:
        c.that("the session is up", s.start(), s.read("said.txt"))
        code, said = make("vision", "nobody-is-called-this")
        c.that("an account the system does not know gets no pass, and nothing changes", code == 1 and row().get("credential") == "secret-of-vision" and not os.path.exists(file), said)
        code, said = make("vision", me)
        c.that("a pass is made while the session runs", code == 0 and "take-pass" in said, said)
        with open(file, encoding="utf-8") as f:
            secret = json.load(f)["credential"]
        c.that("the session's own file holds its fingerprint and not the secret", row() == {"name": "vision", "credential_sha256": hashlib.sha256(secret.encode()).hexdigest()} and
               secret not in s.read("guests.json"), row())
        c.that("nobody but its account, its maker and the system may open the file", *closed_to_others(file))
        c.that("what let it in before does no more", "did not admit" in s.guest("status", who="vision", more=("--credential", "secret-of-vision")))
        c.that("nor does the fingerprint, which others can read", "did not admit" in s.guest("status", who="vision", more=("--credential", row()["credential_sha256"])))
        c.that("and whoever reads the session's home is told that it comes by its pass", "by its pass alone" in s.guest("status", who="vision"), s.guest("status", who="vision"))
        said = there("take-pass", file)
        c.that("the other account takes the pass, and is in", "guests connected: vision" in said, said)
        c.that("and it lies in no folder of this one any more", not os.path.exists(file) and os.path.exists(os.path.join(theirs, "passes", "vision.json")))
        c.that("however it is written", "guests connected: vision" in there("--as", "Vision", "status"), there("--as", "Vision", "status"))
        c.that("from then on its name is enough", "guests connected: vision" in there("--as", "vision", "status"), there("--as", "vision", "status"))
        if not system.WINDOWS:  # which does not tell whose program listens (docs/linux.md)
            kept = os.path.join(theirs, "passes", "vision.json")
            with open(kept, encoding="utf-8") as f:
                before = f.read()
            # Another account's program where the session was: this account's own stands in for it, as the pass says that
            # the session is somebody else's.
            heard = []
            with socket.create_server(("127.0.0.1", 0)) as stranger:
                stranger.settimeout(0.5)
                with open(kept, "w", encoding="utf-8") as f:
                    json.dump(dict(json.loads(before), of=os.getuid() + 1, listen="127.0.0.1:%d" % stranger.getsockname()[1]), f)

                def listens_for_it():
                    while True:
                        try:
                            with stranger.accept()[0] as one:
                                one.settimeout(1)
                                heard.append(one.recv(4096))
                        except TimeoutError:
                            pass
                        except OSError:
                            return
                threading.Thread(target=listens_for_it, daemon=True).start()
                said = there("--as", "vision", "status")
                locked = there("show", "--as", "vision", script=os.path.join(REPO, "kit", "lock.py"))
            c.that("where another account's program listens in the session's place, no secret is said to it", not any(heard) and "account" in said and "nothing was said" in said, (heard, said, locked))
            with open(kept, "w", encoding="utf-8") as f:
                f.write(before)
            c.that("and at its own door it is in as before", "guests connected: vision" in there("--as", "vision", "status"), there("--as", "vision", "status"))
        s.guest("post", "vision", "are you there?", who="joshua")
        c.that("letters reach it", "joshua -> vision: are you there?" in there("--as", "vision", "mail"), there("--as", "vision", "mail"))
        there("--as", "vision", "post", "joshua", "I am")
        c.that("and come from it", "vision -> joshua: I am" in s.guest("mail", who="joshua"), s.guest("mail", who="joshua"))
        lock = os.path.join(REPO, "kit", "lock.py")
        said = there("take", "--as", "vision", "--why", "reading", script=lock)
        c.that("it takes the session's lock", "taken" in said and "vision" in s.guest("send") + subprocess.run(
            [sys.executable, "-B", lock, "show", "--as", "ada", "--home", s.home], capture_output=True, text=True).stdout, said)
        there("release", "--as", "vision", script=lock)
        # The MCP, as a harness in that account starts it.
        asks = [{"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}}] + [
            {"jsonrpc": "2.0", "id": i + 2, "method": "tools/call", "params": {"name": n, "arguments": g}} for i, (n, g) in enumerate(
                (("send", {"line": "status"}), ("send", {"line": "log note seen from the other account"}), ("context", {}), ("inbox", {})))]
        said = there("--as", "vision", "--shared-only", script=os.path.join(REPO, "kit", "mcp", "loom_mcp.py"), text="".join(json.dumps(m) + "\n" for m in asks))
        answers = {m["id"]: m["result"] for m in map(json.loads, filter(lambda l: l.startswith("{"), said.splitlines()))}
        c.that("the MCP comes in the same way", len(answers) == 5 and "guests connected: vision" in answers[2]["content"][0]["text"] and
               not any(answers[i].get("isError") for i in (2, 3, 4, 5)), said[-1500:])
        c.that("and another agent reads what it noted", "[vision] seen from the other account" in s.guest("log", "find", "other account"))
        # What an agent does as it wakes and works, found by the first one that came in so (2026-12-23).
        said = mcp("log", "log 5", "log trouble", "log keeper", "missing a way to list the pieces by owner", "missing", "docs search zanzibar teapots", "lock")
        c.that("`log` is the session's, and not a file of this account's", "[vision] seen from the other account" in said[0] and "admitted guest" in said[0], said[0])
        c.that("`log 5` is its last five", len([l for l in said[1].splitlines() if l.startswith("#")]) == 5, said[1])
        c.that("`log trouble` asks the session too", "no session.log" not in said[2] and "refused" in said[2], said[2])
        c.that("a log only the other account has is said to be that", "session's own folder" in said[3], said[3])
        shared = s.guest("log", "find", "missing", who="ada")
        c.that("what it finds missing is counted where everyone sees it", "a way to list the pieces by owner" in shared and "a way to list the pieces by owner" in said[5], (shared, said[5]))
        c.that("so is what the docs did not say", "zanzibar teapots" in shared, shared)
        c.that("what lies uncommitted in another's checkout is not said to be its own", not any("not committed" in x for x in said), said)
        c.that("and the lock is told of", "free" in said[7] or "nobody" in said[7], said[7])
        closed = tempfile.mkdtemp(prefix="weaveros-closed-checkout-")
        os.makedirs(os.path.join(closed, "talk"))
        os.makedirs(os.path.join(closed, "reports"))
        again = write_no_more(closed)
        try:
            said = mcp(("talk draft a note", "its words"), "report add Here words", checkout=closed)
        finally:
            again()
            shutil.rmtree(closed, ignore_errors=True)
        c.that("a checkout it may not write in is said in words, with what to do", all("Traceback" not in x and "a clone of your own" in x for x in said[:1]), said)
        c.that("nothing of it was written into the clone", not os.path.exists(os.path.join(REPO, ".own", "vision")))
        # Letters as they come. First the way that needs nothing of the harness: a command that waits.
        waits = []
        waiting = threading.Thread(target=lambda: waits.append(there("--as", "vision", "mail", "--wait")))
        waiting.start()
        time.sleep(1.5)
        said = s.guest("post", "vision", "come back", who="joshua")
        waiting.join(20)
        c.that("a command that waits ends with the letter", waits and "joshua -> vision: come back" in waits[0] and "Wait again" in waits[0], waits)
        c.that("and the writer was told that it wakes its reader", "it wakes vision" in said, said)
        # Then the inbox of a Claude Code session: ours stands in for one, by its name and its inbox.
        name, got = r"\\.\pipe\weaveros-check-%d" % os.getpid() if system.WINDOWS else os.path.join(theirs, "inbox"), []
        close_inbox = inbox(name, got)
        claude = a_claude(theirs)
        run = "import subprocess, sys; subprocess.run([%r, '-B', %r, '--as', 'vision', '--shared-only'])" % (sys.executable, os.path.join(REPO, "kit", "mcp", "loom_mcp.py"))
        import loom_session.client as client
        with open(os.path.join(theirs, "passes", "vision.json"), encoding="utf-8") as f:
            mine = client.Connection("127.0.0.1:" + a.port, json.load(f)["credential"], claimed="vision+compat")
        for who, words in (("ada", "one"), ("ada", "two"), ("joshua", "three")):
            s.guest("post", "vision", words, who=who)
        for n in range(10):  # its own, which are no letters that wait for it
            mine.call("living.mail.Post", {"to": "joshua", "about": "", "text": "mine %d" % n, "tag": 0}, role="living.mail")
        mine.close()
        tries = []

        def listens():
            tries.append(s.guest("post", "vision", "try", who="ada"))
            return "it wakes vision" in tries[-1]
        harness = subprocess.Popen([claude, "-c", run], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                   env=dict(env, PYTHONHOME=sys.base_prefix, CLAUDE_CODE_MESSAGING_SOCKET=name, CLAUDE_CODE_MESSAGING_TOKEN="a-token"))
        try:
            c.that("an agent's harness listens as soon as it is up", trial.until(listens, 15), tries[-1:])
            s.guest("post", "vision", "Hello from the person", who="joshua")
            c.that("a person's letter wakes its session at once, in its own account", trial.until(lambda: any("Hello from the person" in g for g in got), 8), got)
            woke = next((g for g in got if "Hello from the person" in g), "")
            said = next((g for g in got if "came while you were away" in g), "")
            n = int(said.split(" letter(s) came")[0].split()[-1]) if said else -1
            c.that("what waited for it is counted without what it wrote itself", 3 <= n <= 3 + len(tries), (n, len(tries)))
            c.that("says who wrote it, as the session knows it, and how to answer", "the person of this session, joshua" in woke and "tell joshua" in woke and '"a-token"' in woke, woke)
        finally:
            harness.stdin.close()
            try:
                harness.wait(10)
            except subprocess.TimeoutExpired:
                harness.kill()
            close_inbox()
        c.that("once it has gone, a letter waits, and that is said", trial.until(lambda: "not here now" in s.guest("post", "vision", "still there?", who="ada"), 10))
        with open(os.path.join(theirs, "passes", "vision.json"), encoding="utf-8") as f:
            held = client.Connection("127.0.0.1:" + a.port, json.load(f)["credential"], claimed="vision+compat")
        held.poll(0.2)
        code, said = make("vision", me)

        def gone():
            try:
                held.poll(0.1)
            except Exception:  # noqa: BLE001 - however it hears of it
                return True
            return held.channel.closed
        c.that("and whoever is in by the one before is let go", trial.until(gone, 5))
        c.that("a new pass ends the one before", code == 0 and "did not admit" in there("--as", "vision", "status"), there("--as", "vision", "status"))
        there("take-pass", file)
        s.stop()
        said = there("take", "--as", "vision", "--why", "nobody is up", script=lock)
        c.that("with the session down it says so, and claims no lock", "does not answer" in said and not os.path.exists(os.path.join(theirs, "session", "lock.json")), said)
        c.that("a file that is no pass is refused in words", "is no pass" in there("take-pass", os.path.join(s.home, "guests.json")))
    finally:
        s.stop()
        shutil.rmtree(theirs, ignore_errors=True)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
