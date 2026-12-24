#!/bin/sh
# What WeaverOS wants from outside: looks what is there, and gets what is missing once you said yes (docs/needs.md).
# needs.py does it. Where there is no Python 3.10 yet, that is the first thing to get, and this asks for it.
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
new_enough() { python3 -c 'import sys; sys.exit(sys.version_info < (3, 10))' 2>/dev/null; }
new_enough && exec python3 -B "$here/needs.py" "$@"

line=
for each in "apt-get install -y python3" "dnf install -y python3" "pacman -Sy --needed --noconfirm python" "zypper --non-interactive install python3"; do
  if command -v "${each%% *}" >/dev/null 2>&1; then line=$each; break; fi
done
[ "$(id -u)" = 0 ] || line="sudo $line"
echo "WeaverOS's helper is written in Python, and there is none here that is new enough: 3.10 or newer."
echo "An agent's tools and the git windows take it as well. This gets it from your system, about 30 MB:"
case "$line" in *apt-get*) line="${line%%apt-get*}apt-get update && $line" ;; esac
echo "    $line"
case " $* " in
  *" --json "*) echo '{"form": 1, "all": [{"id": "python", "name": "Python", "state": "missing"}]}'; exit 1 ;;
  *" --dry-run "*) echo "Nothing was done, as --dry-run was said."; exit 4 ;;
  *" --yes "*) echo "It is done now without a question, as --yes was said." ;;
  *) printf 'Enter: do that   n: change nothing > '
     if ! read -r said || [ -n "$said" ]; then echo "Nothing was changed."; exit 3; fi ;;
esac
sh -c "$line" || { echo "That did not go. By hand: https://www.python.org/downloads"; exit 1; }
new_enough || { echo "Your system's Python is older than 3.10, and WeaverOS's tools do not run with it."; exit 1; }
exec python3 -B "$here/needs.py" "$@"
