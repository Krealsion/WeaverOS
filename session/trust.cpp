// An application out of its box, and back into it. A package may bring two builds of the same version: the one for the box, which is what runs once
// it is put in, and one for this system, which nothing holds. The second runs by a person's word alone.
//
// Four things hold for that word:
// - It is a person's to say, and given in the session's own window. An agent that says it is refused at the desk's gate (core/who), so that it does
//   not bring the window up either; and a load or a reload that names the file itself, or a copy of it, is refused too, whoever says it.
// - Enter, Cancel, a no and a denial are one here: it goes on in its box, and nothing waits or is held against it.
// - It is for the version that there is. A newer one comes in its box, and is asked about, as the one before had none by then.
// - `trust <name> back` asks nothing, as what goes into its box can do less.

#include "desk.hpp"
#include "session.hpp"
#include "small.hpp"

#include <zen/content_id.hpp>

#include <line_words.hpp>

#include <format>
#include <utility>

namespace living {

bool Session::is_without_its_box(const std::string& name, const fs::path& file) const {
  const apps::App* a = _apps.named(name);
  // By its bytes: one path is written in many ways, and a copy lies anywhere.
  return a && a->now && a->now.boxed && !a->now.other.empty() && loom::file_content_id_or_empty(utf8(file)) == a->now.other_build;
}

bool Session::is_out_of_its_box(const std::string& name) const {
  const apps::App* a = _apps.named(name);
  return a && a->now && !a->now.boxed && a->now.other.ends_with(".wasm");
}

bool Session::trust(const std::string& asked, bool back, const std::string& by, std::string* words) {
  const std::string name = as_written(asked);
  const apps::App* const a = _apps.named(name);
  const auto no = [&](std::string why) { return *words = std::move(why), false; };
  if (!a) return no(piece_named(name) ? "'" + name + "' is not installed: it runs from the folder that it was built in" : "nothing called '" + name + "' is installed. `apps` lists what is");
  if (!a->trouble.empty()) return no(a->trouble);
  if (a->next) return no(std::format("'{}' {} waits for the person's answer; that comes first", name, a->next.called()));
  const std::string called = a->now.called();
  const bool out = is_out_of_its_box(name);
  if (!a->now.boxed && !out) return no(std::format("'{}' {} has no box: it came as a program, and as nothing else", name, called));
  if (out && !back) return *words = std::format("'{}' {} is out of its box already. `trust {} back` puts it into it again", name, called, name), true;
  if (!out && back) return *words = std::format("'{}' {} is in its box", name, called), true;
  // What is not written down with its sum is not vouched for, whatever lies in the folder.
  if (a->now.other.empty()) return no(std::format("no build without a box is written down for '{}' {}, so it stays in its own. If its .zip has one, `take` that .zip once more, and then say it again", name, called));
  if (!piece_named(name)) return no("'" + name + "' is closed: `launch " + name + "` opens it, and then say it again");
  if (request_named(name)) return no("the person is being asked about '" + name + "' already: that one is to be answered first");

  const fs::path file = _apps.folder_of(*a, a->now) / path_of(a->now.other);
  if (loom::file_content_id_or_empty(utf8(file)) != a->now.other_build)
    return no(std::format("the other build of '{}' {}, at {}, is not the one that came with it: somebody changed it. `take` its .zip again", name, called, utf8(file)));
  std::string why;
  std::optional<loom::host::AuthorityRule> had;
  if (const loom::host::AuthorityRule* now = _store.find(name); back && now && now->may_run) {
    had = *now;
    loom::host::AuthorityRule rule = *now;
    rule.content_id = a->now.other_build, rule.trust_rebuilds = false, rule.send = speech_for(name, true);
    rule.note = by + " puts it back into its box, about which nobody is asked";
    if (!_store.put(rule, &why)) note(name, why, true);
  }
  const bool ok = [&] {
    const Trusting now(&_trusting, true);
    return reload(name, utf8(file), nullptr, words, by);
  }();
  if (const Request* r = request_named(name); r && r->trusts) return *words = std::format("you are asked in the session's own dialog whether '{}' {} is let out of its box; it goes on in it until you say so. `approvals wait {}` hears the answer", name, called, name), true;
  if (!ok && had && !_store.put(*had, &why)) note(name, why, true); // what goes on is as it was allowed
  return ok;
}

std::string Session::is_the_other(const std::string& name) {
  apps::App* a = _apps.named(name);
  if (!a || !a->now || a->now.other.empty()) return {};
  apps::App is = *a;
  std::swap(is.now.library, is.now.other), std::swap(is.now.build, is.now.other_build), is.now.boxed = !is.now.boxed;
  std::string why;
  if (!_apps.write(is, &why)) note(name, "which of its two builds runs could not be written down, so after a restart it is as it was before: " + why, true);
  *a = is;
  return is.now.boxed ? std::format("'{}' {} is in its box again, and goes on with what it keeps", name, is.now.called())
                      : std::format("'{}' {} is out of its box, and goes on with what it keeps. `trust {} back` puts it into it again", name, is.now.called(), name);
}

void Session::stays_in_its_box(const Request& waits, const std::string& hand) {
  const std::string name = waits.name, words = "'" + name + "' stays in its box, as it was";
  drop_request(name, waits.kind);
  note(name, words + " (" + hand + ")", false);
  tell(_desk_id, Answered{name, false, words});
}

FirstLook Session::look_of_trust(const Request& r) const {
  const apps::App* a = _apps.named(r.name);
  if (!a || !a->now) return {};
  const apps::Version& v = a->now;
  FirstLook out;
  out.bold = "Let '" + a->name + "' out of its box?";
  out.plain = std::format("'{}' {} brought a second build along, made for this PC. That one is a program, and nothing holds a program. It can do everything on this PC that you can: read and delete your files, use the internet, start other programs, and use what else is open here.\n\n"
                          "{}\n\n"
                          "It is the same application, and goes on with what it remembers. This is about version {} alone. `trust {} back` puts it into its box again, but takes back nothing that it did meanwhile.\n\n"
                          "Say yes only if you know who made it, and trust them.",
                          a->name, v.called(), v.repo.empty() ? "From " + origin(v) + ". Nobody here knows who made it." : "It is from " + places::shown(v.repo) + ".", v.called(), a->name);
  out.yes = "Yes, I trust who made it", out.no = "No\nIt goes on in its box";
  out.bold = terminal::harmless(out.bold), out.plain = terminal::harmless(out.plain, true); // whoever wrote what is in it
  out.warns = out.for_now = true;
  return out;
}

std::string Session::trust_words(const std::string& name) const {
  const apps::App* a = _apps.named(name);
  if (is_out_of_its_box(name)) return "it is out of its box, by a person's word: `trust " + name + " back` puts it into it again";
  if (a && a->now && a->now.boxed && !a->now.other.empty()) return "it brought a build without a box along: `trust " + name + "` lets it out, once you said yes in the session's window";
  return {};
}

void Desk::does(const msg::Trust& m, loom::Mail& mail) {
  std::string words;
  if (_s->trust(m.name, m.back, _s->who(mail.sender()), &words)) (void)mail.answer(loom::Result{words});
  else (void)mail.answer(loom::Refused{words});
}

} // namespace living
