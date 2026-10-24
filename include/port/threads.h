// PORT: the game's threads on PC (stage A4 M1). Code: src/port/threads.cpp.
//
// On the N64 each thread loops forever: wait for a message, handle it, wait again. libultraship's message
// queues never block (osRecvMesg returns -1 at once when a queue is empty), so on PC a thread is split in two:
//   - its entry function (the part before the loop), run once by osStartThread. It ends by calling
//     Port_SetThreadStep with
//   - its step function (one pass of the loop): handle one message if there is one and return true, or
//     return false at once if there is none (the thread is waiting).
// Port_RunThreads runs the steps, highest priority first, until every thread is waiting. It is called by the
// scheduler (Port_SchedRetrace, include/port/sched.h), so everything runs on the main thread, in a fixed order.

#pragma once

#include "libultraship/libultra/thread.h"

typedef bool (*Port_ThreadStep)(void);

// Called by a thread's entry function, while osStartThread runs it: this is the thread's step.
// A thread that never calls it is done when its entry returns.
void Port_SetThreadStep(Port_ThreadStep step);

// Run the threads' steps until none has anything to do, highest priority first; after each step that did
// something, start again from the highest (it may have woken a higher thread). Returns whether any did.
bool Port_RunThreads(void);

// The thread running now (its entry or its step), or NULL.
OSThread* Port_CurrentThread(void);

// How many threads have been created; forget them all (check mode only).
int Port_ThreadCount(void);
void Port_ResetThreads(void);
