// PORT: CRASH on PC (see engine/crash.h and port/crash_handler.h).

#include <cstdio>
#include <cstdlib>
#include "engine/crash.h"
#include "port/crash_handler.h"

namespace {

void DefaultHandler(const char* pos, const char* cause) {
    fprintf(stderr, "\n[gwernia] the game stopped: %s\n  %s\n", pos ? pos : "?", cause ? cause : "?");
    fflush(stderr);
    abort();
}

Port_CrashHandler gHandler = DefaultHandler;

} // namespace

void Port_SetCrashHandler(Port_CrashHandler handler) {
    gHandler = handler ? handler : DefaultHandler;
}

void Port_GameCrash(const char* pos, const char* cause) {
    gHandler(pos, cause);
    abort();   // a handler must not return
}
