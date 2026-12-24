"""stand_in_gh: plays GitHub's own tool for the checks of the git windows, from a file beside it, and writes down what it was asked.
It speaks to nobody. `WEAVEROS_CHECK_GH` names it; its state is the JSON file that `WEAVEROS_CHECK_GH_STATE` names."""
import json
import os
import re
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
    sys.stdout.buffer.write(out.encode("utf-8"))      # as it is, with no other ends of rows
    sys.stderr.buffer.write(wrong.encode("utf-8"))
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
    if words[:2] == ["api", "user"]:
        return s.get("me", "Krealsion") + "\n", ""
    if words[0] == "pr" and len(words) > 1:
        where = after(words, "--repo")
        there = [p for p in s.get("pulls", []) if p["where"] == where]
        if words[1] == "list":
            return json.dumps([whole(p) for p in there if p.get("state", "OPEN") == "OPEN"]), "" if where not in s.get("closed_to", []) else "GraphQL: Could not resolve to a Repository with the name '%s'. (repository)\n" % where
        p = next((p for p in there if str(p["number"]) == words[2]), None) if len(words) > 2 else None
        if not p:
            return "", "GraphQL: Could not resolve to a PullRequest\n"
        if words[1] == "view":
            return json.dumps({"commits": p.get("commits", [])} if after(words, "--json") == "commits" else whole(p)), ""
        if words[1] == "diff":
            return p.get("diff", ""), ""
        if words[1] == "merge":
            if after(words, "--match-head-commit") != whole(p)["headRefOid"]:
                return "", "GraphQL: Head branch was modified. Review and try the merge again. (mergePullRequest)\n"
            if s.get("refuses"):
                return "", s["refuses"]
            p["state"], p["merged"] = "MERGED", next(w for w in words if w in ("--merge", "--squash", "--rebase"))
            return "", ""
    if words[0] == "api":
        m = re.fullmatch(r"repos/(.+)/pulls/(\d+)/(reviews|comments\?per_page=100)", words[-1] if words[1] != "--method" else words[3])
        p = m and next((p for p in s.get("pulls", []) if p["where"] == m[1] and p["number"] == int(m[2])), None)
        if p and m[3] == "reviews":
            if s.get("refuses"):
                return "", s["refuses"]
            p.setdefault("reviews", []).append(json.loads(given))
            return "{}", ""
        if p:
            return json.dumps(p.get("comments", [])), ""
    return "", "unknown command %s\n" % " ".join(words[:2])


def whole(p):
    """One as gh tells of it, with what was not said of it."""
    return {"author": {"login": "somebody"}, "createdAt": "2026-12-24T08:00:00Z", "updatedAt": "2026-12-24T10:00:00Z", "additions": 2, "deletions": 1, "changedFiles": 1, "headRefOid": "a" * 40, "reviewDecision": "",
            "statusCheckRollup": [], "mergeable": "MERGEABLE", "isDraft": False, "body": "", "baseRefName": "main", **p}


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
