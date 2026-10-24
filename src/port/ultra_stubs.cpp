// PORT: stand-ins for the libultra functions and data the game calls that libultraship doesn't provide.
// Added in A2 task T7 so the game links; A4 replaces its groups task by task (threads and the scheduler: M1). Each
// stub prints its name the first time it's called, so the first run of A4 shows which ones are reached.
// Grouped by the stage that replaces them. The audio heap is already real (simple enough to write properly).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "typedefs.h"
#include "engine/Controller.h"
#include "port/os_internal.h"
#include "port/ucode.h"
#include "port/port_log.h"

#define PORT_STUB()                                  \
    do {                                             \
        static bool reported = false;                \
        if (!reported) {                             \
            reported = true;                         \
            Port_Log("stub called: %s", __func__);   \
        }                                            \
    } while (0)

// ---- the console (A4) ----
s32 osTvType = OS_TV_NTSC;              // the US game; the PC port always takes the NTSC paths
OSViMode osViModeTable[OS_VI_FPAL_HPF2 + 1];   // video modes: unused on PC (the window replaces them; A5)

// Real on PC (A4 M2): the game is told it has 8 MB, as with the Expansion Pak (the buffers and the heap are
// PC memory: MemoryCheck); there is nothing to start or unmap.
u32 osGetMemSize(void) { return 0x800000; }
void osInitialize(void) {}
void osUnmapTLBAll(void) {}
s32 osAfterPreNMI(void) {
    PORT_STUB();
    return 0;
}

// ---- threads: osCreateThread / osStartThread / osSetThreadPri are real now (src/port/threads.cpp, A4 M1).
// The crash screen asks which thread faulted: on PC no thread faults (CRASH stops the game itself).
OSThread* __osGetCurrFaultedThread(void) {
    PORT_STUB();
    return NULL;
}

// ---- the scheduler: real now (src/port/sched.cpp, A4 M1) ----

// ---- the RSP and microcode (A5: Fast3D draws; A6: audio) ----
void osSpTaskYield(void) { PORT_STUB(); }
// The game only takes these symbols' addresses to put in task headers; on PC no microcode runs.
u8 rspbootTextStart[1], rspbootTextEnd[1];
u8 gspF3DEX2_fifoTextStart[1], gspF3DEX2_fifoDataStart[1];
u8 aspMainTextStart[1], aspMainDataStart[1];

// ---- controllers: real (A4 M3) ----
// libultraship reads the pads (osContInit, osContGetReadData: its ControlDeck). Its model: port 1 always has a
// controller, with the keyboard, the mouse and any gamepad mapped to it (ControlDeck::Init sets only bit 0 of the
// controller bits); the other ports are empty unless a pad is assigned to them in its menu. The game reads one
// port (Controller::Init(..., 1, ...)). These answer the same way.
extern "C" uint8_t __osMaxControllers;   // libultraship's: how many pads osContGetReadData clears
s32 osContSetCh(u8 count) {
    // as in libultra: how many ports to read from now on
    __osMaxControllers = count > MAXCONTROLLERS ? MAXCONTROLLERS : count;
    return 0;
}
// The N64 sends a message to mq when the answer is ready; libultraship's reads don't (osContStartReadData) and
// the game's wait for it returns at once, so nothing is sent here either.
s32 osContStartQuery(OSMesgQueue* mq) { return 0; }
void osContGetQuery(OSContStatus* status) {
    for (int port = 0; port < MAXCONTROLLERS; port++) {
        status[port].type = CONT_TYPE_NORMAL;
        status[port].status = 0;   // nothing in the controller's slot (the Controller Pak file comes with M6)
        status[port].err_no = port == 0 ? 0 : CONT_NO_RESPONSE_ERROR;
    }
}
// No Transfer Pak (the game only asks, to tell a Rumble or Transfer Pak from a missing Controller Pak). The Rumble
// Pak: libultraship's osMotorInit (always there); the game never starts or stops rumble.
s32 osGbpakInit(OSMesgQueue* siMessegeQ, OSPfs* pfs, int channel) { return PFS_ERR_DEVICE; }

