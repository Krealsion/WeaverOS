"""fresh_linux: what is handed out for Linux, built and tried in systems that are new each time. It runs on Windows, by WSL.

    python release/linux/fresh_linux.py build --to <folder>      the .tar.gz, the .deb and install.sh, on the oldest system they
                                                                 are to run on. Every source has to be committed
    python release/linux/fresh_linux.py try --from <folder>      each system by each way, from nothing to a terminal whose
                                                                 session answers `status`, with a stopwatch
        --only debian,fedora   --ways package,for-me,clone       some of it
        --newer <folder>       then a newer one over it, while the session runs
    python release/linux/fresh_linux.py clean                    takes away every system that this made

Each system is the maker's own image, held against the checksum below, and is called `rel-<system>-<way>`: this touches no
other. Its disk and all else lie in --work (build/fresh-linux). A window that opens in one of them comes up on a display
that no screen shows: WSL's own way to Windows' desktop is taken away before anything runs there.

What it leaves on Windows: nothing but that folder. `clean` takes the Start menu entries, which WSL makes itself, too.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import time
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))

#: The images, as `wsl --install` itself gets them (Microsoft's DistributionInfo.json), looked up on 24 December 2026.
SYSTEMS = {
    "ubuntu2404": ("Ubuntu 24.04", "https://releases.ubuntu.com/24.04.5/ubuntu-24.04.5-wsl-amd64.wsl", "bb415d824822c4b878125729af451a5d18fb13d1cf5cbed9a7393ad64ac6039e"),
    "ubuntu2604": ("Ubuntu 26.04", "https://releases.ubuntu.com/26.04.1/ubuntu-26.04.1-wsl-amd64.wsl", "48d56724b5c8e60f24893e83e73bbb58c60b3ca22fba3da977075420acd54104"),
    "debian": ("Debian 13", "https://salsa.debian.org/debian/WSL/-/jobs/9606244/artifacts/raw/Debian_WSL_AMD64_v1.26.0.0.wsl", "5ec7dc68216e75d1d4d4761474e99d8461a98d316537110314b137122a879e0f"),
    "fedora": ("Fedora 45", "https://download.fedoraproject.org/pub/fedora/linux/releases/45/Container/x86_64/images/Fedora-WSL-Base-45-1.4.x86_64.wsl", "d20e476140d4cb121b85b1ad2b8fd6bf9fc2750140a7212ad4051ae3c6bd1e23"),
}
OLDEST = "ubuntu2404"
#: What each is tried by: the package and install.sh's own choice, install.sh for one person, and a clone.
WAYS = {"ubuntu2404": ("package", "for-me", "clone"), "ubuntu2604": ("package", "for-me", "clone"), "debian": ("package", "for-me"), "fedora": ("for-me",)}

#: What building takes on the oldest one. The -dev packages are SDL's, which finds by them what it can open windows and
#: play sounds with; none of them is wanted where it runs.
BUILD_TOOLS = ("g++-14 gcc make cmake ninja-build git python3 pkg-config "
               "libasound2-dev libpulse-dev libpipewire-0.3-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev "
               "libxkbcommon-dev libdrm-dev libgbm-dev libgl1-mesa-dev libgles2-mesa-dev libegl1-mesa-dev libdbus-1-dev libibus-1.0-dev libudev-dev libwayland-dev libdecor-0-dev")
#: And what looks at the others from there: a display that nobody sees, and hands for it.
DISPLAY_TOOLS = "xvfb openbox xdotool xinput x11-utils imagemagick"

SHARED, NUMBER = "/mnt/wsl/weaveros-fresh", 91  # every system of WSL sees this folder: so the display's socket lies in it
PERSON, PORT = "ada", 21010

NO_SCREEN = r"""if [ -e /tmp/.X11-unix/X%d ] && [ ! -e /tmp/.X11-unix/X0 ] && [ -z "$(ls -A /mnt/wslg 2>/dev/null)" ]; then exit 0; fi # done already
for i in 1 2 3; do umount -l /tmp/.X11-unix 2>/dev/null; done
umount -l /mnt/wslg/distro /mnt/wslg/versions.txt /mnt/wslg/doc /mnt/wslg/run/user/0 2>/dev/null; umount -l /mnt/wslg 2>/dev/null
rm -f /run/user/*/wayland-0 /run/user/*/wayland-0.lock; [ ! -L /tmp/.X11-unix ] || rm /tmp/.X11-unix; mkdir -p /tmp/.X11-unix; chmod 1777 /tmp/.X11-unix
if [ -e /tmp/.X11-unix/X0 ] || [ -n "$(ls -A /mnt/wslg 2>/dev/null)" ] || grep -q '@/tmp/.X11-unix/X0' /proc/net/unix; then exit 99; fi
""" % NUMBER


#: Answers what the setup asks, as somebody does who wants it all: Enter, but for their name, and at the very end `q`. It
#: says each question once more at its end.
ANSWERS = r"""
import os, pty, re, select, sys
pid, tty = pty.fork()
if pid == 0:
    os.execvp(sys.argv[2], sys.argv[2:])
