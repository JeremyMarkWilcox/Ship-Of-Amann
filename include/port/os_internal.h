// PORT: minimal PC-port stand-in for the one internal libultra call the game uses (libultraship
// doesn't declare it). Written from how the game uses it (the crash screen, src/engine/crashInfo.cpp);
// defined as a stub in T7, and the crash screen itself is revisited with the main loop in stage A4.

#pragma once

#include "libultraship/libultra/thread.h"

// The thread that caused the last CPU exception, or NULL.
OSThread* __osGetCurrFaultedThread(void);
