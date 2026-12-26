// living-mail's cases: who reads a letter, conversations, numbering, and keeping on disk.
#include "mail.hpp"

#include <zengine/rehearsal.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;
using namespace living::mail;

namespace {
struct Root {
  fs::path dir = fs::temp_directory_path() / "living-mail-test";
  Root() { fs::remove_all(dir), fs::create_directories(dir); }
  ~Root() { fs::remove_all(dir); }
};
} // namespace

ZEN_TEST("a letter is read by those it goes to, by all when to all, and by its writer") {
  Root r;
  PostOffice po(r.dir);
  std::string words;
  ZEN_CHECK_SAME(po.post("ada", {"grace,alan", "", "the build is green", 0}, "09:00", &words),
                 std::int64_t(1));
  ZEN_CHECK_SAME(po.post("grace", {"all", "", "towers moved", 0}, "09:01", &words), std::int64_t(2));
  ZEN_CHECK_SAME(po.take("alan", {}).letters.size(), std::size_t(2));
  ZEN_CHECK_SAME(po.take("linus", {}).letters.size(), std::size_t(1)); // only the one to all
  ZEN_CHECK_SAME(po.take("ada", {}).letters.size(), std::size_t(2));  // its own, and to all
  ZEN_CHECK_SAME(po.take("linus", {}).letters[0].from, std::string("grace"));
}

ZEN_TEST("an alert is a letter with a mark, and who wrote it knows when each whom it names has seen it") {
  Root r;
  std::string words;
  bool first = false;
  {
    PostOffice po(r.dir);
    po.post("ada", {"grace", "", "a letter", 0}, "09:00", &words);
    ZEN_CHECK_SAME(po.post("ada", {"grace, alan", "gate", "do not push yet", 0}, "09:01", &words, true), std::int64_t(2));
    ZEN_CHECK_SAME(po.take("grace", {}).letters.size(), std::size_t(2)); // both are letters
    ZEN_CHECK_SAME(po.alerts("grace", 5).all.size(), std::size_t(1));
    ZEN_CHECK_SAME(po.alerts("grace", 5).all[0].text + " " + po.alerts("grace", 5).all[0].to, std::string("do not push yet grace"));
    ZEN_CHECK_SAME(po.alerts("ada", 0).all.size(), std::size_t(2)); // one row for each
    ZEN_CHECK_SAME(po.alerts("linus", 0).all.size(), std::size_t(0));
    ZEN_CHECK(po.unread("ada", 0).words.ends_with("alerts not seen yet: #2 by grace; #2 by alan"));
    ZEN_CHECK_SAME(po.see("Grace", 2, "09:05", &words, &first), std::string("ada"));
    ZEN_CHECK(first && po.see("grace", 2, "09:09", &words, &first) == "ada" && !first); // once
    ZEN_CHECK(po.see("ada", 2, "09:05", &words, &first).empty() && words == "alert 2 is for grace, alan, and only they can have seen it");
    ZEN_CHECK(po.see("grace", 1, "09:05", &words, &first).empty() && po.see("grace", 77, "09:05", &words, &first).empty());
    ZEN_CHECK(po.post("ada", {"grace,all", "", "all of you", 0}, "", &words, true) == 0 && words == "an alert calls somebody by name, and never all");
  }
  const PostOffice again(r.dir); // and it is so for a session that begins anew
  const Alerts a = again.alerts("ada", 0);
  ZEN_CHECK(a.all.size() == 2 && a.all[0].seen == "09:05" && a.all[1].seen.empty() && again.unread("ada", 0).words.ends_with("alerts not seen yet: #2 by alan"));
}

ZEN_TEST("a conversation is read whole by anyone who names it") {
  Root r;
  PostOffice po(r.dir);
  std::string words;
  po.post("ada", {"grace", "timeline", "one model?", 0}, "", &words);
  po.post("grace", {"ada", "timeline", "yes, mine", 0}, "", &words);
  po.post("grace", {"ada", "", "aside", 0}, "", &words);
  const Letters t = po.take("alan", {0, "timeline", 7});
  ZEN_CHECK_SAME(t.letters.size(), std::size_t(2));
  ZEN_CHECK_SAME(t.tag, std::int64_t(7));
  ZEN_CHECK_SAME(po.take("alan", {}).letters.size(), std::size_t(0));
}

