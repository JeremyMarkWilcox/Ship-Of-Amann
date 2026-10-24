// PORT: the libultra functions and data the game calls that libultraship doesn't provide (added in A2 task T7).
// After A4 the console, controller and Transfer Pak calls here are real, and threads, the scheduler and the
// Controller Pak have their own files (src/port/threads.cpp, sched.cpp, contpak.cpp). What is still a stub (each
// logs its name once, and the debug window lists it): the RSP (osSpTaskYield; A5), the reset path (osAfterPreNMI;
// no reset is sent on PC) and the audio library (al*, osAiSetFrequency; A6). The audio heap is real.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "typedefs.h"
#include "engine/Controller.h"
#include "port/os_internal.h"
#include "port/ucode.h"
#include "port/port_log.h"
#include "port/contpak.h"

#define PORT_STUB()                                  \
    do {                                             \
        static bool reported = false;                \
        if (!reported) {                             \
            reported = true;                         \
            Port_NoteStub(__func__);                 \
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
        status[port].status = port == 0 && Port_ContPakPresent() ? CONT_CARD_ON : 0;   // the pak file (M6)
        status[port].err_no = port == 0 ? 0 : CONT_NO_RESPONSE_ERROR;
    }
}
// No Transfer Pak (the game only asks, to tell a Rumble or Transfer Pak from a missing Controller Pak). The Rumble
// Pak: libultraship's osMotorInit (always there); the game never starts or stops rumble.
s32 osGbpakInit(OSMesgQueue* siMessegeQ, OSPfs* pfs, int channel) { return PFS_ERR_DEVICE; }

// ---- the Controller Pak: real (A4 M6), src/port/contpak.cpp ----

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
