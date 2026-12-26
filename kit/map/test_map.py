"""test_map: what `map` reads out of the text of a program, how it reads a compiler's names, and that whoever finds nobody says what it cannot see. On a
small project made for it, with nothing built. With real builds, and questions whose answers are known, it is tried by kit/checks/mapped.py.
"""
CHECK = {"seconds": 40, "needs": ["nothing", "git"], "parts": {"names": {}, "outside": {}, "text": {}, "joins": {}, "answers": {}}}

import argparse
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
sys.path[:0] = [os.path.join(REPO, "kit", "git"), os.path.join(REPO, "kit", "checks"), HERE]
import own  # noqa: E402
import toys  # noqa: E402

import map as asks  # noqa: E402
import objects  # noqa: E402
import outside  # noqa: E402
import text  # noqa: E402

PARTS = """#pragma once
namespace zen {
class Part {
public:
  template <class Self> Self& on_click(this Self& self, std::function<void()> what) { return self._on_click = std::move(what), self; }
  virtual ~Part() = default;

protected:
  virtual bool takes_focus() const { return bool(_on_click); }
  std::function<void()> _on_click;
};
class Row : public Part {
public:
  template <class T, class... More> T& add(More&&... more);
};
class Text : public Part {};
class Button : public Part {
  struct Look { int colour = 0; };  // what lies in it does not end it
  bool takes_focus() const override { return true; }
};
class Quiet : public Text {
  bool takes_focus() const override { return false; }
};
} // namespace zen
"""
WINDOW = """#include "parts.hpp"
namespace app {
using namespace zen;
const char* const brackets = "{ and { open nothing";  // and } closes nothing
class Hello : public Quiet {};
class Window {
public:
  Window(int wide) : _wide{wide}, _tall(wide / 2) {
    auto& row = _root.add<Row>();
    row.add<Text>("Newer").on_click([this] { newer(); });
    row.add<Button>([] { return "Go (on)"; }).on_click([this] { toggle(); });
    auto& hello = row.add<Hello>("Hello");
    hello.on_click([] {});
    row.on_click([this] { toggle(); });
  }
  void toggle() { in_front() ? away() : show(); }
  void newer() {}

private:
  bool in_front() const { return _wide > 0; }
  void away();
  void show();
  Row _root;
  int _wide, _tall;
};
void Window::away() { _wide = 0; }
void Window::show() { _wide = 1; }
void lonely() {}
} // namespace app
"""


def names(c):
    for whole, name, piece in (
            ("living::Session::place", "living::Session::place", False),
            ("`terminal::Layers::Impl::fetch'::`2'::<lambda_0a1b>::operator()", "terminal::Layers::Impl::fetch", True),
            ("std::_Func_impl_no_alloc<`zen::StageCore::draw'::`16'::<lambda_1>,void,loom::Mail &>::_Do_call", "zen::StageCore::draw", True),
            ("`living::Asker::Asker'::`1'::<lambda_2_>::operator()", "living::Asker::Asker", True),
            ("`living::Session::place'::`1'::dtor$0", "living::Session::place", True),
            ("terminal::Alert::`scalar deleting destructor'", "terminal::Alert::~Alert", False),
            ("zen::Layout::add<zen::Text,`Garden::Garden'::`2'::<lambda_3> >", "zen::Layout::add", False),
            ("zen::Screen::on(struct zen::msg::WindowWays const &,class loom::Mail &)", "zen::Screen::on(zen::msg::WindowWays)", False),
            ("int `living::Desk::does(struct living::msg::Load const &,class loom::Mail &)'::`2'::times", "living::Desk::does(living::msg::Load)", True),
            ("Counter::Counter()::'lambda'(zen::Layout&, int)::operator()(zen::Layout&, int) const::'lambda1'()::operator()", "Counter::Counter", True),
            ("Counter::Counter()::{lambda()#1}::operator()", "Counter::Counter", True),
            ("void std::__function::__policy_invoker<void ()>::__call_impl<app::go(int)::$_0>", "", None),
            ("terminal::bytes_of[abi:cxx11]", "terminal::bytes_of", False),
            ("std::operator<=><char>", "std::operator<=><char>", False),
            ("zen::Vector2::operator<", "zen::Vector2::operator<", False)):
        got = objects.owner(whole)
        c.that("%s is written in %s" % (whole[:70], name or "whatever may be"), piece is None or got == (name, piece), got)
    for whole, writer in (("zen::Live<std::string>::Live<std::string>::<`Garden::Garden'::`2'::<lambda_1> >", "Garden::Garden"), ("zen::Layout::add<zen::Text, Counter::Counter()::'lambda'()>", "Counter::Counter"),
                          ("zen::Layout::add<zen::Text>", ""), ("`Garden::Garden'::`2'::<lambda_1>::operator()", "")):
        c.that("%s was made for %s" % (whole[:60], writer or "nobody's nameless function"), objects.made_for(whole) == writer, objects.made_for(whole))
    c.that("what a function keeps for itself is named with it", objects.thing("`zen::GameState::play'::`2'::last") == "last, in zen::GameState::play", objects.thing("`zen::GameState::play'::`2'::last"))


