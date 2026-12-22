// PORT (A6 S3): where the game's sound goes. The game hands each finished frame of samples to the audio DAC with
// osAiSetNextBuffer and asks how much is still queued with osAiGetLength (src/audio/Audio.cpp, CreateAudioList); on
// PC those two calls come here (libultraship's own are empty). The samples go to an output (libultraship's audio
// player on Windows, set by port/main.cpp; none in the Linux harness) and the queue the game is told about keeps
// its own feedback loop in balance:
//   - with an output: what the output has queued beyond a target latency;
//   - in a scripted run, or with no output (or one that has stopped answering, until it answers again: a headset
//     unplugged and plugged back in): a model of the N64's audio interface, which plays the buffers in turn (exactly
//     44100 / 60 samples a retrace) and reports what is left of the one playing now, so a script makes the same
//     samples on every machine.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include "port/sched.h"

// An output: frames it holds, and play (interleaved left/right s16, len in bytes).
struct Port_AudioSink {
    int32_t (*buffered)();
    void (*play)(const uint8_t* buf, size_t len);
};
void Port_AudioOutSetSink(const Port_AudioSink* sink);   // nullptr: none
void Port_AudioOutSetTarget(int32_t frames);            // the latency target (default kAudioOutTarget)
constexpr int32_t kAudioOutTarget = 1600;                // frames, about 36 ms at 44100 Hz
constexpr int32_t kAudioOutRate = 44100;
// The most the game is ever told is queued (samples): one of its buffers (Audio.cpp: samplesPerFrame + 0x50).
constexpr int32_t kAudioOutMaxQueued = 816;

// Once per retrace (Port_SchedRetrace, before the game's threads run): the model DAC uses a retrace of samples; a
// summary line in the log every 600 retraces.
void Port_AudioOutRetrace();

// The game's two calls (Audio.cpp). len and the result are in bytes (4 a sample: left and right).
int32_t Port_AiSetNextBuffer(void* buf, size_t len);
uint32_t Port_AiGetLength();

// The scheduler's handler for the game's audio task (Port_SchedSetHandlers): the samples were made by alAudioFrame
// already (src/port/audio_synth.cpp); this checks the task's list and counts it.
void Port_AudioTask(OSScTask* task);

// WAV dumps (A6 S4): everything handed to the DAC from Start to Stop, as a 16-bit stereo WAV in the dump folder
// (the exe's audio/, set by port/main.cpp; "audio" in the Linux harness). Stop writes it and logs its length, levels
// and the SHA-1 of its samples (the same on every machine for the same script: the fixed clock). A script starts one
// with `audio-dump <name>`; its end stops it.
void Port_AudioDumpSetFolder(const std::string& folder);
bool Port_AudioDumpStart(const std::string& name);
void Port_AudioDumpStop();
bool Port_AudioDumpActive();

// The sound of the last `buffers` buffers handed over (one a retrace): RMS and peak in dBFS (-99 for silence).
// False if fewer were handed over.
bool Port_AudioLevels(int buffers, float* rmsDb, float* peakDb);

struct Port_AudioOutStats {
    uint32_t buffers;      // buffers handed over
    uint64_t samples;      // samples handed over
    uint32_t tasks;        // audio tasks run
    uint32_t badTasks;     // audio tasks whose list wasn't the synthesizer's marker
    uint32_t underruns;    // times the output had run dry (after it had started)
    bool fixedClock;       // pacing by the model DAC
    int32_t queued;        // the last queue the game was told (samples)
    int32_t buffered;      // the output's last count (frames; -1: no output)
    int32_t lastLength;    // the last buffer's length (samples)
    float peakDb, rmsDb;   // over the last summary's 600 retraces (dBFS; -inf shown as -99)
};
const Port_AudioOutStats* Port_AudioOutGetStats();
