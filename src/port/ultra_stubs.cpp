// PORT: stand-ins for the libultra functions and data the game calls that libultraship doesn't provide.
// Added in A2 task T7 so the game links. Nothing here runs yet (main.cpp doesn't start the game); each
// stub prints its name the first time it's called, so the first run of A4 shows which ones are reached.
// Grouped by the stage that replaces them. The few that are already real (the scheduler's bookkeeping,
// the audio heap) are simple enough to write properly now.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "typedefs.h"
#include "engine/Controller.h"
#include "port/os_internal.h"
#include "port/ucode.h"

#define PORT_STUB()                                                   \
    do {                                                              \
        static bool reported = false;                                 \
        if (!reported) {                                              \
            reported = true;                                          \
            fprintf(stderr, "[gwernia] stub called: %s\n", __func__); \
        }                                                             \
    } while (0)

// ---- the console (A4) ----
s32 osTvType = OS_TV_NTSC;              // the US game; the PC port always takes the NTSC paths
OSViMode osViModeTable[OS_VI_FPAL_HPF2 + 1];   // video modes: unused on PC (the window replaces them; A5)

u32 osGetMemSize(void) {
    PORT_STUB();
    return 0x800000;   // 8 MB, as with the Expansion Pak (A4 decides how the memory layout maps to PC)
}
void osInitialize(void) { PORT_STUB(); }
void osUnmapTLBAll(void) { PORT_STUB(); }
s32 osAfterPreNMI(void) {
    PORT_STUB();
    return 0;
}

// ---- threads (A4: the single-threaded main loop replaces them) ----
void osCreateThread(OSThread* thread, OSId id, void (*entry)(void*), void* arg, void* sp, OSPri priority) {
    PORT_STUB();
}
void osStartThread(OSThread* thread) { PORT_STUB(); }
void osSetThreadPri(OSThread* thread, OSPri priority) { PORT_STUB(); }
OSThread* __osGetCurrFaultedThread(void) {
    PORT_STUB();
    return NULL;
}

// ---- the scheduler (A4). Its bookkeeping is real; nothing drives it yet. ----
void osCreateScheduler(OSSched* sc, void* stack, OSPri priority, u8 viMode, u8 numFields) {
    PORT_STUB();
    memset(sc, 0, sizeof(*sc));
    osCreateMesgQueue(&sc->cmdQ, sc->cmdMsgBuf, sizeof(sc->cmdMsgBuf) / sizeof(sc->cmdMsgBuf[0]));
    sc->stack = stack;
    sc->priority = priority;
    sc->viMode = viMode;
    sc->numFields = numFields;
}
void osScAddClient(OSSched* sc, OSScClient* client, OSMesgQueue* msgQ) {
    client->msgQ = msgQ;
    client->next = sc->clientList;
    sc->clientList = client;
}
OSMesgQueue* osScGetCmdQ(OSSched* sc) { return &sc->cmdQ; }

// ---- the RSP and microcode (A5: Fast3D draws; A6: audio) ----
void osSpTaskYield(void) { PORT_STUB(); }
// The game only takes these symbols' addresses to put in task headers; on PC no microcode runs.
u8 rspbootTextStart[1], rspbootTextEnd[1];
u8 gspF3DEX2_fifoTextStart[1], gspF3DEX2_fifoDataStart[1];
u8 aspMainTextStart[1], aspMainDataStart[1];

// ---- controllers (A4: libultraship's input) ----
s32 osContSetCh(u8 count) {
    PORT_STUB();
    return 0;
}
s32 osContStartQuery(OSMesgQueue* mq) {
    PORT_STUB();
    return 0;
}
void osContGetQuery(OSContStatus* status) {
    PORT_STUB();
    memset(status, 0, sizeof(*status) * MAXCONTROLLERS);
}
s32 osGbpakInit(OSMesgQueue* siMessegeQ, OSPfs* pfs, int channel) {
    PORT_STUB();
    return PFS_ERR_DEVICE;   // no Transfer Pak
}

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
