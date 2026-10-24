// PORT: the game's threads on PC (stage A4 M1). See include/port/threads.h for how a thread is split into
// its entry function and its step. Replaces the A2 T7 stubs osCreateThread / osStartThread / osSetThreadPri.

#include "port/threads.h"

#include <stddef.h>
#include "typedefs.h"
#include "port/os_extra.h"
#include "engine/crash.h"

#define FILENAME "src/port/threads.cpp"

namespace {

struct PortThread {
    OSThread* thread;
    void (*entry)(void*);
    void* arg;
    Port_ThreadStep step;   // NULL until its entry sets one (or forever, for a thread that only sets up)
    bool started;
    int order;              // creation order: ties in priority run in this order
};

constexpr int kMaxThreads = 16;   // the game makes 6
PortThread sThreads[kMaxThreads];
int sCount = 0;
int sNextOrder = 0;
PortThread* sCurrent = nullptr;   // the thread whose entry or step is running

PortThread* Find(OSThread* t) {
    for (int i = 0; i < sCount; i++)
        if (sThreads[i].thread == t) return &sThreads[i];
    return nullptr;
}

} // namespace

// Record a thread. The stack isn't used: on PC everything runs on the main thread's stack.
void osCreateThread(OSThread* thread, OSId id, void (*entry)(void*), void* arg, void* sp, OSPri priority) {
    PortThread* p = Find(thread);
    if (!p) {
        if (sCount == kMaxThreads) CRASH("threads.cpp::osCreateThread", "too many threads");
        p = &sThreads[sCount++];
    }
    thread->id = id;
    thread->priority = priority;
    thread->state = OS_STATE_STOPPED;
    p->thread = thread;
    p->entry = entry;
    p->arg = arg;
    p->step = nullptr;
    p->started = false;
    p->order = sNextOrder++;
}

// Run the thread's entry function now. Every thread the game starts is started by a thread of lower priority,
// so on the N64 too it ran at once, up to the point where it first waited for a message.
void osStartThread(OSThread* thread) {
    PortThread* p = Find(thread);
    if (!p) CRASH("threads.cpp::osStartThread", "the thread was never created");
    if (p->started) return;
    p->started = true;
    thread->state = OS_STATE_RUNNING;
    PortThread* caller = sCurrent;
    sCurrent = p;
    p->entry(p->arg);
    sCurrent = caller;
    thread->state = p->step ? OS_STATE_WAITING : OS_STATE_STOPPED;
}

// NULL means the thread that is running, as in libultra.
void osSetThreadPri(OSThread* thread, OSPri priority) {
    if (!thread) {
        if (!sCurrent) return;
        thread = sCurrent->thread;
    }
    thread->priority = priority;
}

void Port_SetThreadStep(Port_ThreadStep step) {
    if (!sCurrent) CRASH("threads.cpp::Port_SetThreadStep", "called outside a thread's entry function");
    sCurrent->step = step;
}

bool Port_RunThreads(void) {
    bool any = false;
    // Each step that did something can wake any thread (it may send a message), so start again from the top;
    // a thread that never stops working is a bug, so stop after far more steps than a frame needs.
    for (int round = 0; round < 100000; round++) {
        PortThread* best = nullptr;
        bool worked = false;
        // threads in priority order, highest first (ties: the one created first)
        bool tried[kMaxThreads] = {};
        for (;;) {
            best = nullptr;
            for (int i = 0; i < sCount; i++) {
                PortThread* p = &sThreads[i];
                if (tried[i] || !p->started || !p->step) continue;
                if (!best || p->thread->priority > best->thread->priority ||
                    (p->thread->priority == best->thread->priority && p->order < best->order))
                    best = p;
            }
            if (!best) break;
            tried[best - sThreads] = true;
            PortThread* caller = sCurrent;
            sCurrent = best;
            best->thread->state = OS_STATE_RUNNING;
            bool did = best->step();
            best->thread->state = OS_STATE_WAITING;
            sCurrent = caller;
            if (did) {
                worked = true;
                break;
            }
        }
        if (!worked) return any;
        any = true;
    }
    CRASH("threads.cpp::Port_RunThreads", "a thread never stopped working (a step always returns true)");
    return any;
}

OSThread* Port_CurrentThread(void) { return sCurrent ? sCurrent->thread : nullptr; }

int Port_ThreadCount(void) { return sCount; }

void Port_ResetThreads(void) {
    sCount = 0;
    sNextOrder = 0;
    sCurrent = nullptr;
}
