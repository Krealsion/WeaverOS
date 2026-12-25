#include "again.hpp"
#include "place.hpp"

#include <small.hpp>
#include <zengine/kept.hpp>

#include <algorithm>

namespace terminal {

namespace {
using zen::Kept;
constexpr std::size_t most_said = 2000;

std::filesystem::path file() { return Place::here().own() / "again.json"; }
} // namespace

bool Carried::write() const {
  Kept::List rows, mine;
  for (std::size_t i = said.size() > most_said ? said.size() - most_said : 0; i < said.size(); ++i) {
    Kept row(Kept::Map{});
    row["by"] = std::int64_t(said[i].by), row["who"] = said[i].who, row["words"] = said[i].words;
    rows.push_back(std::move(row));
  }
  for (const std::string& each : own) mine.emplace_back(each);
  Kept all(Kept::Map{});
  all["said"] = std::move(rows), all["own"] = std::move(mine), all["line"] = line, all["next_label"] = next_label;
  all["follows"] = follows, all["follows_from"] = follows_from, all["x"] = x, all["y"] = y, all["desk"] = desk, all["full"] = full;
  return write_whole(file(), all.to_text());
}

bool Carried::read(Carried* to) {
  const auto text = living::read_file(file());
  const auto all = text ? Kept::from_text(*text) : std::nullopt;
  const Kept* rows = all ? all->find("said") : nullptr;
  if (!rows || !rows->list()) return false;
  const auto words = [](const Kept& in, const char* name) {
    const Kept* v = in.find(name);
    return v && v->as_text() ? *v->as_text() : std::string{};
  };
  const auto number = [](const Kept& in, const char* name, std::int64_t otherwise) {
    const Kept* v = in.find(name);
    return v ? v->as_whole().value_or(otherwise) : otherwise;
  };
  Carried c;
  for (const Kept& row : *rows->list())
    c.said.push_back({Said::By(std::clamp<std::int64_t>(number(row, "by", 0), 0, std::int64_t(Said::By::Trouble))), words(row, "who"), words(row, "words")});
  if (const Kept* mine = all->find("own"); mine && mine->list())
    for (const Kept& each : *mine->list())
      if (each.as_text()) c.own.push_back(*each.as_text());
  c.line = words(*all, "line"), c.next_label = number(*all, "next_label", 0);
  c.follows = words(*all, "follows"), c.follows_from = number(*all, "follows_from", -1);
  c.x = number(*all, "x", 0), c.y = number(*all, "y", 0);
  if (const Kept* open = all->find("desk")) c.desk = open->as_bool().value_or(false);
  if (const Kept* whole = all->find("full")) c.full = whole->as_bool().value_or(false);
  *to = std::move(c);
  return true;
}

void Carried::forget() {
  std::error_code none;
  std::filesystem::remove(file(), none);
}

} // namespace terminal
