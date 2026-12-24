// Put before the dialog's libraries (LD_PRELOAD, asking.py): it ends the dialog as its window goes. Xlib does so by
// itself, now and then: SDL sends its window a word over a connection of its own, and when the window went before the
// server came to that, Xlib ends the program.
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <unistd.h>

extern "C" void SDL_DestroyWindow(void* window) {
  if (std::strcmp(program_invocation_short_name, "weaveros-ask") == 0) std::fprintf(stderr, "falls-late: ended as its window went\n"), _exit(1);
  if (const auto next = reinterpret_cast<void (*)(void*)>(::dlsym(RTLD_NEXT, "SDL_DestroyWindow"))) next(window);
}
