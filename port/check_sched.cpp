// The check mode's scheduler and threads section (stage A4 M1). Fake threads shaped like the game's (see
// include/port/threads.h and include/port/sched.h) run through the PC scheduler, and each one writes what it
// handled into a trace that the checks compare with what the N64 would have done:
//   audio      priority 11: on a retrace it sends an audio task, then waits for that task's done message
//   controller priority 10: on a retrace it reads the pads (nothing else)
//   app        priority 8:  on a retrace it sends a graphics task; the task's done message comes back to it
// (the game's own: audioProc 11, Controller::proc 10, appProc 8.)

#include "check_sched.h"
#include "check_report.h"

#include <cstring>
#include <string>
#include "typedefs.h"
#include "engine/crash.h"
#include "port/os_extra.h"
#include "port/sched.h"
#include "port/threads.h"

using namespace CheckReport;

namespace {

std::string gTrace;   // what the threads handled, in order: "A:retrace C:retrace ..."
void Note(const char* what) {
    if (!gTrace.empty()) gTrace += ' ';
    gTrace += what;
}

OSSched gSched;
int gGfxTasks = 0, gAudioTasks = 0;
void GfxHandler(OSScTask*) { gGfxTasks++; }
void AudioHandler(OSScTask*) { gAudioTasks++; }

// What a client receives: the first 16 bits are the message type.
s16 MsgType(OSMesg m) { return *(s16*)m.ptr; }

// ---- audio ----
OSThread gAudioThread;
OSScClient gAudioClient;
OSMesgQueue gAudioQ, gAudioDoneQ;
OSMesg gAudioBuf[4], gAudioDoneBuf[1];
OSScTask gAudioTask;
s16 gAudioTaskMsg = OS_SC_DONE_MSG;
bool gAudioWaiting = false;

bool AudioStep() {
    OSMesg m;
    if (gAudioWaiting) {
        if (osRecvMesg(&gAudioDoneQ, &m, OS_MESG_NOBLOCK) == -1) return false;
        gAudioWaiting = false;
        Note("A:done");
        return true;
    }
    if (osRecvMesg(&gAudioQ, &m, OS_MESG_NOBLOCK) == -1) return false;
    if (MsgType(m) == OS_SC_RETRACE_MSG) {
        Note("A:retrace");
        gAudioTask = {};
        gAudioTask.list.t.type = M_AUDTASK;
        gAudioTask.msgQ = &gAudioDoneQ;
        gAudioTask.msg = MesgPtr(&gAudioTaskMsg);
        osSendMesg(osScGetCmdQ(&gSched), MesgPtr(&gAudioTask), OS_MESG_BLOCK);
        gAudioWaiting = true;
    } else if (MsgType(m) == OS_SC_PRE_NMI_MSG) {
        Note("A:prenmi");
    }
    return true;
}
void AudioEntry(void*) {
    osCreateMesgQueue(&gAudioQ, gAudioBuf, 4);
    osCreateMesgQueue(&gAudioDoneQ, gAudioDoneBuf, 1);
    gAudioWaiting = false;
    osScAddClient(&gSched, &gAudioClient, &gAudioQ);
    Note("A:entry");
    Port_SetThreadStep(AudioStep);
}

// ---- controller ----
OSThread gContThread;
OSScClient gContClient;
OSMesgQueue gContQ;
OSMesg gContBuf[8];

bool ContStep() {
    OSMesg m;
    if (osRecvMesg(&gContQ, &m, OS_MESG_NOBLOCK) == -1) return false;
    if (MsgType(m) == OS_SC_RETRACE_MSG) Note("C:retrace");
    else if (MsgType(m) == OS_SC_PRE_NMI_MSG) Note("C:prenmi");
    return true;
}
void ContEntry(void*) {
    osCreateMesgQueue(&gContQ, gContBuf, 8);
    osScAddClient(&gSched, &gContClient, &gContQ);
    Note("C:entry");
    Port_SetThreadStep(ContStep);
}

// ---- app ----
struct FakeGtaskMsg {   // the game's GtaskMsg: the state first, then the task
    u16 state;
    OSScTask* task;
};
OSThread gAppThread;
OSScClient gAppClient;
OSMesgQueue gAppQ;
OSMesg gAppBuf[16];
OSScTask gAppTask;
FakeGtaskMsg gAppTaskMsg = {OS_SC_DONE_MSG, &gAppTask};
int gFramesInFlight = 0;

bool AppStep() {
    OSMesg m;
    if (osRecvMesg(&gAppQ, &m, OS_MESG_NOBLOCK) == -1) return false;
    FakeGtaskMsg* msg = (FakeGtaskMsg*)m.ptr;
    if (msg->state == OS_SC_RETRACE_MSG) {
        Note("P:retrace");
        gAppTask = {};
        gAppTask.list.t.type = M_GFXTASK;
        gAppTask.msgQ = &gAppQ;
        gAppTask.msg = MesgPtr(&gAppTaskMsg);
        osSendMesg(osScGetCmdQ(&gSched), MesgPtr(&gAppTask), OS_MESG_BLOCK);
        gFramesInFlight++;
    } else if (msg->state == OS_SC_DONE_MSG) {
        Note("P:done");
        gFramesInFlight--;
    } else if (msg->state == OS_SC_PRE_NMI_MSG) {
        Note("P:prenmi");
    }
    return true;
}
void AppEntry(void*) {
    osCreateMesgQueue(&gAppQ, gAppBuf, 16);
    osScAddClient(&gSched, &gAppClient, &gAppQ);
    Note("P:entry");
    Port_SetThreadStep(AppStep);
}

// ---- a client that never reads its queue (a full queue must just miss messages) ----
OSThread gIdleThread;
OSScClient gIdleClient;
OSMesgQueue gIdleQ;
OSMesg gIdleBuf[1];
void IdleEntry(void*) {
    osCreateMesgQueue(&gIdleQ, gIdleBuf, 1);
    osScAddClient(&gSched, &gIdleClient, &gIdleQ);
    Note("I:entry");   // no step: done when its entry returns
}

// ---- a thread that starts another from its entry, like InitProc ----
OSThread gInitThread;
void InitEntry(void*) {
    Note("init:start");
    osCreateThread(&gContThread, 4, ContEntry, nullptr, nullptr, 10);
    osStartThread(&gContThread);   // runs at once, before the next line
    Note("init:after-controller");
    osCreateThread(&gAudioThread, 5, AudioEntry, nullptr, nullptr, 11);
    osStartThread(&gAudioThread);
    osCreateThread(&gAppThread, 2, AppEntry, nullptr, nullptr, 8);
    osStartThread(&gAppThread);
    osCreateThread(&gIdleThread, 7, IdleEntry, nullptr, nullptr, 9);
    osStartThread(&gIdleThread);
    osSetThreadPri(nullptr, OS_PRIORITY_IDLE);   // as InitProc lowers itself (NULL: this thread)
    Note("init:end");
}

// ---- a thread whose step always says it worked ----
OSThread gBusyThread;
bool BusyStep() { return true; }
void BusyEntry(void*) { Port_SetThreadStep(BusyStep); }

void Expect(const char* what, const char* expected) {
    Check(gTrace == expected, "%s: %s", what, gTrace.c_str());
    if (gTrace != expected) Line("    expected: %s", expected);
    gTrace.clear();
}

} // namespace

