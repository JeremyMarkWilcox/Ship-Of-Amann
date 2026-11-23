// PORT (J4, P5): the freeze watchdog. A crash writes a report (port/report.h); a freeze used to leave nothing: the
// game stops answering and the player closes the window. A small thread of its own watches a heartbeat the main loop
// beats after every retrace (port/main.cpp; the Linux harness's loop too). When it hasn't beaten for 10 seconds, the
// watchdog takes the main thread's stack and writes a report as a crash's (crashes/<date-time>/, "freeze"), says where
// (a box on Windows, unless a script runs), and keeps waiting: if the game comes back, the log says "recovered after N
// s" and a later freeze is reported again. Not while a debugger is attached. Code: src/port/watchdog.cpp.
#pragma once

#include <string>

void Port_WatchdogStart(int seconds);   // (the main thread, just before the main loop: its thread is the one watched)
void Port_WatchdogBeat();               // (each pass of the main loop)
void Port_WatchdogStop();
void Port_WatchdogSetSeconds(int seconds);   // a script's `watchdog <s>` (the tests' shorter wait)
int Port_WatchdogFreezes();                  // freeze reports written this run (a script's `expect freezes <n>`)
// The test tool: the main thread busy for `seconds` (a script's `freeze <s>`), as a game loop that never ends would be.
void Port_WatchdogTestFreeze(int seconds);

// (from Eternal Chaos's E9g) A problem told in a box (Windows; the log only elsewhere), from any thread: the box this
// file's freeze report uses. A lead-in that failed (a story point that couldn't be loaded) says why (script.cpp).
void Port_ProblemBox(const std::string& text);
