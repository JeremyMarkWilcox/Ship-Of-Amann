// PORT (A6 S3): where the game's sound goes. See include/port/audio_out.h.

#include "port/audio_out.h"
#include "port/libaudio.h"
#include "port/port_log.h"
#include "port/tools.h"   // (stage T1)
#include "port/dialog_skip.h"   // (L9)
#include "port/volume.h"        // (MASTER)
#include "port/script.h"
#include "port/rom.h"
#include "port/music_new.h"   // MUSIC NEW

#include <cstdio>
#include <filesystem>
#include <vector>

#include <cmath>
#include <cstring>

namespace {
Port_AudioSink sSink;
bool sHaveSink = false;
int32_t sTarget = kAudioOutTarget;
Port_AudioOutStats sStats;

// the model DAC: the N64's audio interface plays its buffers in turn, a retrace using 44100 / 60 = 735 samples;
// osAiGetLength reports what is left of the buffer playing now (not the ones waiting behind it)
int32_t sModelFifo[8];
int sModelCount = 0;
uint32_t sModelOverflows = 0;
// a live output: started once it has held the target; how long it has held nothing
bool sStarted = false;
int sSilentRetraces = 0;
bool sDeadOutput = false;
uint32_t sRetrace = 0;

// over the summary window
int32_t sPeak = 0;
double sSumSq = 0;
uint64_t sCount = 0;
uint32_t sUnderrunsAtSummary = 0;
int32_t sMinLen = 0x7FFFFFFF, sMaxLen = 0;
int32_t sMinBuf = 0x7FFFFFFF, sMaxBuf = -1;

// the last buffers' levels (for `expect audio`)
constexpr int kLevelRing = 600;
struct BufferLevel {
    double sumSq;
    int32_t count;
    int32_t peak;
};
BufferLevel sLevels[kLevelRing];
int sLevelNext = 0;
uint32_t sLevelCount = 0;

// the dump
std::string sDumpFolder = "audio";
std::string sDumpName;
bool sDumping = false;
std::vector<int16_t> sDump;

bool FixedClock() {
    return !sHaveSink || sDeadOutput || Port_ScriptActive();
}

float Db(double v) {
    return v < 1.0 ? -99.0f : (float)(20.0 * std::log10(v / 32768.0));
}
} // namespace

void Port_AudioOutSetSink(const Port_AudioSink* sink) {
    sHaveSink = sink && sink->buffered && sink->play;
    if (sHaveSink) sSink = *sink;
    sStarted = false;
    sDeadOutput = false;
    sSilentRetraces = 0;
}

void Port_AudioOutSetTarget(int32_t frames) {
    sTarget = frames > 0 ? frames : kAudioOutTarget;
}

void Port_AudioOutRetrace() {
    sRetrace++;
    int32_t need = kAudioOutRate / 60;
    while (need > 0 && sModelCount > 0) {
        int32_t take = need < sModelFifo[0] ? need : sModelFifo[0];
        sModelFifo[0] -= take;
        need -= take;
        if (sModelFifo[0] == 0) {
            for (int i = 1; i < sModelCount; i++) sModelFifo[i - 1] = sModelFifo[i];
            sModelCount--;
        }
    }

    // a live output that never holds anything is not playing: pace by the clock instead (logged once)
    if (sHaveSink && !sDeadOutput && sStats.buffers > 60) {
        if (sSink.buffered() <= 0) sSilentRetraces++;
        else sSilentRetraces = 0;
        if (sSilentRetraces >= 120) {
            sDeadOutput = true;
            Port_Log("audio: the output holds nothing after %u buffers; pacing by the clock from now on",
                     sStats.buffers);
        }
    }

    if (sRetrace % 600 == 0) {
        sStats.peakDb = Db(sPeak);
        sStats.rmsDb = sCount ? Db(std::sqrt(sSumSq / (double)sCount)) : -99.0f;
        const Port_AudioStats* syn = Port_AudioGetStats();
        Port_Log("audio: retrace %u: peak %.1f dBFS, RMS %.1f dBFS; buffers %u (%d-%d samples), %s; output %d-%d "
                 "frames, underruns %u (+%u); voices playing %d, player calls %u, tasks %u (bad %u), clipped %u, "
                 "dropped changes %u, bad reads %u, samples outside memory %u",
                 sRetrace, sStats.peakDb, sStats.rmsDb, sStats.buffers, sMinLen == 0x7FFFFFFF ? 0 : sMinLen, sMaxLen,
                 FixedClock() ? "fixed clock" : "paced by the output", sMinBuf == 0x7FFFFFFF ? -1 : sMinBuf, sMaxBuf,
                 sStats.underruns, sStats.underruns - sUnderrunsAtSummary, syn->voicesPlaying, syn->playerCalls,
                 sStats.tasks, sStats.badTasks, syn->clipped, syn->eventsDropped, syn->badReads,
                 syn->badSamples);
        sPeak = 0;
        sSumSq = 0;
        sCount = 0;
        sUnderrunsAtSummary = sStats.underruns;
        sMinLen = 0x7FFFFFFF;
        sMaxLen = 0;
        sMinBuf = 0x7FFFFFFF;
        sMaxBuf = -1;
    }
}

