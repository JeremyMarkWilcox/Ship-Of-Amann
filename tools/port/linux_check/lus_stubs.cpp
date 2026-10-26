// Stand-ins for the few libultraship functions the check reaches on Linux (the Linux link has no
// libultraship). Each says so if it is ever called.

#include <cstdio>

#include <chrono>
#include "libultraship/libultra/message.h"
#include "libultraship/libultra/time.h"

// libultraship's message queues (src/libultraship/libultra/os_mesg.cpp), which the A4 checks use: the same
// behaviour (never blocks: a full queue refuses a send, an empty one a receive, both returning -1).
extern "C" {
void osCreateMesgQueue(OSMesgQueue* mq, OSMesg* msgBuf, int32_t count) {
    mq->validCount = 0;
    mq->first = 0;
    mq->msgCount = count;
    mq->msg = msgBuf;
}
int32_t osSendMesg(OSMesgQueue* mq, OSMesg msg, int32_t flag) {
    if (mq->validCount >= mq->msgCount) return -1;
    mq->msg[(mq->first + mq->validCount) % mq->msgCount] = msg;
    mq->validCount++;
    return 0;
}
int32_t osRecvMesg(OSMesgQueue* mq, OSMesg* msg, int32_t flag) {
    if (mq->validCount == 0) return -1;
    if (msg) *msg = mq->msg[mq->first];
    mq->first = (mq->first + 1) % mq->msgCount;
    mq->validCount--;
    return 0;
}
// The N64 clock (46.875 MHz), from the steady clock, as libultraship's.
uint64_t osGetTime() {
    using namespace std::chrono;
    return (uint64_t)(duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count() * 3 / 64);
}
}

// For the boot test (main.cpp --boot): libultraship's libultra calls the boot and the first frames reach, with
// the same results as libultraship's own where those don't need its window (one controller, no buttons pressed).
#include <cstdlib>
#include <cstring>
#include "libultraship/libultra/controller.h"
#include "libultraship/libultra/pfs.h"
#include "libultraship/libultra/pi.h"
#include "libultraship/libultra/vi.h"
extern "C" {
uint8_t __osMaxControllers = MAXCONTROLLERS;
void osSetEventMesg(OSEvent event, OSMesgQueue* mq, OSMesg msg) {}
void osCreatePiManager(OSPri pri, OSMesgQueue* cmdQ, OSMesg* cmdBuf, int32_t cmdMsgCnt) {}
void osCreateViManager(OSPri pri) {}
void osViSetMode(OSViMode* mode) {}
void osViSwapBuffer(void* frameBuffer) {}
void osViSetSpecialFeatures(uint32_t func) {}
void osViBlack(uint8_t active) {}
void osWritebackDCacheAll(void) {}
void osInvalDCache(void* p, int32_t len) {}
uintptr_t osVirtualToPhysical(void* addr) { return (uintptr_t)addr; }
int32_t osContInit(OSMesgQueue* mq, uint8_t* controllerBits, OSContStatus* status) {
    *controllerBits = 1;   // one controller in port 1
    status->status |= 1;
    return 0;
}
int32_t osContStartReadData(OSMesgQueue* mq) { return 0; }
// Buttons can be pressed for the boot test: PRESS="120:8000,300:1000" holds port 1's buttons 0x8000 (A) for 5 reads
// from read 120, then 0x1000 (Start) from read 300 (hex, the N64's button bits).
void osContGetReadData(OSContPad* pad) {
    static unsigned reads = 0;
    memset(pad, 0, sizeof(OSContPad) * MAXCONTROLLERS);
    const char* press = getenv("PRESS");
    for (const char* p = press; p && *p;) {
        unsigned at = strtoul(p, (char**)&p, 10);
        if (*p != ':') break;
        unsigned buttons = strtoul(p + 1, (char**)&p, 16);
        if (reads >= at && reads < at + 5) pad[0].button |= buttons;
        if (*p == ',') p++;
    }
    reads++;
}
int32_t osMotorInit(OSMesgQueue* q, OSPfs* pfs, int32_t channel) {
    pfs->channel = channel;
    return 0;
}
uint32_t osAiGetLength(void) { return 0; }
int32_t osAiSetNextBuffer(void* buff, size_t len) { return 0; }
}

// The pad's rebinding (stage I4, port/pad.h): the program side lives with libultraship (port/pad_bind.cpp); here
// nothing is ever bound and the bindings read as the defaults' names.
#include "port/pad.h"
int Port_PadBindListen(u16 bit) {
    return 0;
}
void Port_PadBindingText(u16 bit, char* out, int size) {
    snprintf(out, size, "(no pad on Linux)");
}
void Port_PadBindKeep(u16 bit) {
}
void Port_PadBindUndo(u16 bit) {
}
int Port_PadLayoutDefaultsStep(int step) {
    return step < 10;   // (ten frames, as a stand-in for the real steps)
}
