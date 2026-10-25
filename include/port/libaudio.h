// PORT: the N64 audio library's interface as the game uses it (libultraship has none), served on PC by the native
// synthesizer (src/port/audio_synth.cpp, stage A6). Written from how the game uses it (src/audio/Audio.cpp,
// src/audio/DCM.cpp, include/audio/SFX.h) and from the ROM's own synthesizer (docs/PORT_PLAN.md, "The ROM's
// synthesizer"), not from Nintendo's or libreultra's headers: only the types, fields, constants and calls the game
// touches, plus what the synthesizer keeps in them.

#pragma once

#include "libultraship/libultra/abi.h"
#include "libultraship/libultra/types.h"

typedef s32 ALMicroTime; // microseconds (a player's handler returns when to call it next)
typedef u8 ALPan;        // 0 (left) .. 0x7F (right)

// Sample formats (ALWaveTable::type). AL_RAW8_WAVE is the game's own 8-bit PCM (the ROM's libultra was changed for
// it); include/audio/SFX.h has the same value. AL_ADPCM_WAVE is libultra's; the game has none (not supported).
#define AL_ADPCM_WAVE 0
#define AL_RAW16_WAVE 1
#define AL_RAW8_WAVE 2

// Effect types (ALSynConfig::fxType).
#define AL_FX_SMALLROOM 1

// A link in a doubly linked list.
typedef struct ALLink {
    struct ALLink* next;
    struct ALLink* prev;
} ALLink;

// Loop points of a raw sample, in samples; count: times to loop (0xFFFFFFFF: forever).
typedef struct ALRawLoop {
    u32 start;
    u32 end;
    u32 count;
} ALRawLoop;

// One sample.
typedef struct ALWaveTable {
    u8* base; // the samples (16-bit ones big-endian, as in the ROM)
    s32 len;  // in bytes
    u8 type;  // AL_RAW16_WAVE / AL_RAW8_WAVE
    u8 flags;
    union {
        struct {
            ALRawLoop* loop;
        } rawWave;
    } waveInfo;
} ALWaveTable;

// The synthesizer's record of a voice (libultra's PVoice). The game reads decoder.sample (how far into its sample
// the voice is) and decoder.loop.count, and writes decoder.sample before a start (src/audio/Audio.cpp,
// soundVoiceHandler); the synthesizer's loader works on these same fields. `synth` is the rest of its state.
// (On the N64 these sat at libultra's offsets; on PC only the names matter. Was in include/audio/SFX.h.)
struct PVoice_s {
    struct {
        ALRawLoop loop;
        struct ALWaveTable* table;
        s32 sample;
    } decoder;
    struct ALVoice* vvoice;
    void* synth;
};

// A voice the game allocated. pvoice is the synthesizer's record for it.
typedef struct ALVoice {
    struct PVoice_s* pvoice;
    s16 priority;
    s16 fxBus;
    s16 unityPitch;
} ALVoice;

typedef struct ALVoiceConfig {
    s16 priority;
    s16 fxBus;
    u8 unityPitch;
} ALVoiceConfig;

// A client of the synthesizer: handler is called with the player; it returns the time until the next call.
// samplesLeft: when the next call is due, in output samples (the synthesizer's).
typedef struct ALPlayer {
    struct ALPlayer* next;
    void* clientData;
    ALMicroTime (*handler)(void*);
    s32 samplesLeft;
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
    void* dmaproc; // the game sets it to (void*)_amDmaNew, which returns its sample loader (not used on PC)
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

// Make one frame of outLen samples into outBuf (interleaved left/right s16, host byte order) and the frame's command
// list; *cmdLen gets the number of commands. Returns the end of the list. On PC the samples are made here (the list
// holds one marker command, so the game still sends its audio task).
Acmd* alAudioFrame(Acmd* cmdList, s32* cmdLen, s16* outBuf, s32 outLen);

// ---- PORT: the native synthesizer's numbers (logs, the debug panel, check mode) ----
typedef struct Port_AudioStats {
    u32 frames;          // alAudioFrame calls that made samples
    u64 samples;         // output samples made
    u32 playerCalls;     // player handler calls
    u32 eventsDropped;   // changes lost because the update pool was empty (libultra drops them too)
    u32 badReads;        // sample reads outside a sample's data (read as 0; the N64 read whatever was there)
    u32 unsupported;     // starts with a sample type the game shouldn't have (ADPCM)
    u32 badSamples;      // reads of a sample lying outside the game's memory (read as silence)
    u32 clipped;         // output samples at full scale
    s32 voicesPlaying;   // voices whose envelope is playing, at the last frame's end
    s16 peakL, peakR;    // the last frame's peaks
} Port_AudioStats;
const Port_AudioStats* Port_AudioGetStats(void);
void Port_AudioResetStats(void);
// Whether samples must lie in the game's memory (on by default; check mode turns it off for its own samples).
void Port_AudioCheckSampleMemory(bool on);
