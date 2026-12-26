// The letters for all that can be clicked: short, and none the beginning of another.

#include "marks.hpp"

#include <zengine/rehearsal.hpp>

#include <set>

using namespace terminal;

ZEN_TEST("each has a name of its own, on the home row, and none is the beginning of another") {
  for (std::size_t many = 0; many <= 81; ++many) {
    const std::vector<std::string> all = marks_for(many);
    ZEN_CHECK_SAME(std::int64_t(all.size()), std::int64_t(many));
    ZEN_CHECK_SAME(std::int64_t(std::set<std::string>(all.begin(), all.end()).size()), std::int64_t(many));
    for (const std::string& a : all) {
      ZEN_CHECK(!a.empty() && a.size() <= 2 && a.find_first_not_of("asdfghjkl") == std::string::npos);
      for (const std::string& b : all) ZEN_CHECK(a == b || !b.starts_with(a));
    }
  }
}

ZEN_TEST("the first have one letter, as many as can, and what is too many has none") {
  ZEN_CHECK_SAME(marks_for(1).front() + marks_for(9).back(), std::string("al"));
  const auto ten = marks_for(10);
  ZEN_CHECK_SAME(ten[7] + " " + ten[8] + " " + ten[9], std::string("k la ls"));
  ZEN_CHECK_SAME(std::int64_t(marks_for(500).size()), std::int64_t(81));
}
