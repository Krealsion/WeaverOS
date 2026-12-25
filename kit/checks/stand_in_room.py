"""A practice room for a check of the page alone: it speaks as `weaveros --chore room` does, and nothing in it is real. It knows
one garden, and the few lines that the quest about its folder wants. `WEAVEROS_CHECK_ROOM` names it to the terminal; with STAND_IN=none it is a PC on which there can be no room."""
import json
import os
import sys


def say(**row):
    print(json.dumps(row), flush=True)


def main():
    at, was = "downloads/garden", ""
    there = {}

    def goal():
        of = [at == "apps/tools/garden", at != "downloads/garden", at == "apps/tools/garden"]
        say(goal={"done": all(of), "of": of})
    last = None
    for row in sys.stdin:
        ask = json.loads(row)
        if "make" in ask:
            quest = json.load(open(ask["make"], encoding="utf-8"))
            there = quest.get("room", {}).get("files", {})
            if os.environ.get("STAND_IN") == "none":
                say(**{"not": "There is no fence on this PC, and no room without one."})
                continue  # and it goes on, as the real one does, until its input is closed
            say(made=True, seconds=0.1, files=[[f, "there"] for f in there])
            goal()
        elif "means" in ask:  # what the row under its line says
            say(means=ask["means"], does="does what `%s` does, in {room}" % ask["means"], faint="and nothing before Enter", acts=True)
        elif "answer" in ask:
            say(n=last, ok=ask["answer"] == "yes", came="garden is there, and open" if ask["answer"] == "yes" else "You said no to garden. Nothing of it was kept.", seconds=0.1, files=[])
        elif "run" in ask:
            line, last = ask["run"].split(), ask["n"]
            files = [[f, "gone"] for f in there if f.startswith(at + "/")]
            if line[:2] == ["apps", "garden"]:
                came, files = "garden  build 1bd0983c, boxed\n  its library: {room}/%s/garden.wasm" % at, []
            elif line[:2] == ["move", "garden"]:
                to = was if line[2:3] == ["back"] else line[2] + "/garden"
                came = "garden goes from {room}/%s to {room}/%s: 3 files. It stays open.\n  told        the session: its library, its files, what comes back after a restart" % (at, to)
                if line[-1] == "now":
                    came = "garden is in {room}/%s. The session knows it." % to
                    files += [[f.replace(at, to), "new"] for f, _ in files]
                    there = {f.replace(at, to): 1 for f in there}
                    at, was = to, at
                else:
                    files = []
                    came += "\nNothing is done yet. The same line with `now` does it."
            elif line[:1] == ["take"]:
                say(n=last, asks={"about": "garden", "says": "garden 1.0, from garden.zip. It runs in a box.\nMay it run?", "buttons": [["allow", "Allow this build"], ["deny", "Deny"]]})
                continue
            else:
                came, files = "that is no word WeaverOS knows", []
            say(n=last, ok="no word" not in came, came=came.split("\n"), seconds=0.1, files=files)
            goal()


if __name__ == "__main__":
    main()