void CheckSchedAndThreads() {
    Section("A4 M1 scheduler and threads");
    Port_ResetThreads();
    gTrace.clear();
    gGfxTasks = gAudioTasks = 0;

    Guarded("start-up", [] {
        osCreateScheduler(&gSched, nullptr, 12, 0, 1);
        Port_SchedSetHandlers(&gSched, GfxHandler, AudioHandler);
        osCreateThread(&gInitThread, 1, InitEntry, nullptr, nullptr, 1);
        osStartThread(&gInitThread);
        Expect("each thread's entry runs when it's started (one started inside another runs at once)",
               "init:start C:entry init:after-controller A:entry P:entry I:entry init:end");
        Check(Port_ThreadCount() == 5, "5 threads recorded (%d)", Port_ThreadCount());
        Check(gInitThread.priority == OS_PRIORITY_IDLE, "osSetThreadPri(NULL, ...) set the running thread's priority");
        Check(gSched.clientList == &gIdleClient && gIdleClient.next == &gAppClient &&
                  gAppClient.next == &gAudioClient && gAudioClient.next == &gContClient,
              "clients are listed newest first, as in libultra");
    });

    Guarded("one retrace", [] {
        Port_SchedRetrace(&gSched);
        // Highest priority first; after each step that did something, from the top again. Both tasks are run
        // once every thread waits, and their done messages are handled in the same retrace.
        Expect("one retrace: threads by priority, then the tasks, then their done messages",
               "A:retrace C:retrace P:retrace A:done P:done");
        Check(gGfxTasks == 1 && gAudioTasks == 1, "each task went to its handler once (graphics %d, audio %d)",
              gGfxTasks, gAudioTasks);
        Check(gSched.taskCount == 2 && gFramesInFlight == 0, "2 tasks run, no frame left in flight");
        Check(gAppTask.totalTime < 46875000ull, "a task's time is measured (%llu cycles)",
              (unsigned long long)gAppTask.totalTime);
    });

    Guarded("more retraces", [] {
        for (int i = 0; i < 100; i++) Port_SchedRetrace(&gSched);
        Check(gTrace.size() == 100 * std::string("A:retrace C:retrace P:retrace A:done P:done ").size() - 1,
              "100 more retraces: the same pattern each time");
        gTrace.clear();
        Check(gGfxTasks == 101 && gAudioTasks == 101 && gSched.retraceCount == 101, "101 retraces, 101 tasks of each kind");
        Check(gIdleQ.validCount == 1, "a client that never reads its queue just misses messages (queue still holds 1)");
    });

    Guarded("priorities", [] {
        osSetThreadPri(&gAppThread, 12);   // now above audio
        Port_SchedRetrace(&gSched);
        Expect("after osSetThreadPri, the app (now 12) goes first, for its done message too",
               "P:retrace A:retrace C:retrace P:done A:done");
        osSetThreadPri(&gAppThread, 8);
    });

    Guarded("pre-NMI", [] {
        Port_SchedPreNMI(&gSched);
        Expect("the reset message reaches every client", "A:prenmi C:prenmi P:prenmi");
    });

    Guarded("two retraces per frame", [] {
        OSSched saved = gSched;
        gSched.numFields = 2;
        gSched.retraceCount = 0;
        Port_SchedRetrace(&gSched);
        Expect("numFields 2: nothing on the first retrace", "");
        Port_SchedRetrace(&gSched);
        Expect("numFields 2: a frame on the second", "A:retrace C:retrace P:retrace A:done P:done");
        gSched.numFields = saved.numFields;
        gSched.retraceCount = saved.retraceCount;
    });

    // These CRASH on purpose (the check mode's crash handler throws).
    bool crashed = false;
    try {
        Port_SetThreadStep(BusyStep);
    } catch (const GameCrash&) {
        crashed = true;
    }
    Check(crashed, "Port_SetThreadStep outside a thread's entry CRASHes");
    crashed = false;
    try {
        osCreateThread(&gBusyThread, 9, BusyEntry, nullptr, nullptr, 13);
        osStartThread(&gBusyThread);
        Port_SchedRetrace(&gSched);
    } catch (const GameCrash& c) {
        crashed = strstr(c.pos, "Port_RunThreads") != nullptr;
    }
    Check(crashed, "a thread that never waits CRASHes instead of hanging");

    Port_ResetThreads();
    Check(Port_ThreadCount() == 0 && Port_CurrentThread() == nullptr, "the thread table is empty again");
    gTrace.clear();
}
