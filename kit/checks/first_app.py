"""first_app: `weaveros.py new`, `make` and `try`, one after the other, as an agent says them: a whole application comes out, a
mistake in it is shown and not buried, what it forgets is said, and nothing of the person's session is touched. It is made for
the box where what that takes is here, and native otherwise.

For kit/setup/new.py, made.py and tried.py.
"""
CHECK = {"seconds": 150, "heavy": True}

import os
import re
import subprocess
import sys

import built
import own

c = own.Check()
# In a folder as people have them: with letters that not every alphabet has, a blank, and so long that a build's lines grow long too.
top = os.path.join(own.folder("tried"), "Zoë and Ünal, what we two make of an evening")
os.makedirs(top)
app = os.path.join(top, "score")
source = os.path.join(app, "score.cpp")
home = os.path.join(top, "home")
env = {**os.environ, "WEAVEROS_HOME": home, **({"LIVING_WASI_SDK": built.box_compiler()} if built.box_compiler() else {})}


def say(*words):
    r = subprocess.run([sys.executable, "-B", os.path.join(own.REPO, "weaveros.py"), *words], capture_output=True, text=True, encoding="utf-8", errors="replace", cwd=top, env={**env, "PYTHONUTF8": "1"})
    return r.returncode, r.stdout + r.stderr


def change(before, after):
    with open(source, encoding="utf-8") as f:
        text = f.read()
    assert text.count(before) == 1, (text.count(before), before)
    with open(source, "w", encoding="utf-8", newline="\n") as f:
        f.write(text.replace(before, after))


code, said = say("new", "score", "--in", top)
c.that("`new` makes one, and says where the pages on its parts are", code == 0 and os.path.isdir((re.search(r"What one can be made of: (.*?), with", said) or [0, ""])[1]), said)
code, said = say("try", app)
c.that("`try` before `make` says so", code == 1 and "weaveros.py make" in said, said)
code, said = say("make", app)
c.that("`make` builds it, and says how it is tried, opened and put in", code == 0 and all(w in said for w in ("load score ", "--watch", "take ")), said)
c.that("the line that tries it can be said as it stands, from any folder", '"%s" try "%s"' % (os.path.join(own.REPO, "weaveros.py").replace("\\", "/"), os.path.abspath(app).replace("\\", "/")) in said, said)
library = (re.search(r"in \d+ s: (.*)", said) or [0, ""])[1].strip()
code, said = say("try", app, "click:A name", "type:Ada", "press:Enter", "type:Grace", "press:Enter", "type:Alan", "press:Enter", "click:+", "click:+")
c.that("`try` plays it, and says what is on its window", code == 0 and all(w in said for w in ("2 in all", "Ada", "Grace", "Alan")), said)
c.that("and that it is kept", "it shows the same" in said, said)
picture = os.path.join(os.path.dirname(library), "score.png")
c.that("and where a picture of it is", picture in said and os.path.getsize(picture) > 2000, said)
code, said = say("try", app, "click:Nowhere")
c.that("an act that is not possible ends it, with what is on the window then", code == 1 and "'Nowhere'" in said and "0 in all" in said, said)
change("++rows[i].count;", "++rows[i].cuont;")
code, said = say("make", app)
c.that("a mistake is shown with its line, and without the compiler's own long words", code == 1 and "cuont" in said and "score.cpp" in said and max(map(len, said.splitlines())) <= 600, said)
code, said = say("try", app)
c.that("and `try` says that it is an older one that it has", "was changed after it was built" in said, said)
change("++rows[i].cuont;", "++rows[i].count;"), change("ZEN_KEEP(rows, typed);", "ZEN_KEEP(typed);"), change("for (Row& each : rows) each.count = 0;", 'throw std::runtime_error("there is no paper");')
code, said = say("make", app)
code, said = say("try", app, "click:A name", "type:Ada", "press:Enter")
c.that("what it forgets is said, with the word for it", "is missing in ZEN_KEEP" in said and "Ada" not in said.split("ZEN_KEEP")[-1], said)
code, said = say("try", app, "click:A name", "type:Ada", "press:Enter", "click:All to 0")
c.that("and what goes wrong in it, in its own words", code == 1 and "there is no paper" in said, said)
c.that("nothing was made or begun in the person's home", not os.path.exists(home))

if __name__ == "__main__":
    sys.exit(c.done())
