"""stand_in_gh: plays GitHub's own tool for the checks of the git windows, from a file beside it, and writes down what it was asked.
It speaks to nobody. `WEAVEROS_CHECK_GH` names it; its state is the JSON file that `WEAVEROS_CHECK_GH_STATE` names."""
import json
import os
import sys

STATE = os.environ["WEAVEROS_CHECK_GH_STATE"]


def main(words):
    with open(STATE, encoding="utf-8") as f:
        s = json.load(f)
    given = sys.stdin.buffer.read().decode("utf-8")
    s.setdefault("calls", []).append({"words": words, "given": given})
    out, wrong = answer(s, words, given)
    with open(STATE, "w", encoding="utf-8") as f:
        json.dump(s, f, indent=1)
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stderr.reconfigure(encoding="utf-8")
    print(out, end="")
    print(wrong, end="", file=sys.stderr)
    return 1 if wrong else 0


def after(words, name):
    return words[words.index(name) + 1] if name in words else ""


def answer(s, words, given):
    if not s.get("signed_in", True):
        return "", "To get started with GitHub CLI, please run:  gh auth login\n"
    if words[:2] == ["auth", "status"]:
        return "github.com\n  Logged in to github.com account Krealsion\n", ""
    if words[:2] == ["pr", "create"]:
        where, head = after(words, "--repo"), after(words, "--head")
        same = next((p for p in s.setdefault("pulls", []) if p["where"] == where and p["headRefName"] == head), None)
        if same:
            return "", 'a pull request for branch "%s" into branch "%s" already exists:\n%s\n' % (head, same["baseRefName"], same["url"])
        if s.get("refuses"):
            return "", s["refuses"]
        n = 64 + len(s["pulls"])
        p = {"where": where, "number": n, "headRefName": head, "baseRefName": after(words, "--base"), "title": after(words, "--title"), "body": given, "isDraft": "--draft" in words, "url": "https://github.com/%s/pull/%d" % (where, n)}
        s["pulls"].append(p)
        return p["url"] + "\n", ""
    return "", "unknown command %s\n" % " ".join(words[:2])


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
