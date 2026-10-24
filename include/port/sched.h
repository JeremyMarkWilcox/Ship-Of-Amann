// PORT: the N64 scheduler's interface, for the PC port (libultraship has none).
// Written from how the game uses it, not from Nintendo's or libreultra's headers. Stage A4 M1 made it
// real: src/port/sched.cpp. On PC the scheduler isn't a thread: the main loop calls Port_SchedRetrace once
// per retrace, which tells the clients and runs the game's threads (src/port/threads.cpp) until they wait.
//
// The game talks to the scheduler in three ways: it registers message queues as clients
// (and gets a message each retrace / before a reset), it sends tasks to the command queue,
// and it gets the task's message back when the task is done.

#pragma once

#include "libultraship/libultra/message.h"
#include "libultraship/libultra/sptask.h"
#include "libultraship/libultra/thread.h"
#include "libultraship/libultra/time.h"

// Messages sent to a client queue. The game reads them as the first 16 bits of the message
// (Controller, Audio: *msg; App: GtaskMsg::state).
#define OS_SC_RETRACE_MSG 1 // a vertical retrace happened
#define OS_SC_DONE_MSG 2    // a task finished (Graphics fills taskMsgs[].state with this)
#define OS_SC_PRE_NMI_MSG 3 // the reset button was pressed

// OSScTask::flags: what the task needs and what to do when it is done.
#define OS_SC_NEEDS_RDP 0x0001  // uses the RDP (graphics)
#define OS_SC_NEEDS_RSP 0x0002  // uses the RSP
#define OS_SC_LAST_TASK 0x0010  // last task of a frame
#define OS_SC_SWAPBUFFER 0x0040 // show `framebuffer` when done

// A message queue registered with the scheduler (OSScClient is a member of the game's
// managers; the game never reads its fields).
typedef struct OSScClient {
    struct OSScClient* next;
    OSMesgQueue* msgQ;
} OSScClient;

// The game's task layout: with the debug fields startTime/totalTime (seen in
// Graphics::CreateTask and getTaskTime), which a release build of the SDK leaves out.
typedef struct OSScTask {
    struct OSScTask* next;
    u32 state;
    u32 flags;
    void* framebuffer;
    OSTask list;
    OSMesgQueue* msgQ; // where `msg` is sent when the task is done
    OSMesg msg;
    OSTime startTime;
    OSTime totalTime;
} OSScTask;

// A message the scheduler sends to its clients (they read only `type`, as the first 16 bits).
typedef struct OSScMsg {
    s16 type; // OS_SC_RETRACE_MSG or OS_SC_PRE_NMI_MSG
} OSScMsg;

// What the PC scheduler does with a task: draw it (A5), make sound from it (A6). Until then, nothing.
typedef void (*Port_TaskHandler)(OSScTask* task);

// The scheduler. The game only passes pointers to it and embeds one (gBoot.sched).
typedef struct OSSched {
    OSMesgQueue cmdQ; // tasks go here (osScGetCmdQ)
    OSMesg cmdMsgBuf[8];
    OSScClient* clientList;
    void* stack;
    OSPri priority;
    u8 viMode;
    u8 numFields;
    // PC only:
    OSScMsg retraceMsg;  // sent to every client each frame
    OSScMsg prenmiMsg;   // sent to every client before a reset
    u32 retraceCount;    // retraces since the scheduler was made
    u32 taskCount;       // tasks run
    Port_TaskHandler gfxHandler;    // M_GFXTASK tasks (NULL: answered at once)
    Port_TaskHandler audioHandler;  // M_AUDTASK tasks (NULL: answered at once)
} OSSched;

// stack: top of the scheduler thread's stack; viMode: OS_VI_*; numFields: retraces per frame.
void osCreateScheduler(OSSched* sc, void* stack, OSPri priority, u8 viMode, u8 numFields);
void osScAddClient(OSSched* sc, OSScClient* client, OSMesgQueue* msgQ);
OSMesgQueue* osScGetCmdQ(OSSched* sc);

// ---- PC only ----
// One vertical retrace (60 a second): every numFields-th one, send OS_SC_RETRACE_MSG to each client;
// then run the game's threads and the tasks they send, until every thread is waiting. Each task is
// passed to its handler, then its `msg` goes to its `msgQ` (the "done" message).
void Port_SchedRetrace(OSSched* sc);
// The reset button: send OS_SC_PRE_NMI_MSG to each client, then run as above. (Not used yet.)
void Port_SchedPreNMI(OSSched* sc);
// Run the threads and tasks until every thread is waiting (Port_SchedRetrace does this itself).
void Port_SchedRun(OSSched* sc);
void Port_SchedSetHandlers(OSSched* sc, Port_TaskHandler gfx, Port_TaskHandler audio);