int32_t Port_AiSetNextBuffer(void* buf, size_t len) {
    int32_t samples = (int32_t)(len / 4);
    Port_MusicMix((int16_t*)buf, samples);   // MUSIC NEW (port/music_new.h): the OGGs, before the levels and the dump
    sStats.buffers++;
    sStats.samples += (uint64_t)samples;
    sStats.lastLength = samples;
    if (samples < sMinLen) sMinLen = samples;
    if (samples > sMaxLen) sMaxLen = samples;
    const int16_t* s = (const int16_t*)buf;
    for (int32_t i = 0; i < samples * 2; i++) {
        int32_t v = s[i] < 0 ? -(int32_t)s[i] : s[i];
        if (v > sPeak) sPeak = v;
        sSumSq += (double)s[i] * s[i];
    }
    sCount += (uint64_t)samples * 2;
    {
        BufferLevel& lv = sLevels[sLevelNext];
        lv.sumSq = 0;
        lv.peak = 0;
        lv.count = samples * 2;
        for (int32_t i = 0; i < samples * 2; i++) {
            int32_t v = s[i] < 0 ? -(int32_t)s[i] : s[i];
            if (v > lv.peak) lv.peak = v;
            lv.sumSq += (double)s[i] * s[i];
        }
        sLevelNext = (sLevelNext + 1) % kLevelRing;
        sLevelCount++;
    }
    if (sDumping) sDump.insert(sDump.end(), s, s + samples * 2);

    if (sModelCount == 8) {   // (never in balance; the oldest is dropped)
        for (int i = 1; i < 8; i++) sModelFifo[i - 1] = sModelFifo[i];
        sModelCount--;
        sModelOverflows++;
    }
    sModelFifo[sModelCount++] = samples;
    if (sHaveSink && (Port_ToolsTurbo() > 1 || Port_DialogSkipRetraces() > 1)) {   // T1 turbo (port/tools.h), L9 skipping a conversation: the samples are dropped; the output runs dry
        sStats.buffered = sSink.buffered();
    } else if (sHaveSink) {
        int32_t before = sSink.buffered();
        if (sStarted && before <= 0) sStats.underruns++;
        if (before >= sTarget) sStarted = true;
        if (gAmannVolMaster < 0.999f) {   // MASTER (port/volume.h): after the levels and the dump, so they stay the game's
            static std::vector<int16_t> sScaled;
            sScaled.assign(s, s + samples * 2);
            for (int16_t& v : sScaled) v = (int16_t)(v * gAmannVolMaster);
            sSink.play((const uint8_t*)sScaled.data(), len);
        } else sSink.play((const uint8_t*)buf, len);
        sStats.buffered = sSink.buffered();
        if (sStats.buffered < sMinBuf) sMinBuf = sStats.buffered;
        if (sStats.buffered > sMaxBuf) sMaxBuf = sStats.buffered;
    } else {
        sStats.buffered = -1;
    }
    return 0;
}

uint32_t Port_AiGetLength() {
    int32_t q;
    sStats.fixedClock = FixedClock();
    if (sStats.fixedClock) q = sModelCount > 0 ? sModelFifo[0] : 0;
    else {
        q = sSink.buffered() - sTarget;
        if (q < 0) q = 0;
    }
    // Never more than one buffer (816 samples: samplesPerFrame + 0x50), as the N64's register, which counted only the
    // buffer playing now, never could: the game computes its next length as (736 - queued + 80) & ~0xF in 16 bits, and
    // a larger queue wraps that to about 65,000 samples, which its 816-sample buffers can't hold (A6 S3: it overwrote
    // the game's audio records when a real output held more than that over its target).
    if (q > kAudioOutMaxQueued) q = kAudioOutMaxQueued;
    sStats.queued = q;
    return (uint32_t)q * 4;
}

