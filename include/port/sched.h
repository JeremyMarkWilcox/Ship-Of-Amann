// PORT: minimal PC-port stand-in for the N64 scheduler interface (libultraship has none).
// Written from how the game uses it, not from Nintendo's or libreultra's headers. It only has
// to let the game compile; the scheduler itself is replaced in stage A4.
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

// The scheduler. The game only passes pointers to it and embeds one (gBoot.sched); this
// holds what the calls below need until A4 writes the real one.
typedef struct OSSched {
    OSMesgQueue cmdQ; // tasks go here (osScGetCmdQ)
    OSMesg cmdMsgBuf[8];
    OSScClient* clientList;
    void* stack;
    OSPri priority;
    u8 viMode;
    u8 numFields;
} OSSched;

// stack: top of the scheduler thread's stack; viMode: OS_VI_*; numFields: retraces per frame.
void osCreateScheduler(OSSched* sc, void* stack, OSPri priority, u8 viMode, u8 numFields);
void osScAddClient(OSSched* sc, OSScClient* client, OSMesgQueue* msgQ);
OSMesgQueue* osScGetCmdQ(OSSched* sc);
