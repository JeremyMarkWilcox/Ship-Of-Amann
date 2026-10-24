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
