// PORT: the port's own log (see port/port_log.h).

#include "port/port_log.h"

#include <cstdarg>
#include <cstdio>

namespace {
FILE* gFile = nullptr;
constexpr int kMaxStubs = 64;
const char* gStubs[kMaxStubs];
int gStubCount = 0;
} // namespace

void Port_NoteStub(const char* name) {
    if (gStubCount < kMaxStubs) gStubs[gStubCount++] = name;
    Port_Log("stub called: %s", name);
}
int Port_StubCount(void) { return gStubCount; }
const char* Port_StubName(int i) { return i >= 0 && i < gStubCount ? gStubs[i] : ""; }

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

static const char* gPhase = "starting";
void Port_SetPhase(const char* phase) { gPhase = phase; }
const char* Port_Phase(void) { return gPhase; }

