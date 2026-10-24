// PORT: the port's own log (see port/port_log.h).

#include "port/port_log.h"

#include <cstdarg>
#include <cstdio>

namespace {
FILE* gFile = nullptr;
} // namespace

void Port_OpenLog(const char* path) {
    if (gFile) fclose(gFile);
    gFile = fopen(path, "w");
}

void Port_CloseLog(void) {
    if (gFile) fclose(gFile);
    gFile = nullptr;
}

void Port_Log(const char* fmt, ...) {
    char line[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    fprintf(stderr, "[gwernia] %s\n", line);
    fflush(stderr);
    if (gFile) {
        fprintf(gFile, "%s\n", line);
        fflush(gFile);   // a crash must not lose the last lines
    }
}