def outside_(c):
    for name, kind in (("CreateFileW", "files"), ("__imp_MoveFileExW", "files"), ("std::basic_filebuf<char>::open", "files"), ("std::filesystem::rename", "files"), ("fopen", "files"), ("write", "files"),
                       ("SDL_SetWindowPosition", "windows and the screen"), ("__imp_SetWindowPos", "windows and the screen"), ("SDL_GetGlobalMouseState", "the mouse and the keyboard"), ("GetMessageTime", "the clock"),
                       ("_Xtime_get_ticks", "the clock"), ("clock_gettime", "the clock"), ("std::chrono::steady_clock::now", "the clock"), ("std::chrono::_V2::system_clock::now", "the clock"), ("std::_Random_device", "chance"),
                       ("getentropy", "chance"), ("connect", "the network"), ("WinHttpOpen", "the network"), ("CreateProcessW", "other programs"), ("posix_spawn", "other programs"), ("getenv", "what is set on this PC"),
                       ("SDL_SetClipboardText", "the clipboard"), ("zh_send", "other parts, by messages"), ("loom::Mail::send_to_role<zen::msg::Save>", "other parts, by messages"), ("LoadLibraryW", "code from other files")):
        c.that("%s is %s" % (name, kind), outside.kind(name) == kind, outside.kind(name))
    for name in ("memcpy", "sin", "operator new", "std::_Xlength_error", "std::filesystem::path::extension", "__std_fs_convert_wide_to_narrow", "__CxxFrameHandler4", "SDL_free", "_ldsign"):
        c.that("%s reaches nothing outside" % name, outside.kind(name) == "", outside.kind(name))
    for name in ("SomebodysDriverOpen", "terminal::Program::type", "zlibVersion", "NtSomething", "openssl_do"):
        c.that("%s is not known, and is not taken for nothing" % name, outside.kind(name) is None, outside.kind(name))


def text_(c):
    t = text.Text({"": {"window.cpp": WINDOW}, "zen": {"parts.hpp": PARTS}})
    have = {f.name: (f.file, f.row) for f in t.functions}
    want = {"app::Window::Window": 8, "app::Window::toggle": 16, "app::Window::newer": 17, "app::Window::in_front": 20, "app::Window::away": 26, "app::Window::show": 27, "app::lonely": 28}
    c.that("each function stands in its row, past brackets in words and in what is begun with", {k: v[1] for k, v in have.items() if v[0] == "window.cpp"} == want, have)
    c.that("those that lie in a kind have its name before theirs", have.get("zen::Part::takes_focus") == ("zen/parts.hpp", 9) and have.get("zen::Button::takes_focus") == ("zen/parts.hpp", 19), have)
    c.that("a kind is known with all that it is made from", t.line_of("Hello") == ["Hello", "Quiet", "Text", "Part"], t.line_of("Hello"))
    file, at = t.calls("in_front")[0]
    c.that("a call is no function's own head", len(t.calls("in_front")) == 1 and t.around(file, at).name == "app::Window::toggle", [(f, t.row(f, a)) for f, a in t.calls("in_front")])


def joins(c):
    """What a build would leave, written by hand: who calls whom goes by it, where the text cannot say it."""
    words = """int clocked() { return 1; }
int borrowed(int a) { return a; }
int far_off(int a) { return borrowed(a); }
template <class F> int run(F f) { return start(f); }
int writer() { return run([] { return helper(); }); }
int start(int a) { return a; }
int helper() { return 2; }
"""
    unit = argparse.Namespace(programs=("app",), older="", reads=(), source="app.cpp")
    said = {"functions": [["borrowed", False, [], False, ["clocked"]], ["far_off", False, ["borrowed"], True, []], ["clocked", False, ["std::chrono::steady_clock::now"], False, []], ["writer", False, ["run"], False, []],
                          ["start", False, [], False, []], ["helper", False, ["somebodys_library"], False, []]],
            "made": [["run", "writer", ["start", "helper"]]], "tables": {}, "kept": [], "fixed": []}
    m = asks.Map.__new__(asks.Map)
    m.root, m.at, m.tops, m._graph, m._built = REPO, "", {REPO: "app"}, None, {"app.cpp"}
    m.record = argparse.Namespace(calls=lambda: [(unit, said)], units=[unit])
    m.text = text.Text({"": {"app.cpp": words}})
    direct = lambda a: {r["name"] for r in a["rows"] if r["depth"] == 1}  # noqa: E731
    c.that("who calls a function without a name does not come to the one that wrote it", direct(m.who("clocked")) == set(), m.who("clocked")["rows"])
    a = m.touches("borrowed", "nothing")
    c.that("and yet it touches what that one touches", [r["kind"] for r in a["rows"]] == ["the clock"] and not a["says"]["holds"], a["answer"])
    c.that("what the library's own text names is called by the library", direct(m.who("start")) == {"run"}, m.who("start")["rows"])
    c.that("and what it does not name by whoever wrote what it was made for", direct(m.who("helper")) == {"writer"}, m.who("helper")["rows"])
    a = m.touches("helper", "nothing")
    c.that("a name that is not known is shown, and keeps `nothing` from being all that is said", a["unknown"] == ["somebodys_library"] and "What I do not know, above, may be against it" in a["says"]["words"], a)
    a = m.touches("far_off")
    c.that("that it calls something it was given is said", any("were given" in n for n in a["notes"]), a["notes"])