void Port_AudioTask(OSScTask* task) {
    sStats.tasks++;
    const Acmd* list = (const Acmd*)task->list.t.data_ptr;
    if (!list || task->list.t.data_size != sizeof(Acmd) || list[0].words.w0 != 0x50524F54) {
        if (sStats.badTasks++ == 0) Port_Log("audio: a task that isn't the synthesizer's (%u bytes)",
                                             (unsigned)task->list.t.data_size);
    }
}

const Port_AudioOutStats* Port_AudioOutGetStats() {
    return &sStats;
}

// ---- WAV dumps and levels (A6 S4) ----

void Port_AudioDumpSetFolder(const std::string& folder) {
    sDumpFolder = folder;
}

bool Port_AudioDumpActive() {
    return sDumping;
}

bool Port_AudioDumpStart(const std::string& name) {
    if (sDumping) Port_AudioDumpStop();
    sDumpName = name;
    sDump.clear();
    sDump.reserve((size_t)kAudioOutRate * 2 * 120);
    sDumping = true;
    Port_Log("audio dump %s: started (buffer %u)", name.c_str(), sStats.buffers);
    return true;
}

namespace {
void Le16(FILE* f, uint32_t v) {
    uint8_t b[2] = {(uint8_t)v, (uint8_t)(v >> 8)};
    fwrite(b, 1, 2, f);
}
void Le32(FILE* f, uint32_t v) {
    uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    fwrite(b, 1, 4, f);
}
} // namespace

void Port_AudioDumpStop() {
    if (!sDumping) return;
    sDumping = false;
    // the samples as little-endian bytes (the WAV's order, and what the SHA-1 is taken over)
    std::vector<uint8_t> bytes(sDump.size() * 2);
    int32_t peak = 0;
    double sumSq = 0;
    for (size_t i = 0; i < sDump.size(); i++) {
        uint16_t v = (uint16_t)sDump[i];
        bytes[2 * i] = (uint8_t)v;
        bytes[2 * i + 1] = (uint8_t)(v >> 8);
        int32_t a = sDump[i] < 0 ? -(int32_t)sDump[i] : sDump[i];
        if (a > peak) peak = a;
        sumSq += (double)sDump[i] * sDump[i];
    }
    std::error_code ec;
    std::filesystem::create_directories(sDumpFolder, ec);
    std::string path = (std::filesystem::path(sDumpFolder) / (sDumpName + ".wav")).string();
    FILE* f = fopen(path.c_str(), "wb");
    bool written = false;
    if (f) {
        uint32_t dataBytes = (uint32_t)bytes.size();
        fwrite("RIFF", 1, 4, f);
        Le32(f, 36 + dataBytes);
        fwrite("WAVEfmt ", 1, 8, f);
        Le32(f, 16);
        Le16(f, 1);                       // PCM
        Le16(f, 2);                       // stereo
        Le32(f, kAudioOutRate);
        Le32(f, kAudioOutRate * 4);
        Le16(f, 4);
        Le16(f, 16);
        fwrite("data", 1, 4, f);
        Le32(f, dataBytes);
        written = fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
        written = fclose(f) == 0 && written;
    }
    size_t frames = sDump.size() / 2;
    float rms = sDump.empty() ? -99.0f : Db(std::sqrt(sumSq / (double)sDump.size()));
    Port_Log("audio dump %s: %s, %zu samples (%.2f s), peak %.1f dBFS, RMS %.1f dBFS, SHA-1 %s", sDumpName.c_str(),
             written ? path.c_str() : "NOT WRITTEN", frames, (double)frames / kAudioOutRate, Db(peak), rms,
             Rom::Sha1Of(bytes.data(), bytes.size()).c_str());
    sDump.clear();
    sDump.shrink_to_fit();
}

bool Port_AudioLevels(int buffers, float* rmsDb, float* peakDb) {
    if (buffers <= 0 || buffers > kLevelRing || sLevelCount < (uint32_t)buffers) return false;
    double sumSq = 0;
    int64_t count = 0;
    int32_t peak = 0;
    for (int i = 1; i <= buffers; i++) {
        const BufferLevel& lv = sLevels[(sLevelNext - i + kLevelRing) % kLevelRing];
        sumSq += lv.sumSq;
        count += lv.count;
        if (lv.peak > peak) peak = lv.peak;
    }
    *rmsDb = count ? Db(std::sqrt(sumSq / (double)count)) : -99.0f;
    *peakDb = Db(peak);
    return true;
}
