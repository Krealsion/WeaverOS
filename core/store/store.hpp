#pragma once

// The session's storage broker, `living.store`: a private space for each piece and each guest,
// where it keeps values by keys it chooses and nothing else can read them. Whose space an ask
// reaches is told by who asked, as the session knows the sender (the piece it loaded, the guest
// its door let in), never by anything in the ask. Each ask is answered by a reply to the asker:
// a Put or a Drop by `Kept`, a Get by `Got` (found, absent or unreadable), a Keys by `KeyList`.
//
// A zengine piece asks through a Client, made in its constructor, and names the shapes in its
// ZEN_GAME, with any of its own:
//
//     ZEN_GAME(Shop, zen::Hears<living::store::Kept, living::store::Got, living::store::KeyList>,
//              zen::Says<living::store::Put, living::store::Get, living::store::Drop,
//                        living::store::Keys>)
//
//     living::store::Client keep{*this};
//     keep.put("setups/shop", text);
//     keep.get("setups/shop", [this](const living::store::Got& g) { if (g.found()) ...; });

#include <zengine/game_state.hpp>
#include <zengine/messages.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace living::store {

inline constexpr const char* role = "living.store";

/// Keep `value` under `key` in the asker's space, in place of what was there. `shape` is what the
/// value is, said back by a Get (a shape's name and version, say). Answered by Kept once it is on
/// the disk.
struct Put {
  std::string key, value, shape;
  std::int64_t tag = 0; ///< said back in the answer, to tell answers apart
  ZENGINE_SHAPE(Put, "living.store.Put", 1, ZEN_FIELDS(key, value, shape, tag));
};

/// What the asker's space keeps under `key`. Answered by Got.
struct Get {
  std::string key;
  std::int64_t tag = 0;
  ZENGINE_SHAPE(Get, "living.store.Get", 1, ZEN_FIELDS(key, tag));
};

/// Take `key` out of the asker's space. Answered by Kept; a key not there is no trouble.
struct Drop {
  std::string key;
  std::int64_t tag = 0;
  ZENGINE_SHAPE(Drop, "living.store.Drop", 1, ZEN_FIELDS(key, tag));
};

/// The keys the asker's space keeps that begin with `prefix`. Answered by KeyList.
struct Keys {
  std::string prefix;
  std::int64_t tag = 0;
  ZENGINE_SHAPE(Keys, "living.store.Keys", 1, ZEN_FIELDS(prefix, tag));
};

/// How a Put or a Drop went: `ok`, or not, and why in `words`.
struct Kept {
  std::string key;
  std::int64_t tag = 0;
  bool ok = false;
  std::string words;
  ZENGINE_SHAPE(Kept, "living.store.Kept", 1, ZEN_FIELDS(key, tag, ok, words));
};

/// What a Get found. `state` is "found", "absent" (nothing kept under the key) or "unreadable"
/// (something is, and it cannot be read: `words` says why); `shape`, `writer` and `at` are what
/// the record beside the value says.
struct Got {
  std::string key;
  std::int64_t tag = 0;
  std::string state, value, shape, writer, at, words;
  bool found() const { return state == "found"; }
  ZENGINE_SHAPE(Got, "living.store.Got", 1,
                ZEN_FIELDS(key, tag, state, value, shape, writer, at, words));
};

/// The keys a Keys asked for, in order.
struct KeyList {
  std::string prefix;
  std::int64_t tag = 0;
  std::vector<std::string> keys;
  std::string words; ///< why there are none, when that is not that none are kept
  ZENGINE_SHAPE(KeyList, "living.store.KeyList", 1, ZEN_FIELDS(prefix, tag, keys, words));
};

/// A piece's way to its space: asks, and does what was given for each answer when it comes. Made
/// in the game's constructor (it says what the game hears there), and kept as long as the game.
class Client {
public:
  explicit Client(zen::GameState& game) : _game(game) {
    game.hear<Kept>([this](const Kept& k) { done(_kept, k.tag, k); });
    game.hear<Got>([this](const Got& g) { done(_got, g.tag, g); });
    game.hear<KeyList>([this](const KeyList& l) { done(_listed, l.tag, l); });
  }
  Client(const Client&) = delete;
  Client& operator=(const Client&) = delete;

  void put(std::string key, std::string value, std::string shape = {},
           std::function<void(const Kept&)> then = {}) {
    const std::int64_t tag = ++_tag;
    if (then) _kept[tag] = std::move(then);
    _game.tell(role, Put{std::move(key), std::move(value), std::move(shape), tag});
  }
  void get(std::string key, std::function<void(const Got&)> then) {
    const std::int64_t tag = ++_tag;
    _got[tag] = std::move(then);
    _game.tell(role, Get{std::move(key), tag});
  }
  void drop(std::string key, std::function<void(const Kept&)> then = {}) {
    const std::int64_t tag = ++_tag;
    if (then) _kept[tag] = std::move(then);
    _game.tell(role, Drop{std::move(key), tag});
  }
  void keys(std::string prefix, std::function<void(const KeyList&)> then) {
    const std::int64_t tag = ++_tag;
    _listed[tag] = std::move(then);
    _game.tell(role, Keys{std::move(prefix), tag});
  }
  /// Asks not answered yet. With no session (a game run alone) none ever are.
  std::size_t waiting() const { return _kept.size() + _got.size() + _listed.size(); }

private:
  template <class T>
  static void done(std::map<std::int64_t, std::function<void(const T&)>>& waiting,
                   std::int64_t tag, const T& t) {
    const auto at = waiting.find(tag);
    if (at == waiting.end()) return;
    const auto then = std::move(at->second);
    waiting.erase(at);
    then(t);
  }
  zen::GameState& _game;
  std::int64_t _tag = 0;
  std::map<std::int64_t, std::function<void(const Kept&)>> _kept;
  std::map<std::int64_t, std::function<void(const Got&)>> _got;
  std::map<std::int64_t, std::function<void(const KeyList&)>> _listed;
};

} // namespace living::store
