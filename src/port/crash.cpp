// PORT: CRASH on PC (see engine/crash.h and port/crash_handler.h).

#include <cstdio>
#include <cstdlib>
#include "engine/crash.h"
#include "port/crash_handler.h"
#include "port/port_log.h"
#include "port/report.h"   // (stage J)

namespace {

void DefaultHandler(const char* pos, const char* cause) {
    Port_Log("the game stopped: %s: %s", pos ? pos : "?", cause ? cause : "?");
    char what[512];
    snprintf(what, sizeof(what), "the game's CRASH at %s: %s", pos ? pos : "?", cause ? cause : "?");
    Port_ReportWrite("crash", what, nullptr);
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
