#pragma once

// What the programs and libraries of a session are called, which each system ends in its own way.

#if defined(_WIN32)
#define LIVING_PROGRAM ".exe"
#define LIVING_LIBRARY ".dll"
#else
#define LIVING_PROGRAM ""
#define LIVING_LIBRARY ".so"
#endif

namespace living {

inline constexpr const char* session_program = "living-session" LIVING_PROGRAM;
inline constexpr const char* session_core = "living-core" LIVING_LIBRARY;
inline constexpr const char* keeper_program = "weaveros-keeper" LIVING_PROGRAM;
inline constexpr const char* library_end = LIVING_LIBRARY;
inline constexpr const char* ask_program = "weaveros-ask"; ///< the dialog on Linux; on Windows it is the core's own

/// How the session ends when there is no display for the windows of its pieces: no fault of theirs, nor of a new program.
/// Not a small number, which `exit` in a piece may be given, nor 3, which Windows gives a program that aborts.
inline constexpr int no_display = 75;

/// All that the session's program is, where it is built and in a home. What else is beside it where it is built,
/// such as its tests, stays there. On Linux SDL is there in a folder that was handed out, and in a clone it is the system's own.
inline constexpr const char* session_parts[] = {
    session_program, session_core,
#if defined(_WIN32)
    "SDL3.dll", "wasmtime.dll",
#else
    "libwasmtime.so", "libSDL3.so.0", ask_program,
#endif
};

} // namespace living