ZEN_TEST("from next only what is newer is heard, and an empty or unaddressed letter is refused") {
  Root r;
  PostOffice po(r.dir);
  std::string words;
  po.post("ada", {"grace", "", "one", 0}, "", &words);
  const Letters first = po.take("grace", {});
  ZEN_CHECK_SAME(first.next, std::int64_t(1));
  ZEN_CHECK_SAME(po.take("grace", {first.next, "", 0}).letters.size(), std::size_t(0));
  po.post("alan", {"ada", "", "not for grace", 0}, "", &words);
  const Letters again = po.take("grace", {first.next, "", 0});
  ZEN_CHECK_SAME(again.letters.size(), std::size_t(0));
  ZEN_CHECK_SAME(again.next, std::int64_t(2)); // past what it may not read, too
  ZEN_CHECK_SAME(po.post("ada", {"", "", "nobody", 0}, "", &words), std::int64_t(0));
  ZEN_CHECK(!words.empty());
  ZEN_CHECK_SAME(po.post("ada", {"grace", "", "", 0}, "", &words), std::int64_t(0));
  ZEN_CHECK_SAME(po.last(), std::int64_t(2));
}

ZEN_TEST("letters are kept on disk and numbering goes on after a new start") {
  Root r;
  std::string words;
  {
    PostOffice po(r.dir);
    po.post("ada", {"grace", "x", "kept", 0}, "10:00", &words);
    po.post("ada", {"grace", "", "also", 0}, "10:01", &words);
  }
  PostOffice again(r.dir);
  ZEN_CHECK_SAME(again.last(), std::int64_t(2));
  const Letters t = again.take("grace", {});
  ZEN_CHECK_SAME(t.letters.size(), std::size_t(2));
  ZEN_CHECK_SAME(t.letters[0].about, std::string("x"));
  ZEN_CHECK_SAME(t.letters[1].at, std::string("10:01"));
  ZEN_CHECK_SAME(again.post("grace", {"ada", "", "three", 0}, "", &words), std::int64_t(3));
}

ZEN_TEST("letters that do not read are put beside, and no new one takes their place") {
  Root r;
  std::string words;
  {
    PostOffice po(r.dir);
    po.post("ada", {"grace", "", "kept", 0}, "10:00", &words);
  }
  ZEN_CHECK(PostOffice(r.dir).trouble().empty());
  std::ofstream(r.dir / "letters.json", std::ios::binary) << "{ cut sho";
  PostOffice po(r.dir);
  ZEN_CHECK(po.trouble().find("could not be read") != std::string::npos);
  ZEN_CHECK_SAME(po.post("ada", {"grace", "", "anew", 0}, "", &words), std::int64_t(1));
  std::ifstream in(r.dir / "letters.json.unread-1", std::ios::binary);
  ZEN_CHECK_SAME(std::string(std::istreambuf_iterator<char>(in), {}), std::string("{ cut sho"));
}

ZEN_TEST("a reader's cursor is the session's: taking from it moves it, and is kept on disk") {
  Root r;
  std::string words;
  {
    PostOffice po(r.dir);
    po.post("ada", {"grace", "", "one", 0}, "", &words);
    po.post("ada", {"grace", "", "two", 0}, "", &words);
    ZEN_CHECK_SAME(po.unread("grace", 0).letters.size(), std::size_t(2)); // a look moves nothing
    ZEN_CHECK_SAME(po.unread("grace", 0).letters.size(), std::size_t(2));
    ZEN_CHECK_SAME(po.take("grace", {-1, "", 0}).letters.size(), std::size_t(2));
    ZEN_CHECK_SAME(po.take("grace", {-1, "", 0}).letters.size(), std::size_t(0));
    ZEN_CHECK_SAME(po.cursor("grace"), std::int64_t(2));
    ZEN_CHECK_SAME(po.take("grace", {0, "", 0}).letters.size(), std::size_t(2)); // from 0: all
    ZEN_CHECK_SAME(po.cursor("grace"), std::int64_t(2));
    po.post("ada", {"grace", "", "three", 0}, "", &words);
  }
  PostOffice again(r.dir);
  ZEN_CHECK_SAME(again.cursor("grace"), std::int64_t(2));
  const Letters t = again.take("grace", {-1, "", 0});
  ZEN_CHECK_SAME(t.letters.size(), std::size_t(1));
  ZEN_CHECK_SAME(t.letters[0].text, std::string("three"));
}