plain = lambda b: re.sub(r"\x1b\[[0-9;]*m", "", b.decode("utf-8", "replace")).replace("\r", "")
said, seen, asked = b"", 0, []
while True:
    try:
        some = os.read(tty, 65536)
    except OSError:
        break
    if not some:
        break
    os.write(1, some)
    said += some
    prompt = re.search(rb"[^\r\n]*> $", said[seen:])
    if prompt and not select.select([tty], [], [], 0.4)[0]:
        words = plain(prompt.group()).strip()
        title = ([line for line in plain(said[:seen + prompt.start()]).split("\n") if line and not line.startswith(" ")] or [""])[-1]
        asked.append("%s: %s" % (title, words))
        seen = len(said)
        name = "name" in title.lower() and "agent" not in title.lower()
        os.write(tty, (sys.argv[1] if name else "q" if "open the terminal now" in words else "").encode() + b"\n")
        if len(asked) > 25:
            break
print("\nASKED " + "\nASKED ".join(asked))
sys.exit(os.waitstatus_to_exitcode(os.waitpid(pid, 0)[1]))
"""


def there(path):
    """A file of Windows', as WSL calls it."""
    path = os.path.abspath(path).replace("\\", "/")
    return "/mnt/%s%s" % (path[0].lower(), path[2:])


class System:
    """One Linux of its own, which begins as its maker gives it out."""

    def __init__(self, name, work):
        assert name.startswith("rel-")
        self.name, self.work = name, work

    def _wsl(self, *words, **more):
        return subprocess.run(["wsl.exe", *words], **more)

    def make(self, image):
        self.take_away()
        folder = os.path.join(self.work, "systems", self.name)
        os.makedirs(folder)
        r = self._wsl("--import", self.name, folder, image, "--version", "2", capture_output=True)
        if r.returncode:
            raise SystemExit("%s could not be made: %s" % (self.name, (r.stdout + r.stderr).replace(b"\0", b"").decode(errors="replace")))
        return self

    def take_away(self):
        self._wsl("--unregister", self.name, capture_output=True)
        shutil.rmtree(os.path.join(self.work, "systems", self.name), ignore_errors=True)
        shutil.rmtree(os.path.join(os.environ["APPDATA"], "Microsoft", "Windows", "Start Menu", "Programs", self.name), ignore_errors=True)

    def _script(self, words):
        folder = os.path.join(self.work, "scripts")
        os.makedirs(folder, exist_ok=True)
        path = os.path.join(folder, "%s-%d.sh" % (self.name, time.monotonic_ns()))
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(words)
        return path

    def run(self, words, user="root", seconds=1800, typed=None):
        """(what it ended with, what it said) of a script there. Not one line of it runs where the PC's screen can be reached."""
        first = self._script(NO_SCREEN)
        r = self._wsl("-d", self.name, "-u", "root", "--exec", "sh", there(first), capture_output=True)
        os.remove(first)
        if r.returncode:
            raise SystemExit("%s can still reach the screen of this PC, so nothing is run in it" % self.name)
        path = self._script("unset DISPLAY WAYLAND_DISPLAY PULSE_SERVER WSL2_GUI_APPS_ENABLED\n" + words)
        try:
            r = self._wsl("-d", self.name, "-u", user, "--cd", "~", "--exec", "bash", "-l", there(path), input=(typed or "").encode(), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=seconds)
        finally:
            os.remove(path)
        lines = [line for line in r.stdout.decode("utf-8", "replace").replace("\r", "").split("\n") if not line.startswith("wsl: Failed to mount")]
        return r.returncode, "\n".join(lines).strip("\n")

    def must(self, words, **how):
        code, said = self.run(words, **how)
        if code:
            raise SystemExit("%s: that went wrong (%d):\n%s" % (self.name, code, said[-3000:]))
        return said


