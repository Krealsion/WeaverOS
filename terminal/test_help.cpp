// The book of help as it is read, what is found in it by a few letters, and what each part of a line has to say.

#include "help_book.hpp"

#include <zengine/assets.hpp>
#include <zengine/rehearsal.hpp>

#include <algorithm>
#include <chrono>
#include <fstream>

using namespace terminal;
namespace fs = std::filesystem;

namespace {
struct Folder {
  fs::path at = fs::temp_directory_path() / ("help-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  Folder() {
    put("book.json", R"({"form": 1, "shelves": [{"id": "moving", "title": "Where things are", "says": "", "quests": ["move-an-application"], "words": ["load"], "keys": []}]})");
    put("tasks/move-an-application.json", R"({"form": 1, "title": "The garden stands in the wrong place", "wish": "It was unpacked into Downloads.", "goal": "It runs from apps/tools.",
 "done": [{"there": "apps/tools/garden.wasm"}, {"gone": "apps/garden"}, {"says": "apps garden", "has": "apps/tools"}], "hints": ["One.", "Two."], "find": ["relocate"], "minutes": 6, "know": "Who asks by name need not know that it moved.",
 "tool": {"name": "tidy", "line": "launch garden", "is": "opens it"},
 "steps": [{"say": "See where it is.", "type": "load garden apps/garden/garden.wasm --watch", "shows": ["garden is loaded", "its library: {room}/apps"], "parts": [{"of": "garden.wasm", "is": "The file itself."}, {"of": "its library", "is": "Where it was opened from."}]}]})");
    put("tasks/broken.json", "{\"title\": ");
    put("words/load.json", R"({"for": "You build something, and want to see it.", "parts": {"name": "What it is called from now on."}})");
  }
  ~Folder() { std::error_code none; fs::remove_all(at, none); }
  void put(const char* name, const std::string& text) const {
    fs::create_directories((at / name).parent_path());
    std::ofstream(at / name, std::ios::binary) << text;
  }
};
Stroke key(zen::Key k, bool ctrl = false) { Stroke s; s.key = k, s.ctrl = ctrl; return s; }
Stroke words(std::string typed) { Stroke s; s.typed = std::move(typed); return s; }
} // namespace

ZEN_TEST("what somebody calls otherwise is found among the keys that help shows, and so is what a word is called") {
  const HelpBook none;
  // As the page has them: at most five of each kind.
  const auto shows = [&](const char* typed, FoundInHelp::Is is, const char* id) {
    int many = 0;
    for (const FoundInHelp& f : find_in(none, typed))
      if (f.is == is && many++ < 5 && f.id == id) return true;
    return false;
  };
  using Is = FoundInHelp::Is;
  for (const auto& [typed, id] : {std::pair{"undo", "undo"}, {"undo", "take-back"}, {"redo", "do-again"}, {"revert", "take-back"}, {"widget", "edit"}, {"widget", "split-right"}, {"widget", "own-window"}, {"widgets", "take-back"}, {"window", "own-window"},
                                  {"windows", "own-window"}, {"theme", "edit"}, {"resize", "edit"}, {"monitor", "next-screen"}, {"layout", "edit"}})
    ZEN_CHECK_SAME(std::string(typed) + ": " + id + (shows(typed, Is::Key, id) ? "" : " is not shown"), std::string(typed) + ": " + id);
  ZEN_CHECK(shows("theme", Is::Word, "theme") && shows("theme", Is::Word, "theme new") && shows("undo", Is::Key, "undo"));
}

ZEN_TEST("a quest is read whole, and a file that is broken is named and does no harm") {
  const Folder f;
  const HelpBook book = HelpBook::read(f.at);
  const Quest* q = book.quest("move-an-application");
  ZEN_CHECK(q && q->goals.size() == 3 && q->hints.size() == 2 && q->minutes == 6 && q->tool && q->tool->name == "tidy" && q->steps.size() == 1);
  ZEN_CHECK_SAME(q->goals[1], "apps/garden is there no more");
  ZEN_CHECK(book.troubles.size() == 1 && book.troubles[0].contains("broken.json"));
  ZEN_CHECK(book.doors.size() == 1 && book.doors[0].quests.size() == 1);
  ZEN_CHECK(book.with("load").size() == 1 && book.with("apps").empty());
  ZEN_CHECK(HelpBook::read(f.at / "none").quests.empty());
}

ZEN_TEST("a few letters of what one wants to do find it") {
  const Folder f;
  const HelpBook book = HelpBook::read(f.at);
  const auto first = [&](const char* typed) { const auto all = find_in(book, typed); return all.empty() ? std::string("nothing") : all.front().id; };
  ZEN_CHECK_SAME(first("gard wrong"), "move-an-application");
  ZEN_CHECK_SAME(first("RELOC"), "move-an-application"); // a word that somebody else would use
  ZEN_CHECK_SAME(first("load"), "load");
  ZEN_CHECK_SAME(first("full scr"), "full");
  ZEN_CHECK_SAME(first("gard zebra"), "nothing"); // each word has to be there
  ZEN_CHECK_SAME(first(" "), "nothing");
  // One that cannot be done yet is in the book, and nobody is led to it.
  f.put("tasks/later.json", R"({"form": 1, "title": "Zebra crossing", "waits": "There is no editor yet.", "steps": [{"say": "Look.", "type": "apps garden"}]})");
  const HelpBook again = HelpBook::read(f.at);
  ZEN_CHECK(again.quest("later") && find_in(again, "zebra").empty() && again.with("apps").empty());
}

