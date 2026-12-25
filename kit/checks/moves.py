"""moves: the folder of an application that is worked on goes elsewhere while it runs, and whoever has to know it knows it.

For session/move.cpp, and what `status` says of a folder that is gone.
"""
CHECK = {"seconds": 40, "parts": {"gone": {}}}

import os
import shutil
import sys

import trial
from trial import PIECE, WEAVE, Check, own, until


class Part(Check):
    """A session with an application in a folder of its own, as one that is worked on has it."""

    def __init__(self, name, more=()):
        super().__init__()
        self.s, self.data = trial.Trial("moves-" + name), own.folder("moves-files")
        self.that("the session starts", self.s.start(*more), self.s.last_words())

    def end(self):
        self.s.stop()

    def at(self, *names):
        return os.path.join(self.data, *names)

    def made(self, name="garden", library=PIECE):
        """Its folder, with its library where a build puts it, and a file that it brings."""
        folder = self.at(name)
        os.makedirs(os.path.join(folder, "assets")), os.makedirs(os.path.join(folder, "build-native", "pieces"))
        shutil.copyfile(library, os.path.join(folder, "build-native", "pieces", name + os.path.splitext(library)[1]))
        for file in (("assets", "note.txt"), ("CMakeLists.txt",), (name + ".cpp",)):
            with open(os.path.join(folder, *file), "w") as f:
                f.write("of " + name)
        return folder

    def library(self, folder, name="garden"):
        inside = os.path.join(folder, "build-native", "pieces")
        return os.path.join(inside, os.listdir(inside)[0])


def gone(p):
    """One whose folder somebody moved by hand runs on, and it is said that it is not there."""
    s, folder = p.s, p.made()
    s.guest("load", "garden", p.library(folder), "--watch")
    s.guest("load-weave", "tally", s.lib(WEAVE, "tally" + os.path.splitext(WEAVE)[1]), "check.tally")
    p.that("of one whose folder is there nothing is said", "not there" not in s.guest("status"), s.guest("status"))
    os.rename(folder, p.at("elsewhere"))
    said = s.guest("status")
    p.that("one whose folder is gone runs on, and `status` says so", s.runs("garden") and "its folder is not there any more" in said, said)
    os.rename(os.path.join(s.home, "libs"), os.path.join(s.home, "more"))
    p.that("and of a weave as well", "check.tally" in s.guest("status") and s.guest("status").count("not there any more") == 2, s.guest("status"))
    os.rename(p.at("elsewhere"), folder)
    p.that("and no more once it is there again", until(lambda: s.guest("status").count("not there any more") == 1), s.guest("status"))


PARTS = {"gone": (gone, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
