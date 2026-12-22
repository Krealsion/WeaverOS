/* The session's core, as the launcher sees it: plain C, so that a core built with another Loom
 * inside it can take the place of this one. `living-session.exe` is the launcher, which holds the
 * process; `living-core.dll` is the session and its Loom. A core runs until it is told to end (0),
 * fails (1), or is asked to give way to a new core (LIVING_CORE_HANDING_OVER): then it puts down
 * what every piece and weave keeps, and the launcher ends it, loads the new core and opens it,
 * which loads each of them again and gives it back what it kept. */
#ifndef LIVING_CORE_API_H
#define LIVING_CORE_API_H

#define LIVING_CORE_API_VERSION 1
#define LIVING_CORE_HANDING_OVER 75

typedef int (*LivingCoreApiFn)(void);
/* Open the session with the command line (argv[0] is the program); NULL when it did not open, with
 * what to exit with in *exit_code. */
typedef void* (*LivingCoreOpenFn)(int argc, char** argv, int* exit_code);
typedef int (*LivingCoreRunFn)(void* core);
/* After a run that returned LIVING_CORE_HANDING_OVER: the new core's path, valid until close. */
typedef const char* (*LivingCoreNextFn)(void* core);
typedef void (*LivingCoreCloseFn)(void* core);

#endif
