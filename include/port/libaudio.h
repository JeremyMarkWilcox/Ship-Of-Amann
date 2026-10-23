// PORT: minimal PC-port stand-in for the N64 audio library interface (libultraship has none).
// Written from how the game uses it (src/audio/Audio.cpp, src/audio/DCM.cpp, include/audio/SFX.h),
// not from Nintendo's or libreultra's headers: only the types, fields, constants and calls the
// game touches. It only has to let the game compile; the audio itself is replaced in stage A6.

#pragma once

#include "libultraship/libultra/abi.h"
#include "libultraship/libultra/types.h"

typedef s32 ALMicroTime; // microseconds (a player's handler returns when to call it next)
typedef u8 ALPan;        // 0 (left) .. 0x7F (right)

// Sample formats (ALWaveTable::type). AL_RAW8_WAVE is the game's own 8-bit PCM, widened to
// 16 bits by its sample loader (dmaProc); include/audio/SFX.h has the same value.
#define AL_RAW16_WAVE 1
#define AL_RAW8_WAVE 2

// Effect types (ALSynConfig::fxType).
#define AL_FX_SMALLROOM 1

// A link in a doubly linked list (start of the synthesizer's voice records, see PVoice_s).
typedef struct ALLink {
    struct ALLink* next;
    struct ALLink* prev;
} ALLink;

// Loop points of a raw sample, in samples; count: times to loop.
typedef struct ALRawLoop {
    u32 start;
    u32 end;
    u32 count;
} ALRawLoop;

// One sample.
typedef struct ALWaveTable {
    u8* base; // the samples
    s32 len;  // in bytes
    u8 type;  // AL_RAW16_WAVE / AL_RAW8_WAVE
    u8 flags;
    union {
        struct {
            ALRawLoop* loop;
        } rawWave;
    } waveInfo;
} ALWaveTable;

// A voice the game allocated. pvoice is the synthesizer's record for it (PVoice_s in
// include/audio/SFX.h: the game reads the sample position and loop count there).
typedef struct ALVoice {
    struct PVoice_s* pvoice;
} ALVoice;

typedef struct ALVoiceConfig {
    s16 priority;
    s16 fxBus;
    u8 unityPitch;
} ALVoiceConfig;

// A client of the synthesizer: handler is called back with clientData; it returns the time
// until the next call.
typedef struct ALPlayer {
    struct ALPlayer* next;
    void* clientData;
    ALMicroTime (*handler)(void*);
} ALPlayer;

// The memory the audio library allocates from (alHeapInit / alHeapAlloc).
typedef struct ALHeap {
    u8* base;
    u8* cur;
    s32 len;
} ALHeap;

typedef struct ALSynth {
    s32 outputRate; // output samples per second
} ALSynth;

// The audio library's global state; the game passes its ALSynth cast to this.
typedef struct ALGlobals {
    ALSynth drvr;
} ALGlobals;

typedef struct ALSynConfig {
    s32 maxVVoices;
    s32 maxPVoices;
    s32 maxUpdates;
    void* dmaproc; // the game sets it to (void*)_amDmaNew, which returns its sample loader
    ALHeap* heap;
    s32 outputRate;
    s32 fxType; // AL_FX_*
} ALSynConfig;

void alInit(ALGlobals* glob, ALSynConfig* config);
void alClose(ALGlobals* glob);
void alHeapInit(ALHeap* heap, u8* base, s32 len);
void* alHeapAlloc(ALHeap* heap, s32 count, s32 size);

void alSynAddPlayer(ALSynth* synth, ALPlayer* player);
void alSynRemovePlayer(ALSynth* synth, ALPlayer* player);
s32 alSynAllocVoice(ALSynth* synth, ALVoice* voice, ALVoiceConfig* config);
void alSynStopVoice(ALSynth* synth, ALVoice* voice);
void alSynStartVoiceParams(ALSynth* synth, ALVoice* voice, ALWaveTable* wave, f32 pitch, s16 vol, ALPan pan,
                           u8 fxMix, ALMicroTime t);
void alSynSetPitch(ALSynth* synth, ALVoice* voice, f32 pitch);
void alSynSetVol(ALSynth* synth, ALVoice* voice, s16 vol, ALMicroTime t);
void alSynSetPan(ALSynth* synth, ALVoice* voice, ALPan pan);

// Make the audio command list for one frame of outLen samples into outBuf; *cmdLen gets the
// number of commands. Returns the end of the list.
Acmd* alAudioFrame(Acmd* cmdList, s32* cmdLen, s16* outBuf, s32 outLen);
