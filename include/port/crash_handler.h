// PORT: what happens when the game calls CRASH (see engine/crash.h).

#pragma once

// The default prints the position and cause to stderr and stops the program. The check mode installs one
// that throws GameCrash, so a failing check is reported instead of ending the run.
typedef void (*Port_CrashHandler)(const char* pos, const char* cause);
void Port_SetCrashHandler(Port_CrashHandler handler);

struct GameCrash {
    char pos[128];
    char cause[256];
};