ZEN_TEST("each part of a line says what it is: by the step, by the word's entry, or by the word") {
  const Folder f;
  const HelpBook book = HelpBook::read(f.at);
  const HelpStep& s = book.quest("move-an-application")->steps[0];
  const auto told = parts_of(s.type, &s, book);
  const auto is = [](const std::vector<Told>& all, const std::string& of) {
    const auto at = std::ranges::find(all, of, &Told::of);
    return at == all.end() ? std::string("nothing") : at->is;
  };
  ZEN_CHECK_SAME(is(told, "garden.wasm"), "The file itself.");
  ZEN_CHECK_SAME(is(told, "garden"), "What it is called from now on.");
  ZEN_CHECK(is(told, "load").starts_with("Open an application"));
  ZEN_CHECK(is(told, "--watch").starts_with("It counts when it is there"));
  for (const Told& t : told) ZEN_CHECK_SAME(s.type.substr(t.from, t.to - t.from), t.of);
  // What somebody types anew has its details too.
  ZEN_CHECK(is(parts_of("log find some words", nullptr, book), "some words").starts_with("All that is left"));
  ZEN_CHECK_SAME(is(parts_of("log find some words", nullptr, book), "log find"), "What a log says with these words in it.");
  ZEN_CHECK(parts_of("Hello there", nullptr, book).empty());
  const auto shown = parts_of_shown("garden is loaded\nits library: {room}/apps", s);
  ZEN_CHECK(shown.size() == 1 && shown[0].of == "its library");
}

ZEN_TEST("what came is compared row by row") {
  using Rows = std::vector<std::size_t>;
  ZEN_CHECK(other_rows("a\nb\nc", "a\nb\nc\n") == Rows{});
  ZEN_CHECK(other_rows("a\nb\nc", "a\nx\nc") == Rows{1});
  ZEN_CHECK(other_rows("a\nc", "a\nb\nc\nd") == (Rows{1, 3}));
  ZEN_CHECK(other_rows("", "a") == Rows{0});
}

ZEN_TEST("a row is written in as any is, and a letter of two bytes stays whole") {
  Typing t;
  for (const char* each : {"m", "o", "\xc3\xa9", "v"}) t.takes(words(each));
  t.takes(key(zen::Key::Left)), t.takes(key(zen::Key::Backspace));
  ZEN_CHECK_SAME(t.text, "mov");
  t.takes(words("a b "));
  ZEN_CHECK_SAME(t.text, "moa b v");
  t.takes(key(zen::Key::Left, true));
  ZEN_CHECK(t.caret == 4);
  t.takes(key(zen::Key::End)), t.takes(key(zen::Key::Home)), t.takes(key(zen::Key::Delete));
  ZEN_CHECK_SAME(t.text, "oa b v");
  Stroke ctrl = words("h");
  ctrl.ctrl = true;
  ZEN_CHECK(!t.takes(ctrl));
  ZEN_CHECK_SAME(t.text, "oa b v");
}

ZEN_TEST("what somebody knows is there the next time") {
  const Folder f;
  Known k;
  k.told_of_rooms = true, k.did.push_back({"move-an-application", "The garden", "Who asks by name.", "2026-12-24 23:59:00"});
  std::ofstream(f.at / "quests.json", std::ios::binary) << k.to_text();
  const Known back = Known::read(f.at / "quests.json");
  ZEN_CHECK(back.told_of_rooms && back.has("move-an-application") && back.did[0].know == "Who asks by name." && !back.has("other"));
}

ZEN_TEST("a tool with a blank comes to nothing before a folder that is there stands in it") {
  const Folder f;
  const std::string line = "move {what} <folder>", at = zen::detail::utf8(f.at);
  fs::create_directories(f.at / "my things");
  ZEN_CHECK(filled_in(line, "").line.empty() && !filled_in(line, "").wrong.empty());
  ZEN_CHECK(filled_in(line, at + "/nowhere").line.empty() && filled_in(line, at + "/nowhere").wrong == "There is no such folder.");
  ZEN_CHECK(filled_in(line, at + "/book.json").wrong == "That is no folder.");
  ZEN_CHECK(!filled_in(line, "things").wrong.empty() && !filled_in(line, "{what}").wrong.empty() && !filled_in(line, "//other/share").wrong.empty());
  ZEN_CHECK_SAME(filled_in(line, " " + at + " ").line, "move {what} " + at);
  ZEN_CHECK_SAME(filled_in(line, at + "/my things").line, "move {what} \"" + at + "/my things\"");
  ZEN_CHECK_SAME(filled_in(line, "\"" + at + "/my things\"").line, "move {what} \"" + at + "/my things\"");
  ZEN_CHECK_SAME(filled_in("commits --since yesterday", "").line, "commits --since yesterday"); // one that has no blank
}
