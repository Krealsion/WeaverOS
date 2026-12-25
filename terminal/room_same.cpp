#include "room_same.hpp"

#include <zengine/kept.hpp>

#include <algorithm>
#include <regex>

namespace terminal {

std::vector<Differs> what_differs(const std::string& book) {
  std::vector<Differs> out;
  if (const auto all = zen::Kept::from_text(book))
    if (const zen::Kept* list = all->find("differs"); list && list->list())
      for (const zen::Kept& one : *list->list())
        if (const zen::Kept *form = one.find("form"), *as = one.find("as"); form && as && form->as_text() && as->as_text()) out.push_back({*form->as_text(), *as->as_text()});
  if (!out.empty()) return out;
  return {{R"(\b\d{4}-\d\d-\d\d\b)", "{date}"},
          {R"(\b\d\d:\d\d(:\d\d)?(\.\d+)?\b)", "{time}"},
          {R"(\b(\d+(\.\d+)?) (seconds?|minutes?|hours?|days?|ms|s)\b)", "{long}"},
          {R"(\b(\d+([.,]\d+)?) (bytes|KB|MB|GB)\b)", "{size}"},
          {R"(127\.0\.0\.1:\d+)", "{port}"},
          {R"(\b(process|pid) \d+)", "$1 {number}"},
          {R"((#|\bsteps? |\bstep=)\d+)", "$1{number}"},
          {R"(\b(\d+) steps?\b)", "{number} steps"},
          {R"(\b(?=[0-9a-f]*\d)[0-9a-f]{8,64}\b)", "{build}"}};
}

std::vector<std::string> same_of(const std::vector<std::string>& rows, const std::vector<Differs>& differs) {
  std::vector<std::pair<std::regex, const std::string*>> forms;
  for (const Differs& d : differs) {
    try {
      forms.emplace_back(std::regex(d.form), &d.as);
    } catch (const std::regex_error&) { // of a list that somebody wrote: the others count
    }
  }
  std::vector<std::string> out;
  for (std::string row : rows) {
    for (std::size_t at = 0; (at = row.find("{room}", at)) != std::string::npos;)
      for (at += 6; at < row.size() && row[at] != ' ' && row[at] != '"' && row[at] != '\''; ++at)
        if (row[at] == '\\') row[at] = '/';
    for (const auto& [form, as] : forms) row = std::regex_replace(row, form, *as);
    while (!row.empty() && row.back() == ' ') row.pop_back();
    out.push_back(std::move(row));
  }
  while (!out.empty() && out.back().empty()) out.pop_back();
  return out;
}

} // namespace terminal
