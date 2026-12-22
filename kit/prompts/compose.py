"""compose: an agent's prompt, put together from parts: a role, any number of add-ons, a seat.

    python kit/prompts/compose.py <seat>                      the seat's own set (prompts/sets.json)
    python kit/prompts/compose.py <seat> --role builder --with careful
    python kit/prompts/compose.py --list                      the parts there are, and each set
    python kit/prompts/compose.py <seat> --out <file>         written there instead of printed

A role (`prompts/roles/`) says how to think and work; an add-on (`prompts/addons/`) what to keep
in mind for one kind of task, as many as the task wants (none, one, a pair, or many); a seat
(`prompts/seats/`) who you are in the session and what is yours. The parts follow one another
in that order, with a line between them. The task itself is not a part: it is the prompt you are
given, which wins wherever it and these disagree.
"""

import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROMPTS = os.path.normpath(os.path.join(HERE, "..", "..", "prompts"))


def part(kind, name):
    path = os.path.join(PROMPTS, kind, name + ".md")
    if not os.path.isfile(path):
        there = sorted(f[:-3] for f in os.listdir(os.path.join(PROMPTS, kind)) if f.endswith(".md"))
        raise SystemExit("no %s '%s' (there are: %s)" % (kind[:-1], name, ", ".join(there)))
    with open(path, encoding="utf-8") as f:
        return f.read().strip()


def sets():
    with open(os.path.join(PROMPTS, "sets.json"), encoding="utf-8") as f:
        return json.load(f)


def compose(seat, role=None, addons=None):
    chosen = sets().get(seat, {}) if seat else {}
    role = role or chosen.get("role")
    addons = chosen.get("addons", []) if addons is None else addons
    if not role:
        raise SystemExit("say a role (--role), or give the seat a set in prompts/sets.json")
    parts = [part("roles", role)] + [part("addons", a) for a in addons]
    if seat:
        parts.append(part("seats", seat))
    return "\n\n---\n\n".join(parts) + "\n"


def main():
    a = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    a.add_argument("seat", nargs="?")
    a.add_argument("--role")
    a.add_argument("--with", dest="addons", help="add-ons, by name, comma between (none: '')")
    a.add_argument("--list", action="store_true")
    a.add_argument("--out")
    args = a.parse_args()
    if args.list:
        for kind in ("roles", "addons", "seats"):
            names = sorted(f[:-3] for f in os.listdir(os.path.join(PROMPTS, kind))
                           if f.endswith(".md"))
            print("%-7s %s" % (kind, ", ".join(names)))
        for seat, s in sets().items():
            print("set     %-9s %s + %s" % (seat, s["role"], " + ".join(s["addons"]) or "nothing"))
        return 0
    addons = None if args.addons is None else [x for x in args.addons.split(",") if x.strip()]
    text = compose(args.seat, args.role, addons)
    if args.out:
        with open(args.out, "w", encoding="utf-8", newline="") as f:
            f.write(text)
        print("%s: %d lines" % (args.out, text.count("\n")))
    else:
        sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