ZEN_TEST("a writer is told which of its letters someone it named has not read") {
  Root r;
  PostOffice po(r.dir);
  std::string words;
  po.post("ada", {"grace,alan", "", "both", 0}, "", &words);
  po.post("ada", {"all", "", "everyone", 0}, "", &words);
  ZEN_CHECK_SAME(po.unread("ada", 0).words,
                 std::string("sent, not read yet: #1 by grace, alan"));
  po.take("grace", {-1, "", 0});
  ZEN_CHECK_SAME(po.unread("ada", 0).words, std::string("sent, not read yet: #1 by alan"));
  po.take("alan", {-1, "", 0});
  ZEN_CHECK(po.unread("ada", 0).words.empty());
  // What one wrote oneself is no letter that waits for one.
  (void)po.take("ada", {.since = -1});
  std::string said;
  (void)po.post("ada", {.to = "alan", .text = "mine"}, "now", &said);
  ZEN_CHECK_SAME(po.unread("ada", 0).letters.size(), std::size_t(0));
  (void)po.post("alan", {.to = "ada", .text = "yours"}, "now", &said);
  ZEN_CHECK_SAME(po.unread("ada", 0).letters.size(), std::size_t(1));
}

ZEN_TEST("a name is one, however its capitals are written, and so is a conversation's") {
  Root r;
  PostOffice po(r.dir);
  std::string words;
  po.post("ada", {"vision, Grace", "Timeline", "one", 0}, "", &words);
  ZEN_CHECK_SAME(po.take("Vision", {}).letters.size(), std::size_t(1));
  ZEN_CHECK_SAME(po.take("grace", {}).letters.size(), std::size_t(1));
  ZEN_CHECK_SAME(po.take("alan", {0, "timeline", 0}).letters.size(), std::size_t(1));
  ZEN_CHECK_SAME(po.take("alan", {}).letters.size(), std::size_t(0));
  ZEN_CHECK_SAME(with_names("ada,, Vision all", [](const std::string& n) { return "<" + n + ">"; }), std::string("<ada>,, <Vision> <all>"));
}

ZEN_TEST("what was sent to another spelling of a name is unread until it is taken, though its reader is past it") {
  Root r;
  std::string words;
  {
    PostOffice po(r.dir);
    po.post("ada", {"Vision", "", "one", 0}, "", &words);
    po.take("Vision", {-1, "", 0});
    // As it was kept while each spelling was a name of its own: the cursor went past what nobody had been shown.
    std::ofstream(r.dir / "letters.json", std::ios::binary)
        << R"({"last": 4, "cursors": {"Vision": 4, "grace": 4}, "letters": [{"n": 1, "from": "ada", "to": "Vision", "text": "one"},)"
        << R"({"n": 2, "from": "ada", "to": "vision,grace", "text": "two"}, {"n": 3, "from": "ada", "to": "VISION", "text": "three"}, {"n": 4, "from": "ada", "to": "all", "text": "four"}]})";
  }
  {
    PostOffice po(r.dir);
    ZEN_CHECK_SAME(po.unread("ada", 0).words, std::string("sent, not read yet: #2 by vision; #3 by VISION"));
    ZEN_CHECK_SAME(po.unread("Vision", 0).letters.size(), std::size_t(2));
    ZEN_CHECK_SAME(po.unread("grace", 0).letters.size(), std::size_t(0));
    const Letters t = po.take("Vision", {-1, "", 0});
    ZEN_CHECK_SAME(t.letters.size(), std::size_t(2));
    ZEN_CHECK_SAME(t.letters[0].to, std::string("Vision,grace")); // written down as its reader has it
    ZEN_CHECK_SAME(t.next, std::int64_t(4));
  }
  PostOffice again(r.dir);
  ZEN_CHECK_SAME(again.take("Vision", {-1, "", 0}).letters.size(), std::size_t(0));
  ZEN_CHECK(again.unread("ada", 0).words.empty());
}

ZEN_TEST("who is written otherwise from now on goes on where it was") {
  Root r;
  PostOffice po(r.dir);
  std::string words;
  po.post("ada", {"vision", "", "one", 0}, "", &words);
  po.take("vision", {-1, "", 0});
  po.post("ada", {"vision", "", "two", 0}, "", &words);
  const Letters t = po.take("Vision", {-1, "", 0});
  ZEN_CHECK_SAME(t.letters.size(), std::size_t(1));
  ZEN_CHECK_SAME(po.take("Vision", {-1, "", 0}).letters.size(), std::size_t(0));
}
