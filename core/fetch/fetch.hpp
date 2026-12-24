#pragma once

// One question to one address of the web, by what the system has for it: WinHTTP on Windows, libcurl on Linux. It is asked
// over https alone, and who answers has to show whose the address is. Nothing is said along but the address and the
// program's name: no cookie, no name of the person's, no sign-in. Where the answer sends one elsewhere, that is
// given back and not followed, as whoever asks has to look where that is.
//
//     living::fetch::Question q{.address = "https://github.com/Krealsion/Loom/releases/latest"};
//     q.take = [&](std::string_view more) { text += more; return true; };
//     const living::fetch::Answer a = living::fetch::ask(q);
//     if (a.went != living::fetch::Went::Well) say(a.words); else if (a.status == 302) look_at(a.elsewhere);
//
// It waits for the answer, so it is asked on a thread of its own, which `stop` lets go at once.

#include <cstdint>
#include <functional>
#include <stop_token>
#include <string>
#include <string_view>

namespace living::fetch {

struct Question {
  std::string address;
  bool only_whether = false;     ///< what is there, and not the thing itself
  std::uint64_t most = 1 << 16;  ///< bytes; one that is larger is let go
  std::function<bool(std::string_view)> take; ///< each part as it comes; false: no more of it
  std::stop_token stop;
  /// For a check, whose own small server stands for the others: `http://127.0.0.1:<port>/...` is asked as well, and nothing else is.
  bool on_this_pc = false;
};

enum class Went {
  Well,      ///< it was answered, and `status` says how
  Refused,   ///< it was not asked at all: no https, or no address
  NoNetwork, ///< nobody was reached
  NotShown,  ///< who answered could not show that the address is theirs
  Late,      ///< no answer came, or no more of it
  TooMuch,   ///< larger than `most`
  Half,      ///< it ended before its end
  LetGo,     ///< by `take` or by `stop`
  NoMeans    ///< this system has nothing to ask with
};

struct Answer {
  Went went = Went::Refused;
  std::string words;       ///< what the system said when it did not go well, for a log
  int status = 0;          ///< 200, 302, 404 ...
  std::string elsewhere;   ///< the address that it sends one to
  std::int64_t size = -1;  ///< as it says beforehand; less than 0 when it does not
  std::int64_t again = -1; ///< seconds until one may ask again, when it says that; less than 0 when not
};

Answer ask(const Question& q);

/// An address taken apart: "https", "github.com", 443 and "/Krealsion/Loom". Nothing for one that names a person or a password, has
/// letters in it that no address has, or is of another kind.
struct Address {
  std::string kind, host, path;
  int port = 0;
};
Address parts_of(const std::string& address);

} // namespace living::fetch
