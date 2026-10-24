// The data check's report (port/check_data.cpp writes logs/check-data.txt), shared by the check files.

#pragma once

#include <cstdio>
#include "port/crash_handler.h"

namespace CheckReport {

extern FILE* gReport;
extern int gPassed;
extern int gFailed;

void Line(const char* fmt, ...);      // a line in the report
void Section(const char* name);       // a section heading (also printed)
void Check(bool ok, const char* fmt, ...);   // one check: pass or FAIL

// Run `body`; a CRASH inside it becomes a failed check named `what` (the check mode's crash handler throws).
template <typename F> void Guarded(const char* what, F&& body) {
    try {
        body();
    } catch (const GameCrash& c) {
        Check(false, "%s: the game called CRASH (%s: %s)", what, c.pos, c.cause);
    }
}

} // namespace CheckReport
