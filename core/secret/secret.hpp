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
/// Whose this file or folder is, when it is another account's, and neither this one's nor the system's own; empty when
/// it is not, or is not there. On Windows, where a person's own folder lets nobody else make anything in it, it is not
/// asked, and this is always empty.
std::string strangers(const std::filesystem::path& file);
/// Why nothing may be written into this folder: it is another account's, or holds something of theirs, put there while
/// it was open to them. A secret would be written into their file, or over whatever their link leads to. It and each
/// folder in it is closed first, so that nothing more comes. Empty when all is well, or it is not there yet.
std::string strangers_in(const std::filesystem::path& folder);
/// The same of a folder that is there: closed to every other account. Empty when it is, or why it is not.
std::string close_folder(const std::filesystem::path& folder);

} // namespace living::secret
