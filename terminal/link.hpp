#pragma once

// The way from the terminal to the session: one guest's connection, on a thread of its own, so that
// the window never waits for it. It connects by itself, and again when the session has gone and come
// back. What arrives is gathered here until the terminal takes it, which a window that is put away
// does not do; so there is a limit, and what goes past it is counted. An ask's end is never lost.
//
// An ask ends in one of three ways: answered, refused (in words), or not known, when no answer came
// before its time was up or the session went. Not known is not a failure: it may have been done.

#include <zen/registry.hpp>
#include <zen/schema.hpp>
#include <zen/value.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace terminal {

/// Something that arrived.
struct Arrival {
  enum class Kind {
    Answer,   ///< Loom says that this is the answer to `ask`
    Done,     ///< a message sent without waiting for an answer was delivered, and all it set going
    Refused,  ///< `words` say by whom and why
    NotKnown, ///< it may have been done or not; `words` say what is known
    Word      ///< a message nobody here asked for
  };
  Kind kind = Kind::Word;
  std::uint64_t ask = 0; ///< what `ask` or `send` gave back; 0 for a Word
  std::optional<loom::Value> value;
  std::string words;
  std::uint64_t sender = 0;   ///< as Loom stamped it
  std::string as_role;        ///< the role it was said as, if any
};

/// How things stand with the session.
struct Standing {
  bool connected = false;
  std::string name;          ///< who the session let in
  std::string words;         ///< while it is not connected: why
  std::uint64_t session = 0; ///< goes up each time a session lets us in: another number, another session
  unsigned long process = 0;  ///< the session's
};

/// Whom a message goes to.
struct To {
  std::string role;          ///< whoever holds it, or
  std::uint64_t weave = 0;   ///< this one, or
  bool all = false;          ///< everyone who hears the shape
  bool operator==(const To&) const = default;
};

class Link {
public:
  /// Two of the reasons why it is not connected: nobody listens, and somebody does who says nothing.
  static constexpr const char *none_up = "no session is up here", *no_answer = "the session's door did not answer";
  struct Setup {
    std::filesystem::path home; ///< the session's: its door.json and guests.json say how to come in
    std::string name;
    std::size_t most_words = 500;
    std::function<void()> wake; ///< called, on the link's thread, each time something is there to take
    /// Called there with each answer and each Word as it comes, also while nobody takes them, as a window that is put away does
    /// not. It asks nothing of this link.
    std::function<void(const Arrival&)> came = {};
  };
  explicit Link(Setup setup);
  ~Link();
  Link(const Link&) = delete;
  Link& operator=(const Link&) = delete;

  /// Ask, and hear how it ended as an Arrival with the number this gives back.
  std::uint64_t ask(const To& to, const loom::Value& message, double seconds = 30);
  /// Send, and hear only whether it was delivered.
  std::uint64_t send(const To& to, const loom::Value& message);

  /// Whether a session runs at this home now, whoever may come in.
  static bool session_runs(const std::filesystem::path& home);

  Standing standing() const;
  /// A shape the session knows, as it describes it: null until it has, or when it knows none such.
  /// The first call for one asks the session. Version 0 is the newest that anything there hears.
  std::shared_ptr<const loom::Schema> shape(const std::string& name, std::uint32_t version = 0);
  /// The session was asked for this shape and knows none such.
  bool no_such_shape(const std::string& name, std::uint32_t version = 0) const;
  /// The shapes somebody in the session hears, and the versions of each.
  std::map<std::string, std::vector<std::uint32_t>> heard() const;

  /// What arrived since the last time, in order. `lost`: how many Words there was no room for.
  std::vector<Arrival> take(std::size_t* lost = nullptr);

private:
  struct Impl;
  std::unique_ptr<Impl> _;
};

} // namespace terminal