def image_of(system, work):
    title, url, sha = SYSTEMS[system]
    folder = os.path.join(work, "images")
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, system + ".wsl")

    def right():
        if not os.path.isfile(path):
            return False
        with open(path, "rb") as f:
            return hashlib.file_digest(f, "sha256").hexdigest() == sha
    if not right():
        print("fetching %s: %s" % (title, url), flush=True)
        with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "curl/8"})) as f, open(path + ".part", "wb") as out:
            shutil.copyfileobj(f, out, 1 << 20)
        os.replace(path + ".part", path)
        if not right():
            raise SystemExit("%s is not the file whose checksum stands here: %s" % (path, sha))
    return path


def tools(work, new=False):
    """The oldest system with all that building takes, and the display that nobody sees. It is made once, and kept."""
    s = System("rel-build", work)
    if new or s._wsl("-d", s.name, "--exec", "true", capture_output=True).returncode:
        s.make(image_of(OLDEST, work))
    s.must("command -v Xvfb g++-14 >/dev/null || { export DEBIAN_FRONTEND=noninteractive; apt-get update -q && apt-get install -y -q --no-install-recommends %s %s; }\n"
           "id builder >/dev/null 2>&1 || useradd -m -s /bin/bash builder\n" % (BUILD_TOOLS, DISPLAY_TOOLS))
    return s


# ---- building ----