// ---- the Controller Pak (A4: saves to a .mpk file). Until then: "no pak plugged in". ----
s32 osPfsInitPak(OSMesgQueue* mq, OSPfs* pfs, int channel) {
    PORT_STUB();
    return PFS_ERR_NOPACK;
}
s32 osPfsIsPlug(OSMesgQueue* mq, u8* pattern) {
    PORT_STUB();
    *pattern = 0;
    return 0;
}
s32 osPfsRepairId(OSPfs* pfs) {
    PORT_STUB();
    return PFS_ERR_NOPACK;
}
s32 osPfsFreeBlocks(OSPfs* pfs, s32* bytesNotUsed) {
    PORT_STUB();
    *bytesNotUsed = 0;
    return PFS_ERR_NOPACK;
}
s32 osPfsFileState(OSPfs* pfs, s32 fileNo, OSPfsState* state) {
    PORT_STUB();
    return PFS_ERR_NOPACK;
}
s32 osPfsFindFile(OSPfs* pfs, u16 companyCode, u32 gameCode, u8* gameName, u8* extName, s32* fileNo) {
    PORT_STUB();
    return PFS_ERR_NOPACK;
}
s32 osPfsAllocateFile(OSPfs* pfs, u16 companyCode, u32 gameCode, u8* gameName, u8* extName, int length,
                      s32* fileNo) {
    PORT_STUB();
    return PFS_ERR_NOPACK;
}
s32 osPfsDeleteFile(OSPfs* pfs, u16 companyCode, u32 gameCode, u8* gameName, u8* extName) {
    PORT_STUB();
    return PFS_ERR_NOPACK;
}
s32 osPfsReadWriteFile(OSPfs* pfs, s32 fileNo, u8 flag, int offset, int size, u8* data) {
    PORT_STUB();
    return PFS_ERR_NOPACK;
}

// ---- audio (A6: a native 32-voice mixer replaces the synthesizer) ----
s32 osAiSetFrequency(u32 freq) {
    PORT_STUB();
    return (s32)freq;
}
void alHeapInit(ALHeap* heap, u8* base, s32 len) {
    heap->base = base;
    heap->cur = base;
    heap->len = len;
}
void* alHeapAlloc(ALHeap* heap, s32 count, s32 size) {
    // Like libultra: take the next 16-byte-aligned block from the heap; NULL when it's used up.
    s32 bytes = (count * size + 15) & ~15;
    if (heap->cur + bytes > heap->base + heap->len) return NULL;
    void* p = heap->cur;
    heap->cur += bytes;
    return p;
}
void alInit(ALGlobals* glob, ALSynConfig* config) { PORT_STUB(); }
void alClose(ALGlobals* glob) { PORT_STUB(); }
void alSynAddPlayer(ALSynth* synth, ALPlayer* player) { PORT_STUB(); }
void alSynRemovePlayer(ALSynth* synth, ALPlayer* player) { PORT_STUB(); }
s32 alSynAllocVoice(ALSynth* synth, ALVoice* voice, ALVoiceConfig* config) {
    PORT_STUB();
    return 0;   // no voice
}
void alSynStopVoice(ALSynth* synth, ALVoice* voice) { PORT_STUB(); }
void alSynStartVoiceParams(ALSynth* synth, ALVoice* voice, ALWaveTable* wave, f32 pitch, s16 vol, ALPan pan,
                           u8 fxMix, ALMicroTime t) {
    PORT_STUB();
}
void alSynSetPitch(ALSynth* synth, ALVoice* voice, f32 pitch) { PORT_STUB(); }
void alSynSetVol(ALSynth* synth, ALVoice* voice, s16 vol, ALMicroTime t) { PORT_STUB(); }
void alSynSetPan(ALSynth* synth, ALVoice* voice, ALPan pan) { PORT_STUB(); }
Acmd* alAudioFrame(Acmd* cmdList, s32* cmdLen, s16* outBuf, s32 outLen) {
    PORT_STUB();
    *cmdLen = 0;
    return cmdList;
}