def answers(c):
    toy = toys.Toys(own.folder("answers"))
    toy.git("", "init", "-q", "app")
    toy.write("app/CMakeLists.txt", "cmake_minimum_required(VERSION 3.28)\nproject(app LANGUAGES CXX)\n")
    toy.write("app/src/parts.hpp", PARTS)
    toy.write("app/src/window.cpp", WINDOW.replace("in_front() ? away() : show()", "sees_it() ? away() : show()"))
    toy.git("app", "add", "-A")
    toy.git("app", "commit", "-q", "-m", "The window goes by what is seen")
    toy.write("app/src/window.cpp", WINDOW)

    def ask(*words, at=toy.path("app", "src")):
        r = subprocess.run([sys.executable, "-B", os.path.join(HERE, "map.py"), *words], cwd=at, env=toy.env, capture_output=True, text=True, encoding="utf-8", timeout=60)
        return r.returncode, r.stdout + r.stderr

    code, said = ask("who", "toggle")
    c.that("who calls a function is found, with its row, from a folder within the project", code == 0 and "< app::Window::Window  src/window.cpp:11" in said, said)
    c.that("the row that decides is shown", "void toggle() { in_front() ? away() : show(); }" in said, said)
    c.that("each answer says of which commit it is, and that there is no build", "app " + toy.git("app", "rev-parse", "--short", "HEAD").strip() + " and 1 changed file" in said and "There is no build here" in said, said)
    code, said = ask("who", "toggle", "--at", "HEAD")
    c.that("it reads a commit as that has it", "sees_it() ? away()" in said and "in_front() ?" not in said, said)
    code, said = ask("who", "lonely")
    first = said.splitlines()[0]
    c.that("nobody found is said in one row with what it cannot see", code == 0 and "I found nobody" in first and "not to say that there is nobody" in first and "a stored function" in first, first)
    code, said = ask("who", "go (on)")
    c.that("words that stand in a window lead to where they stand", code == 0 and "No function is called" in said and "app::Window::Window  src/window.cpp:11" in said, said)
    code, said = ask("who", "no_such_thing")
    c.that("what is nowhere is said to be", code == 2 and "is called `no_such_thing`" in said, said)
    code, said = ask("silent", "takes_focus", "--json")
    a = json.loads(said) if code == 0 else {}
    places = {(p["name"], p["row"]): p["itself"] for p in a.get("places", ())}
    c.that("of the kinds two are silent, and it says what then holds", {r["name"]: r["itself"] for r in a.get("rows", ())} == {"zen::Row": False, "zen::Text": False, "zen::Button": True, "zen::Quiet": True, "app::Hello": True}
           and "`bool(_on_click)`" in a.get("answer", ""), said)
    c.that("each place that gives one what the rule asks for is found, with its kind, along a chain and by its name", places == {("Text", 10): False, ("Button", 11): True, ("Hello", 13): True, ("Row", 14): False}, places)
    for words in (("cost", "src/parts.hpp"), ("touches", "toggle")):
        code, said = ask(*words)
        c.that("`%s` says that it wants a build" % words[0], code == 2 and "there is no build of app here" in said, said)
    code, said = ask("who", "toggle", "--in", toy.path("nothing"))
    c.that("a folder that is not there is said to be", code == 2 and "there is no folder" in said, said)
    code, said = ask("who", "toggle", "--at", "abcdef0")
    c.that("so is a commit that is not there", code == 2 and "there is no commit abcdef0" in said, said)


def main():
    c = own.Check()
    for name, part in (("names", names), ("outside", outside_), ("text", text_), ("joins", joins), ("answers", answers)):
        if sys.argv[1:] in ([], [name]):
            part(c)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