def build(a):
    sources = {"weaveros": REPO, "loom": a.loom or os.path.join(REPO, "..", "loom"), "zengine": a.zengine or os.path.join(REPO, "..", "zengine")}
    for name, folder in sources.items():
        r = subprocess.run(["git", "-C", folder, "status", "--porcelain", "--untracked-files=no"], capture_output=True, text=True)
        if r.returncode or (r.stdout and not a.changed):
            print("%s at %s %s" % (name, folder, "is no clone" if r.returncode else "has changes that are not committed: nothing is built of it"), file=sys.stderr)
            return 1
    # Their commits as they are now: the system takes minutes to be made, and somebody may commit meanwhile.
    commits = {name: subprocess.run(["git", "-C", folder, "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip() for name, folder in sources.items()}
    print("of " + ", ".join("%s %s" % (name, commit[:12]) for name, commit in commits.items()), flush=True)
    s = tools(a.work, a.new)
    began = time.monotonic()
    # A clone of each, on the system's own disk: it has what is committed and nothing else, and is quick to read.
    lines = ["set -e", "git config --global safe.directory '*'", "rm -rf ~/release; mkdir ~/release; cd ~/release"]
    for name, folder in sources.items():
        lines.append("git clone -q '%s' %s && git -C %s checkout -q %s" % (there(folder), name, name, commits[name]))
        if a.changed:
            lines.append("git -C '%s' diff --binary HEAD | git -C %s apply --allow-empty" % (there(folder), name))
    lines += ["""echo '{"loom": {"from": "path", "path": "../loom"}, "zengine": {"from": "path", "path": "../zengine"}}' > weaveros/weaveros.local.json""", "cd weaveros",
              "export CC=gcc CXX=g++-14 CMAKE_BUILD_PARALLEL_LEVEL=%d SOURCE_DATE_EPOCH=$(git log -1 --format=%%ct)" % a.cores,
              "cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DWEAVEROS_OWN_SDL=ON %s> conf.txt 2>&1 || { tail -30 conf.txt; exit 1; }" % ("-DWEAVEROS_FIRST_STEPS='%s' " % there(a.tutorial) if a.tutorial else ""),
              "cmake --build build --target weaveros-ship > build.txt 2>&1 || { grep -E 'error|FAILED' build.txt | head -20; exit 1; }",
              "python3 release/linux/pack.py build/ship/weaveros --to dist", "cp dist/* '%s/'" % there(a.to)]
    os.makedirs(a.to, exist_ok=True)
    print(s.must("\n".join(lines), user="builder"))
    print("built in %.0f s, into %s" % (time.monotonic() - began, a.to))
    return 0


# ---- trying ----

class Display:
    """A display that no screen shows, in the system that builds, for the windows of all the others."""

    def __init__(self, system):
        self.s = system
        system.must("mkdir -p %(d)s && chmod 1777 %(d)s && mount --bind %(d)s /tmp/.X11-unix" % {"d": SHARED})
        # It is held up by a `wsl.exe` of its own, as a system without one is put to sleep.
        self.held = subprocess.Popen(["wsl.exe", "-d", system.name, "-u", "builder", "--exec", "sh", "-c", "Xvfb :%d -screen 0 1600x900x24 -nolisten tcp & sleep 1; DISPLAY=:%d openbox & wait" % (NUMBER, NUMBER)],
                                     stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        until(lambda: self.ask("xdotool get_desktop")[0] == 0, 20)

    def ask(self, line):
        r = subprocess.run(["wsl.exe", "-d", self.s.name, "-u", "builder", "--exec", "sh", "-c", "DISPLAY=:%d %s" % (NUMBER, line)], capture_output=True, text=True, errors="replace")
        return r.returncode, r.stdout.strip()

    def enter(self, words=""):
        if words == "Escape":
            return self.ask("xdotool key Escape")
        self.ask("sh -c '%sxdotool key Return'" % ("xdotool type --delay 15 \"%s\"; sleep 0.4; " % words if words else ""))

    def by_hand(self, title, *keys):
        """Keys in the window of that title, pressed as the display's own keyboard does it: the session's dialog tells that
        from a program's press, and takes nothing of the latter (kit/checks/unseen.py)."""
        if not until(lambda: self.ask("xdotool search --onlyvisible --name '%s'" % title)[1], 30):
            return False
        time.sleep(2)  # nothing is taken in its first moment
        self.ask("sh -c 'xdotool windowactivate $(xdotool search --onlyvisible --name \"%s\" | tail -n 1)'" % title)
        time.sleep(1.5)
        code, said = self.ask("python3 -B -c 'import sys, types, os, subprocess; sys.path.insert(0, \"%s\"); import unseen; "
                              "me = types.SimpleNamespace(env=dict(os.environ), ask=lambda *line: subprocess.run(line, capture_output=True, text=True).stdout.strip()); "
                              "[unseen.X11.by_hand(me, (\"keyboard\", unseen.KEYS[k], True), (\"keyboard\", unseen.KEYS[k], False)) for k in sys.argv[1:]]' %s" % (there(os.path.join(REPO, "kit", "checks")), " ".join(keys)))
        return code == 0

    def picture(self, path):
        self.ask("import -window root '%s'" % there(path))

    def end(self):
        self.held.terminate()


def until(test, seconds, every=0.3):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if test():
            return True
        time.sleep(every)
    return bool(test())


class Trial:
    """One system by one way: what was typed, what was asked, how long each part took, and whether it came to a session
    that answers."""

    def __init__(self, system, way, a, display):
        self.system, self.way, self.a, self.d = system, way, a, display
        self.s = System("rel-%s-%s" % (system, way), a.work)
        self.rows, self.questions, self.wrong = [], [], []
        self.said = ""

    def part(self, what, words, **how):
        began = time.monotonic()
        code, said = self.s.run(words, **how)
        self.rows.append((what, time.monotonic() - began))
        self.said += "\n==== %s (%.0f s, ended with %d)\n%s\n" % (what, self.rows[-1][1], code, said)
        return code, said

    def that(self, what, held, saw=""):
        print("    %s  %s%s" % ("held  " if held else "FAILED", what, "" if held else "   (saw: %s)" % str(saw)[-700:]), flush=True)
        if not held:
            self.wrong.append(what)
        return held

    def person(self):
        """The account that each of them asks for at its first start, with the right to be an administrator as there; only
        that no password is asked for here, which is one question more for a person."""
        self.s.must("id %(p)s >/dev/null 2>&1 || useradd -m -s /bin/bash -u 1000 %(p)s; for g in sudo wheel; do ! getent group $g >/dev/null || usermod -aG $g %(p)s; done\n"
                    "mkdir -p /etc/sudoers.d; echo '%(p)s ALL=(ALL) NOPASSWD:ALL' > /etc/sudoers.d/trial; chmod 440 /etc/sudoers.d/trial\n"
                    "mount --bind %(d)s /tmp/.X11-unix" % {"p": PERSON, "d": SHARED})
        # A port of its own, as every system of WSL has one 127.0.0.1 and it is Windows' as well.
        self.s.must("mkdir -p ~/.weaveros/session && chmod 700 ~/.weaveros ~/.weaveros/session && echo '{\"listen\": \"%d\", \"guests\": []}' > ~/.weaveros/session/guests.json" % PORT, user=PERSON)

    def told(self):
        code, said = self.s.run("cat ~/told.json 2>/dev/null", user=PERSON)
        try:
            return json.loads(said)
        except ValueError:
            return {}

    def install(self, folder, what):
        """By install.sh, from the folder where the person's browser put it, with Enter for its one question."""
        self.s.must("mkdir -p ~/Downloads && cp '%s'/* ~/Downloads/" % there(folder), user=PERSON)
        line = "sh install.sh" + (" --for-me" if self.way == "for-me" else "")
        code, said = self.part(what + ": " + line, "cd ~/Downloads; if command -v script >/dev/null; then script -qec '%s' /dev/null; else %s --yes; fi" % (line, line), user=PERSON, typed="\n")
        self.questions += re.findall(r"Enter: do that.*", said)[:1] or ["install.sh: Enter (there is no `script` here to give it a terminal, so it was told --yes)"]
        return self.that(what + ": " + line, code == 0 and "is here." in said, said)

    def clone(self):
        """As the pages have it: Git, the clone, and `python3 weaveros.py setup`. The three repositories are read from this PC,
        by their own addresses, so what is tried is what is committed here and may not be out yet."""
        bare, lines = os.path.join(self.a.work, "repositories"), []
        for name, folder in (("WeaverOS", REPO), ("Loom", self.a.loom), ("Zengine", self.a.zengine)):
            to = os.path.join(bare, name + ".git")
            if not os.path.isdir(to):
                subprocess.run(["git", "init", "-q", "--bare", to], check=True)
            subprocess.run(["git", "-C", to, "fetch", "-q", "--force", os.path.abspath(folder), "HEAD:refs/heads/main"], check=True)
            subprocess.run(["git", "-C", to, "symbolic-ref", "HEAD", "refs/heads/main"], check=True)
            lines.append("git config --global url.%s.insteadOf https://github.com/Krealsion/%s.git" % (there(to), name))
        code, said = self.part("git clone", "command -v git python3 >/dev/null || { sudo apt-get update -q && sudo apt-get install -y -q git python3; }\n%s\n"
                               "git config --global safe.directory '*'; git config --global advice.detachedHead false\n"
                               "git clone https://github.com/Krealsion/WeaverOS.git" % "\n".join(lines), user=PERSON)
        if not self.that("git clone", code == 0, said):
            return False
        with open(os.path.join(self.a.work, "answers.py"), "w", encoding="utf-8", newline="\n") as f:
            f.write(ANSWERS)
        code, said = self.part("python3 weaveros.py setup", "cd ~/WeaverOS; export DISPLAY=:%d TERM=xterm %s; python3 '%s' %s python3 weaveros.py setup" %
                               (NUMBER, "CMAKE_BUILD_PARALLEL_LEVEL=%d" % self.a.cores if self.a.cores else "", there(os.path.join(self.a.work, "answers.py")), PERSON), user=PERSON, seconds=5400)
        self.questions += re.findall(r"^ASKED (.*)", said, re.M)
        return self.that("python3 weaveros.py setup goes to its end", code == 0 and "All is there." in said, said)

    def first(self):
        """Its first opening: the two questions of its card, and the session."""
        cloned = self.way == "clone"
        program = "~/WeaverOS/build/weaveros/weaveros" if cloned else "weaveros"
        began = time.monotonic()
        self.held = subprocess.Popen(["wsl.exe", "-d", self.s.name, "-u", PERSON, "--cd", "~", "--exec", "bash", "-lc",
                                      "unset WAYLAND_DISPLAY PULSE_SERVER; export DISPLAY=:%d WEAVEROS_TERMINAL_TOLD=$HOME/told.json; %s > ~/opened.txt 2>&1; echo ended $? >> ~/opened.txt; sleep 1000" % (NUMBER, program)],
                                     stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        card = lambda words: until(lambda: words in self.told().get("card", "") and "(waits)" not in self.told()["card"], 25)  # noqa: E731
        if cloned:  # the setup asked already, and started the session
            up = until(lambda: "the session let you in" in json.dumps(self.told().get("said", "")), 25)
            self.rows.append(("the terminal opened, until the session lets one in", time.monotonic() - began))
            self.that("the terminal opens, and the session that the setup started lets them in", up, (self.told(), self.s.run("cat ~/opened.txt", user=PERSON)[1]))
            if card("Where do you want to begin?"):
                self.d.enter("Escape")
            return self.status() and up
        if not self.that("`weaveros` opens, and asks for a name", card("What is your name?"), self.s.run("cat ~/opened.txt", user=PERSON)[1]):
            return False
        self.rows.append(("`weaveros` typed, until its card is there", time.monotonic() - began))
        self.questions += ["What is your name? (Enter: as the account is called)"]
        self.picture("card")
        began = time.monotonic()
        self.d.enter()
        self.that("and whether it may say that there is a newer one", card("Shall I tell you when there is a newer WeaverOS?"), self.told())
        self.questions += ["Shall I tell you when there is a newer WeaverOS? (Enter: yes)"]
        self.d.enter()
        self.that("that is all it asks, and shows what there is to begin with", card("Where do you want to begin?"), self.told())
        up = until(lambda: "the session let you in as %s" % PERSON in self.everything(), 40)
        self.rows.append(("the session, until it lets one in", time.monotonic() - began))
        self.that("the session is started meanwhile, and lets them in", up, self.told())
        self.picture("begin")
        if self.a.tutorial:
            began = time.monotonic()
            self.d.enter()
            self.questions += ["Where do you want to begin? (Enter: the tutorial)", "the session's dialog: may the tutorial run?"]
            self.that("the tutorial is chosen, and the session asks in its dialog", self.d.by_hand("WeaverOS asks you", "Tab", "Return"), self.told())
            self.that("allowed, it opens", until(lambda: self.d.ask("xdotool search --onlyvisible --name ^First")[1], 20), (self.told(), self.d.ask("xdotool search --onlyvisible --name . getwindowname %@")[1]))
            self.rows.append(("the tutorial, chosen and allowed, until it is open", time.monotonic() - began))
            time.sleep(1.5)
            self.picture("tutorial")
            self.s.run("DISPLAY=:%d weaveros" % NUMBER, user=PERSON)  # opening it once more brings it back, as it went away for that window
        else:
            self.d.enter("Escape")
        return self.status() and up

    def where(self):
        """The terminal's window on that display: left, top, width."""
        said = self.d.ask("sh -c 'xwininfo -id $(xdotool search --onlyvisible --name ^WeaverOS$ | tail -n 1)'")[1]
        return [int(n) for n in re.findall(r"(?:Absolute upper-left [XY]|Width): *(-?\d+)", said)]

    def status(self):
        self.d.enter("status")
        self.that("it lies across the top of the screen", self.where() == [0, 0, 1600], self.where())
        held = self.that("and answers `status`", until(lambda: "since 20" in json.dumps(self.told().get("said", "")), 15), self.told())
        self.picture("status")
        return held

    def everything(self):
        return json.dumps(self.told().get("said", ""))

    def newer(self):
        """A newer one over it while the session runs: that goes on as it was, and in the newer one once its person says so."""
        runs = lambda: self.s.run("cat ~/.weaveros/session/door.json", user=PERSON)[1]  # noqa: E731
        before = runs()
        if not self.install(self.a.newer, "a newer one over it"):
            return
        self.that("it says that the session goes on in the older one, and how to have it in the newer", "update a newer build" in self.said.split("==== a newer one over it")[-1], self.said[-900:])
        self.that("and it does: the same process", runs() == before, (before, runs()))
        self.that("the terminal that is open says that a newer one is there", until(lambda: "A newer WeaverOS is here" in self.everything(), 20), self.everything())
        began = time.monotonic()
        self.d.enter("update a newer build")
        self.that("`update` asks in the session's dialog", self.d.by_hand("WeaverOS asks you", "Tab", "Return"))
        self.picture("update")
        self.that("and nothing is called refused that only waits", "efused" not in self.everything(), self.everything())
        self.that("allowed, the session runs the newer one, and is the same process still", until(lambda: "the new core runs, and everything came back in it" in self.everything(), 60) and runs().split('"pid"')[-1][:12] == before.split('"pid"')[-1][:12], self.everything())
        self.rows.append(("`update a newer build`, with its answer in the dialog", time.monotonic() - began))
        self.picture("newer")

    def taken_away(self):
        """As it was said when it came."""
        line = "sudo apt-get remove -y weaveros" if self.way == "package" else "sh ~/.local/opt/weaveros/install.sh --remove" + ("" if self.scripted() else " --yes")
        code, said = self.part("taking it away: " + line, "script -qec '%s' /dev/null" % line if self.scripted() else line, user=PERSON, typed="\n")
        self.that("taking it away: " + line, code == 0, said)
        code, left = self.s.run("ls -d /opt/weaveros /usr/bin/weaveros ~/.local/opt/weaveros ~/.local/bin/weaveros ~/.local/share/applications/weaveros.desktop /usr/share/applications/weaveros.desktop 2>/dev/null; ls -d ~/.weaveros/session/guests.json", user=PERSON)
        self.that("nothing of it is left, and what the person has is there", left.split() == ["/home/%s/.weaveros/session/guests.json" % PERSON], left)
        self.that("and that is said", ".weaveros" in said and "stay" in said, said)

    def scripted(self):
        """Whether `script` is there, which gives a line a terminal, as a person's has one."""
        return self.s.run("command -v script >/dev/null", user=PERSON)[0] == 0

    def picture(self, name):
        folder = os.path.join(self.a.work, "pictures")
        os.makedirs(folder, exist_ok=True)
        self.d.picture(os.path.join(folder, "%s-%s-%s.png" % (self.system, self.way, name)))

    def go(self):
        print("%s, %s" % (SYSTEMS[self.system][0], self.way), flush=True)
        self.held = None
        self.s.make(image_of(self.system, self.a.work))
        try:
            self.person()
            if (self.clone() if self.way == "clone" else self.install(self.a.files, "install")):
                if self.first() and self.a.newer and self.way != "clone":
                    self.newer()
                if self.way != "clone":
                    self.taken_away()
        finally:
            if self.held:
                self.held.terminate()
            folder = os.path.join(self.a.work, "said")
            os.makedirs(folder, exist_ok=True)
            with open(os.path.join(folder, self.s.name + ".txt"), "w", encoding="utf-8", newline="\n") as f:
                f.write(self.said)
            if not self.a.keep:
                self.s.take_away()
        for what, seconds in self.rows:
            print("    %5.0f s  %s" % (seconds, what))
        print("    asked   %d: %s" % (len(self.questions), "; ".join(q.strip() for q in self.questions)), flush=True)
        return not self.wrong


def try_all(a):
    a.files = a.files and os.path.abspath(a.files)
    todo = [(s, w) for s in (a.only.split(",") if a.only else SYSTEMS) for w in (a.ways.split(",") if a.ways else WAYS[s]) if w in WAYS[s]]
    if a.files:  # whether the tutorial came along decides what the first start shows
        with tarfile.open(next(os.path.join(a.files, f) for f in os.listdir(a.files) if f.endswith("-linux-x64.tar.gz"))) as t:
            a.tutorial = any(n.endswith("/pieces/first-steps.zip") for n in t.getnames())
    display = Display(tools(a.work))
    try:
        held = {(s, w): Trial(s, w, a, display).go() for s, w in todo}
    finally:
        display.end()
    print("%d of %d held%s" % (sum(held.values()), len(held), "" if all(held.values()) else ": not " + ", ".join("%s by %s" % k for k, v in held.items() if not v)))
    return 0 if all(held.values()) else 1


def clean(a):
    r = subprocess.run(["wsl.exe", "--list", "--quiet"], capture_output=True)
    for name in r.stdout.decode("utf-16-le", "ignore").split():
        if name == "rel-build" or any(name == "rel-%s-%s" % (s, w) for s in SYSTEMS for w in WAYS[s]):
            System(name, a.work).take_away()
            print("%s is gone" % name)
    return 0


def main():
    a = argparse.ArgumentParser(prog="fresh_linux.py", description=__doc__.split("\n\n")[0])
    a.add_argument("--work", default=os.path.join(REPO, "build", "fresh-linux"), help="where the images and the systems' disks lie")
    sub = a.add_subparsers(dest="what", required=True)
    b = sub.add_parser("build", help="make what is handed out")
    b.add_argument("--to", required=True)
    b.add_argument("--loom", help="its clone (else ../loom)")
    b.add_argument("--zengine", help="its clone (else ../zengine)")
    b.add_argument("--tutorial", help="first-steps.zip, built for the box, which comes along")
    b.add_argument("--cores", type=int, default=os.cpu_count() or 4)
    b.add_argument("--new", action="store_true", help="in a system made anew, as for a release")
    b.add_argument("--changed", action="store_true", help="also what is not committed, for trying it")
    t = sub.add_parser("try", help="try it in new systems")
    t.add_argument("--from", dest="files", help="the folder that `build` made")
    t.add_argument("--only", help="of: " + ", ".join(SYSTEMS))
    t.add_argument("--ways", help="of: package, for-me, clone")
    t.add_argument("--newer", help="the folder of a newer build, to be put over it")
    t.add_argument("--loom", default=os.path.join(REPO, "..", "loom"), help="its clone (else ../loom)")
    t.add_argument("--zengine", default=os.path.join(REPO, "..", "zengine"), help="its clone (else ../zengine)")
    t.add_argument("--cores", type=int, help="as many of this PC's for a clone's build, and not all")
    t.add_argument("--keep", action="store_true", help="leave the systems there, to look into")
    sub.add_parser("clean", help="take away what this made")
    a = a.parse_args()
    if os.name != "nt":
        print("fresh_linux: this runs on Windows, which makes the systems by WSL", file=sys.stderr)
        return 2
    a.work = os.path.abspath(a.work)
    return {"build": build, "try": try_all, "clean": clean}[a.what](a)


if __name__ == "__main__":
    sys.exit(main())
