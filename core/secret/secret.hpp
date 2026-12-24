#pragma once

// What keeps a secret a secret, asked of the system: letters nobody can guess, the fingerprint that is kept
// in place of a secret, and files that no other account of the machine can open. Each system has a half of
// its own: secret_windows.cpp, secret_linux.cpp.

#include <cstddef>
#include <filesystem>
#include <string>

namespace living::secret {

/// So many bytes nobody can guess; empty when the system gave none.
std::string random_bytes(std::size_t n);
/// So many letters nobody can guess, of these; empty when the system gave none.
std::string unguessed(std::size_t n, const std::string& of);
/// The SHA-256 of these bytes, in small hex digits; empty when the system would not say.
std::string sha256(const std::string& bytes);
std::string hex(const std::string& bytes); ///< in small digits

/// From now on no other account can open what this process makes, unless it is let. On Windows a file is as
/// closed as the folder it is in, and a person's own folder is: there is nothing to do. On Linux a file is
/// made for every account to read, so this is said first, before anything is made.
void close_what_is_made();
/// The same of a folder that is there: closed to every other account. Empty when it is, or why it is not.
std::string close_folder(const std::filesystem::path& folder);

} // namespace living::secret
