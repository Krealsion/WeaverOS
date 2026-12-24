"""accounts: what a session on Linux keeps from the machine's other accounts, tried with three real ones: the person, an
agent that has a pass, and a stranger. For core/secret, keeper/, session/main.cpp, kit/where.py and kit/guest.

    sudo python3 kit/checks/accounts.py [--accounts <person>,<agent>,<stranger>]

It is for root, as it makes the three accounts and takes them away again, with all that is theirs; those that are named
have to be there, and stay. What it needs of this checkout is copied to where each of them can read it.
"""
CHECK = {"needs": ["linux", "root"]}

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time

import trial
from trial import REPO, own, until, where

LISTENS = """import socket, sys
s = socket.create_server(("127.0.0.1", int(sys.argv[1]))); s.settimeout(8); print("listens", flush=True)
try:
    while True:
        c, _ = s.accept(); c.settimeout(1)
        try: print("heard", c.recv(4096), flush=True)
        except OSError: pass
except OSError: pass
"""

# One that listens for moments alone, so that who asks who listens there mostly sees nobody.
MOMENTS = """import socket, sys, time
end, n, heard = time.monotonic() + float(sys.argv[2]), 0, b""
while time.monotonic() < end:
    s = socket.socket(); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    try:
        s.bind(("127.0.0.1", int(sys.argv[1]))); s.listen(); n += 1; s.settimeout(0.004)
        c, _ = s.accept(); c.settimeout(0.3); heard += c.recv(4096); c.close()
    except OSError: pass
    s.close(); time.sleep(0.002)
print("moments", n, "heard", heard)
"""
COMES = """import sys, time
sys.path.insert(0, sys.argv[1])
import guest
end, n = time.monotonic() + float(sys.argv[4]), 0
while time.monotonic() < end:
    n += 1
    try: guest.come_in(sys.argv[2], sys.argv[3]).close()
    except guest.NoWay: pass
print("came", n)
"""


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--accounts", default="")
    a = p.parse_args()
    port = own.port()
    if trial.system.WINDOWS or os.geteuid() != 0:
        print("accounts: this is for Linux, and for root: it makes accounts", file=sys.stderr)
        return 2
    c = trial.Check()
    names = a.accounts.split(",") if a.accounts else ["weaveros-try-%s" % n for n in ("person", "agent", "stranger")]
    if not a.accounts:
        for n in names:
            subprocess.run(["useradd", "--create-home", "--shell", "/bin/sh", n], check=True)
    person, agent, stranger = names
    room = tempfile.mkdtemp(prefix="weaveros-accounts-")
    os.chmod(room, 0o755)
    here = os.path.join(room, "w")
    for folder, to in ((os.path.join(REPO, "kit"), "kit"), (where.built(), "session"), (where._written("loom_python"), "loom_python")):
        shutil.copytree(folder, os.path.join(here, to), ignore=shutil.ignore_patterns("CMakeFiles", "test-*", "__pycache__"))
    os.makedirs(os.path.join(here, "parts"))
    os.makedirs(os.path.join(here, "weaveros"))
    shutil.copy2(os.path.join(REPO, "build", "weaveros", "weaveros"), os.path.join(here, "weaveros"))
    shutil.copy2(where.keeper(), os.path.join(here, "parts"))
    shutil.copy2(os.path.join(REPO, "weaveros.py"), here)
    subprocess.run(["chmod", "-R", "a+rX", here])
    shared = os.path.join(room, "shared")  # where each account may make what it likes, as somebody set it up
    os.mkdir(shared)
    os.chmod(shared, 0o777)

    def says(who, *command):
        r = subprocess.run(["runuser", "-u", who, "--", "env", "HOME=" + os.path.expanduser("~" + who), *command], cwd="/", capture_output=True, text=True, errors="replace", timeout=60)
        return r.stdout + r.stderr

    def sh(who, line):
        return says(who, "sh", "-c", line)

    def weaveros(home, *words):
        return says(person, sys.executable, "-B", os.path.join(here, "weaveros.py"), "--home", home, *words)

    def guest(who, *words):
        return says(who, sys.executable, "-B", os.path.join(here, "kit", "guest", "guest.py"), *words)

    def session(home, seconds):
        with open(os.path.join(room, "said.txt"), "wb") as said:
            r = subprocess.Popen(["runuser", "-u", person, "--", "env", "HOME=" + os.path.expanduser("~" + person), os.path.join(here, "session", "living-session"),
                                  "--home", home, "--headless", "--after", str(seconds)], cwd="/", stdout=said, stderr=said)
        until(lambda: os.path.exists(os.path.join(home, "door.json")) or r.poll() is not None, 15)
        return r

    def said():
        with open(os.path.join(room, "said.txt"), encoding="utf-8", errors="replace") as f:
            return f.read()

    try:
        # ---- a home that the session makes ----
        home = os.path.join(shared, "home")
        sh(person, "umask 000; %s -B %s --home %s add ada --person --listen %d" % (sys.executable, os.path.join(here, "weaveros.py"), home, port))
        s = session(home, 60)
        c.that("the session is up", s.poll() is None and "guests connected: ada" in guest(person, "--home", home, "--as", "ada", "status"), said())
        seen = sh(stranger, "ls %s; cat %s/guests.json" % (home, home))
        c.that("another account reads nothing in its home, though its maker's files are open to all", seen.count("Permission denied") == 2, seen)
        inside = [os.path.join(d, n) for d, folders, files in os.walk(home) for n in folders + files]
        secret = [f for f in inside if f.endswith((".json", ".log")) and os.stat(f).st_mode & 0o077]
        c.that("and no file in it with a secret or a log is open to others by itself", inside and not secret, secret)

        # ---- a pass ----
        tmp = os.path.join(os.path.expanduser("~" + person), "weaveros-try-tmp")
        made = sh(person, "mkdir -p %s; TMPDIR=%s %s -B %s --home %s pass grace %s; rmdir %s" % (tmp, tmp, sys.executable, os.path.join(here, "weaveros.py"), home, agent, tmp))  # as an agent's shell has one
        file = made.rsplit('"', 2)[-2] if "take-pass" in made else ""
        c.that("a pass is read by the account it is for, and by no other", "Permission denied" in sh(stranger, "cat " + file) and '"credential"' in sh(agent, "cat " + file), made)
        c.that("which comes in by it", "guests connected: grace" in guest(agent, "take-pass", file) and "guests connected: grace" in guest(agent, "--as", "grace", "status"), made)
        shutil.rmtree(os.path.dirname(file), ignore_errors=True)
        guest(person, "--home", home, "--as", "ada", "shutdown", "a try")
        s.wait(15)
        heard = []
        takes = threading.Thread(target=lambda: heard.append(says(stranger, sys.executable, "-c", LISTENS, str(port))))
        takes.start()
        until(lambda: trial.system.who_listens(port) is not None)
        told = guest(person, "--home", home, "--as", "ada", "status"), guest(agent, "--as", "grace", "status")
        takes.join()
        c.that("whoever takes the session's port while it is down is told no secret", "listens" in heard[0] and "heard" not in heard[0] and all("nothing was said" in t for t in told), (heard, told))
        # The terminal comes in by itself, over and over, for as long as it is open; and with no window it does so too.
        heard.clear()
        takes = threading.Thread(target=lambda: heard.append(says(stranger, sys.executable, "-c", LISTENS, str(port))))
        takes.start()
        until(lambda: trial.system.who_listens(port) is not None)
        data = os.path.join(shared, "data")
        sh(person, """umask 077; mkdir -p %s/terminal; echo '{"name": "ada", "prose_to": ""}' > %s/terminal/settings.json""" % (data, data))
        told = says(person, "env", "WEAVEROS_DATA=" + data, "WEAVEROS_HOME=" + home, "WEAVEROS_TERMINAL_TOLD=%s/told.json" % data, os.path.join(here, "weaveros", "weaveros"), "--headless", "--silent", "--after", "4")
        takes.join()
        shows = sh(person, "cat %s/told.json" % data)
        # Its connection is made, and then asked about: whoever took it hears nothing.
        c.that("nor by the terminal, which says who is there", "listens" in heard[0] and "heard" not in heard[0].replace("heard b''", "") and "nothing was said" in shows, (heard, told[-300:], shows[-600:]))
        lines = []
        kit = os.path.join(here, "kit", "guest")
        those = [threading.Thread(target=lambda each=each: lines.append(says(*each))) for each in (
            (stranger, sys.executable, "-c", MOMENTS, str(port), "20"), (person, sys.executable, "-B", "-c", COMES, kit, "ada", home, "19"), (agent, sys.executable, "-B", "-c", COMES, kit, "grace", "", "19"))]
        for t in those:
            t.start()
        for t in those:
            t.join()
        c.that("nor is one that listens for moments alone", any("moments" in l and l.strip().endswith("heard b''") for l in lines) and sum(l.startswith("came") for l in lines) == 2, lines)
        with_port = threading.Thread(target=lambda: says(stranger, sys.executable, "-c", LISTENS, str(port)))
        with_port.start()
        until(lambda: trial.system.who_listens(port) is not None)
        late = session(home, 5)
        late.wait(15)
        with_port.join()
        c.that("and the session that finds them there says whose program it is", late.returncode == 1 and stranger in said(), said())

        # ---- a folder that was there before, and open ----
        for n, (what, lay) in enumerate((("a file that they can read", "touch guests.json.tmp; chmod 666 guests.json.tmp"), ("a link to one of the person's", "ln -s %s guests.json.tmp" % os.path.join(shared, "precious")),
                                         ("guests of their own", """echo '{"listen": "%d", "guests": [{"name": "mallory", "credential": "x", "person": true}]}' > guests.json""" % port))):
            there = os.path.join(shared, "open-%d" % n)
            sh(person, "echo mine > %s; mkdir -m 777 %s; chmod 777 %s" % (os.path.join(shared, "precious"), there, there))
            sh(stranger, "cd %s; %s" % (there, lay))
            words = weaveros(there, "add", "ada", "--person", "--listen", str(port))
            with open(os.path.join(shared, "precious"), encoding="utf-8") as f:
                c.that("nothing is written where another account laid %s" % what, stranger in words and "may come in" not in words and f.read() == "mine\n", words)
            s = session(there, 3)
            c.that("and no session begins there", s.wait(15) == 1 and not os.path.exists(os.path.join(there, "door.json")), said())
        weaveros(os.path.join(shared, "beside"), "add", "ada", "--person", "--listen", str(port))
        sh(stranger, "echo '{}' > %s" % os.path.join(shared, "beside.decisions.json"))
        s = session(os.path.join(shared, "beside"), 3)
        c.that("nor one whose decisions another account wrote", s.wait(15) == 1 and stranger in said(), said())
    finally:
        if not a.accounts:
            for n in names:
                subprocess.run(["pkill", "-KILL", "-u", n])
            time.sleep(0.5)
            for n in names:
                subprocess.run(["userdel", "--remove", n], capture_output=True)
        shutil.rmtree(room, ignore_errors=True)
    return c.done()


if __name__ == "__main__":
    raise SystemExit(main())
