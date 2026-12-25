"""make: the repositories that quests are played in, each a whole one in one small file (a bundle, git's own form for that).

    python help/rooms/repos/make.py          makes them anew
    python help/rooms/repos/make.py --look   says whether what lies here is what this would make, and changes nothing

Each commit has a time and a name of its own here, so its number is the same whoever makes it, and a page may show it.
A room lays one out by `"repo": "garden"` (terminal/room_git.hpp).
"""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
#: A repository's commits, first to last: (when, what it says, {file: what is in it from then on}, its tag or nothing).
REPOS = {
    "garden": [
        ("2026-04-18T10:00:00+0200", "A garden with a path and a pond", {
            "path.txt": "The path goes from the gate to the pond.\nIt is of gravel.\n",
            "pond.txt": "The pond lies under the willow.\nIt has three fish.\n"}, ""),
        ("2026-04-25T16:30:00+0200", "A lamp stands at the gate", {
            "lamp.txt": "The lamp stands at the gate.\nThe glass is above, the foot is below.\nIt burns from dusk to eleven.\n"}, ""),
        ("2026-05-05T18:15:00+0200", "The bed by the wall is dug", {
            "bed.txt": "The bed lies by the south wall.\nIt is dug, and nothing grows in it yet.\n"}, "tuesday"),
    ],
}


def git(folder, *words, when=""):
    env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
    env.update(GIT_CONFIG_NOSYSTEM="1", GIT_CONFIG_GLOBAL=os.devnull, GIT_AUTHOR_NAME="Robin", GIT_AUTHOR_EMAIL="robin@practice.room",
               GIT_COMMITTER_NAME="Robin", GIT_COMMITTER_EMAIL="robin@practice.room", GIT_AUTHOR_DATE=when, GIT_COMMITTER_DATE=when)
    r = subprocess.run(["git", "-c", "core.autocrlf=false", "-C", folder, *words], env=env, capture_output=True, text=True, encoding="utf-8", creationflags=0x08000000 if os.name == "nt" else 0)
    if r.returncode:
        raise RuntimeError("git %s: %s" % (" ".join(words), r.stderr.strip()))
    return r.stdout.strip()


def made(name, folder):
    """That repository, in this empty folder. The number of its last commit."""
    git(folder, "init", "-q", "-b", "main", "--template=")
    for when, says, files, tag in REPOS[name]:
        for file, words in files.items():
            with open(os.path.join(folder, file), "w", encoding="utf-8", newline="\n") as f:
                f.write(words)
        git(folder, "add", "-A"), git(folder, "commit", "-q", "-m", says, when=when)
        if tag:
            git(folder, "tag", tag)
    return git(folder, "rev-parse", "HEAD")


def bundle(name):
    return os.path.join(HERE, name + ".bundle")


def lacks():
    """What lies here and is not what this would make, in words, or nothing."""
    for name in REPOS:
        if not os.path.isfile(bundle(name)):
            return "%s.bundle is not there" % name
        with tempfile.TemporaryDirectory(prefix="weaveros-repo-", ignore_cleanup_errors=True) as top:
            number = made(name, top)
            heads = git(top, "bundle", "list-heads", bundle(name)).splitlines()
            if "%s refs/heads/main" % number not in heads:
                return "%s.bundle has another history than make.py: %s, and not %s" % (name, heads, number)
    return ""


def main(words):
    if words == ["--look"]:
        said = lacks()
        print(said or "they are what this makes")
        return 1 if said else 0
    for name in REPOS:
        with tempfile.TemporaryDirectory(prefix="weaveros-repo-", ignore_cleanup_errors=True) as top:
            number = made(name, top)
            git(top, "bundle", "create", "-q", bundle(name), "--all")
            print("%s.bundle: %d commits, the last is %s, %d bytes" % (name, len(REPOS[name]), number[:7], os.path.getsize(bundle(name))))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
