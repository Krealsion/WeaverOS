// The storage broker: a private space for each piece, weave and guest, at `living.store`. Whose
// space an ask reaches is told by who sent it, as this session knows it, and never by the ask; an
// ask from a sender it does not know is refused in words. Each ask is answered by a reply to the
// asker. core/store says the shapes and keeps the spaces on disk.

#include "participants.hpp"
#include "session.hpp"

#include <format>

namespace living {

bool Session::space_of(loom::WeaveId sender, std::string* kind, std::string* name,
                       std::string* writer) {
  if (const Piece* p = piece_of(sender)) {
    *kind = "pieces", *name = p->name;
    *writer = std::format("piece {} ({}'s)", p->name, p->owner);
    return true;
  }
  for (const auto& w : _weaves) {
    if (w->id == sender) {
      *kind = "weaves", *name = w->name;
      *writer = std::format("weave {} ({}'s)", w->name, w->owner);
      return true;
    }
  }
  if (_root && _root->speaks(sender)) { // the person whose root it is
    *kind = "guests", *name = _root->by();
    *writer = _root->by() + " as root";
    return true;
  }
  if (_door) {
    for (const loom::Connection& c : _door->connections()) {
      if (c.session == sender && !c.established_name.empty()) {
        *kind = "guests", *name = c.established_name;
        *writer = "guest " + c.established_name;
        return true;
      }
    }
  }
  return false;
}

namespace {
/// A guest asks and waits for the answer to its ask; a piece or weave hears a reply.
template <class T>
void respond(loom::Mail& mail, const std::string& kind, const T& t) {
  if (kind == "guests") (void)mail.answer(t);
  else (void)mail.reply(t);
}

constexpr const char* unknown =
    "the store keeps a space for each piece, weave and guest of this session, and does not know "
    "who you are";
} // namespace

void Store::on(const store::Put& m, loom::Mail& mail) {
  std::string kind, name, writer, words;
  if (!_s->space_of(mail.sender(), &kind, &name, &writer))
    return (void)mail.reply(store::Kept{m.key, m.tag, false, unknown});
  const bool ok = _s->spaces().put(kind, name, m.key, m.value, m.shape, writer, &words);
  const std::string said = ok ? std::format("kept, {} bytes", m.value.size()) : words;
  respond(mail, kind, store::Kept{m.key, m.tag, ok, said});
}

void Store::on(const store::Get& m, loom::Mail& mail) {
  std::string kind, name, writer;
  if (!_s->space_of(mail.sender(), &kind, &name, &writer))
    return (void)mail.reply(store::Got{m.key, m.tag, "absent", "", "", "", "", unknown});
  const store::Found f = _s->spaces().get(kind, name, m.key);
  respond(mail, kind, store::Got{m.key, m.tag, f.state, f.value, f.shape, f.writer, f.at, f.words});
}

void Store::on(const store::Drop& m, loom::Mail& mail) {
  std::string kind, name, writer, words;
  if (!_s->space_of(mail.sender(), &kind, &name, &writer))
    return (void)mail.reply(store::Kept{m.key, m.tag, false, unknown});
  const bool ok = _s->spaces().drop(kind, name, m.key, &words);
  respond(mail, kind, store::Kept{m.key, m.tag, ok, ok ? "dropped" : words});
}

void Store::on(const store::Keys& m, loom::Mail& mail) {
  std::string kind, name, writer, words;
  if (!_s->space_of(mail.sender(), &kind, &name, &writer))
    return (void)mail.reply(store::KeyList{m.prefix, m.tag, {}, unknown});
  auto keys = _s->spaces().keys(kind, name, m.prefix, &words);
  respond(mail, kind, store::KeyList{m.prefix, m.tag, std::move(keys), words});
}

} // namespace living
