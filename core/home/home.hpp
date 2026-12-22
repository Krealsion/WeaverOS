#pragma once

// Which session's home a piece runs in, and what it keeps there. A living session loads a piece
// from a copy in `<home>/running/`, so the folder above the piece's own library is its session's
// home. A file a piece watches, a view say, is best its session's own: an edit tried in one session
// then does not reach another.
//
//     const auto view = living::home::own_file("field", "field.view", repository_view, true);
//
// On the standard library and the system's own calls alone; no <windows.h> in this header.

#include <filesystem>
#include <string>

namespace living::home {

/// The library (or program) this code was linked into, or empty when that cannot be told.
std::filesystem::path own_library();

/// The session's home for a library at `library`: the folder above `running/`, or, if the
/// environment says `LIVING_HOME`, that. Empty when neither tells.
std::filesystem::path of(const std::filesystem::path& library);

/// The home this code runs in: `of(own_library())`.
std::filesystem::path here();

/// `<home>/views/<piece>/<name>`, the session's own copy of a file of the piece's, when there is
/// a home and the copy is there; else `repository`. With `make`, a copy of `repository` is made
/// there the first time, so each session has its own from then on.
std::filesystem::path own_file(const std::string& piece, const std::string& name,
                               const std::filesystem::path& repository, bool make = false,
                               const std::filesystem::path& home = here());

} // namespace living::home
