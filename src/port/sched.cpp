// PORT: the N64 scheduler on PC (stage A4 M1). See include/port/sched.h.
//
// On the N64 the scheduler is a thread woken by the video interrupt: it tells its clients (the app, the
// controller and audio threads) about each retrace, takes the tasks they send to its command queue, runs them
// on the RSP and RDP, and sends each task's message to the task's queue when it is done. On PC the main loop
// calls Port_SchedRetrace once per retrace instead, and a task is run by its handler (A5 draws graphics tasks,
// A6 runs audio tasks) and answered at once. Replaces the A2 T7 stand-ins (whose bookkeeping is kept).

#include <string.h>
#include "typedefs.h"
#include "engine/crash.h"
#include "port/sched.h"
#include "port/threads.h"
#include "port/os_extra.h"
#include "port/audio_out.h"
#include "port/image2d.h"

#define FILENAME "src/port/sched.cpp"

void osCreateScheduler(OSSched* sc, void* stack, OSPri priority, u8 viMode, u8 numFields) {
    memset(sc, 0, sizeof(*sc));
    osCreateMesgQueue(&sc->cmdQ, sc->cmdMsgBuf, sizeof(sc->cmdMsgBuf) / sizeof(sc->cmdMsgBuf[0]));
    sc->stack = stack;
    sc->priority = priority;
    sc->viMode = viMode;
    sc->numFields = numFields ? numFields : 1;
    sc->retraceMsg.type = OS_SC_RETRACE_MSG;
    sc->prenmiMsg.type = OS_SC_PRE_NMI_MSG;
}

// New clients go to the front of the list, as in libultra.
void osScAddClient(OSSched* sc, OSScClient* client, OSMesgQueue* msgQ) {
    client->msgQ = msgQ;
    client->next = sc->clientList;
    sc->clientList = client;
}

OSMesgQueue* osScGetCmdQ(OSSched* sc) { return &sc->cmdQ; }

void Port_SchedSetHandlers(OSSched* sc, Port_TaskHandler gfx, Port_TaskHandler audio) {
    sc->gfxHandler = gfx;
    sc->audioHandler = audio;
}

namespace {

// Tell every client (a full queue misses the message, as on the N64, where the scheduler doesn't wait).
void Broadcast(OSSched* sc, OSScMsg* msg) {
    for (OSScClient* c = sc->clientList; c; c = c->next) osSendMesg(c->msgQ, MesgPtr(msg), OS_MESG_NOBLOCK);
}

// Run one task and send its "done" message. The times are what the game shows in its debug overlay.
void RunTask(OSSched* sc, OSScTask* task) {
    task->startTime = osGetTime();
    if (task->list.t.type == M_GFXTASK) {
        if (sc->gfxHandler) sc->gfxHandler(task);
    } else if (task->list.t.type == M_AUDTASK) {
        if (sc->audioHandler) sc->audioHandler(task);
    }
    task->totalTime = osGetTime() - task->startTime;
    task->state = 0;
    sc->taskCount++;
    // (OS_SC_SWAPBUFFER: on the N64 the frame buffer is shown at the next retrace; on PC the handler shows it.)
    if (task->msgQ && osSendMesg(task->msgQ, task->msg, OS_MESG_NOBLOCK) == -1)
        CRASH("sched.cpp::RunTask", "a task's done message didn't fit in its queue");
}

} // namespace

void Port_SchedRun(OSSched* sc) {
    for (int round = 0; round < 10000; round++) {
        bool worked = Port_RunThreads();
        OSMesg m;
        while (osRecvMesg(&sc->cmdQ, &m, OS_MESG_NOBLOCK) == 0) {
            RunTask(sc, (OSScTask*)m.ptr);
            worked = true;
        }
        if (!worked) return;
    }
    CRASH("sched.cpp::Port_SchedRun", "the threads and tasks never settled");
}

void Port_SchedRetrace(OSSched* sc) {
    sc->retraceCount++;
    Port_AudioOutRetrace();   // the model DAC uses a retrace of samples (A6 S3)
    Port_Image2DRetrace();    // idle sharp copies are dropped (stage F2)
    if (sc->retraceCount % sc->numFields == 0) Broadcast(sc, &sc->retraceMsg);
    Port_SchedRun(sc);
}

void Port_SchedPreNMI(OSSched* sc) {
    Broadcast(sc, &sc->prenmiMsg);
    Port_SchedRun(sc);
}
