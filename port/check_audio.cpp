// The check mode's audio section (stage A6).
//   S1: the synthesizer's two tables read from the ROM (port/audio_tables.h): their checksums, and the facts the
//       native synthesizer relies on (the pan table's ends; the resampler's rows sum to unity and mirror each other).
//   S2: the native synthesizer (src/port/audio_synth.cpp) on constructed samples, driven as the game drives it
//       (changes made inside a player's handler): player timing and order, pitch, levels and pan, click-free starts,
//       a one-shot's end, loop counts, the kept start position, 8-bit samples, stop, volume, saturation, the pool.
//   S3: the output's pacing (port/audio_out.h) with the game's own formula (Audio.cpp, CreateAudioList): by the
//       model clock, and by a fake output that plays 735 samples a retrace.
//   S4: the levels `expect audio` reads.

#include "check_audio.h"
#include "check_report.h"

#include "port/audio_tables.h"
#include "port/libaudio.h"
#include "port/audio_out.h"
#include "port/tools.h"   // (the turbo)
#include <algorithm>

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <vector>

using namespace CheckReport;

namespace {

void CheckAudioTables() {
    Section("A6 S1 synthesizer tables");
    bool loaded = Port_AudioLoadTables();
    Check(loaded, "the resampler and pan tables read from the ROM (their SHA-1s match)");
    if (!loaded) return;

    int16_t pan0 = Port_AudioPan(0), panMid = Port_AudioPan(64), panEnd = Port_AudioPan(127);
    Check(pan0 == 32767 && panEnd == 0, "pan table ends: eqpower[0] %d, eqpower[127] %d (fxMix 0 sends nothing)",
          pan0, panEnd);
    Check(panMid > 22000 && panMid < 24000, "pan table middle: eqpower[64] %d (about -3 dB)", panMid);

    int minSum = 1 << 30, maxSum = -(1 << 30);
    bool mirrored = true;
    for (int p = 0; p < 64; p++) {
        const int16_t* row = Port_AudioResampleRow(p);
        int sum = row[0] + row[1] + row[2] + row[3];
        if (sum < minSum) minSum = sum;
        if (sum > maxSum) maxSum = sum;
        const int16_t* back = Port_AudioResampleRow(63 - p);
        for (int k = 0; k < 4; k++)
            if (row[k] != back[3 - k]) mirrored = false;
    }
    Check(minSum >= 32768 - 32 && maxSum <= 32768 + 32, "resampler rows sum to unity: %d..%d (32768 = 1.0)", minSum,
          maxSum);
    Check(mirrored, "resampler phase p is phase 63-p reversed");
    const int16_t* row0 = Port_AudioResampleRow(0);
    int t0 = row0[0], t1 = row0[1];
    Check(t1 > 25000 && abs(t0) < 4000, "resampler phase 0 weights the second tap: %d, %d, ...", t0, t1);
}


// ---- S2: the synthesizer on constructed samples ----

ALGlobals gGlob;
std::function<void()> gNext;   // run once by the test player at its next call
int gCallsA = 0, gCallsB = 0;
std::vector<int> gOrder;

ALMicroTime TestPlayerA(void*) {
    gCallsA++;
    if (gOrder.size() < 4) gOrder.push_back(1);
    if (gNext) {
        auto f = gNext;
        gNext = nullptr;
        f();
    }
    return 1000;
}
ALMicroTime TestPlayerB(void*) {
    gCallsB++;
    if (gOrder.size() < 4) gOrder.push_back(2);
    return 1000;
}

ALPlayer gPlayerA, gPlayerB;
ALVoice gVoices[32];

void OpenSynth(int players) {
    ALSynConfig c = {};
    c.maxPVoices = 32;
    c.maxUpdates = 0x60;
    c.outputRate = 44100;
    c.fxType = AL_FX_SMALLROOM;
    alInit(&gGlob, &c);
    gCallsA = gCallsB = 0;
    gOrder.clear();
    gNext = nullptr;
    gPlayerA = ALPlayer{nullptr, nullptr, TestPlayerA, 0};
    gPlayerB = ALPlayer{nullptr, nullptr, TestPlayerB, 0};
    alSynAddPlayer(&gGlob.drvr, &gPlayerA);
    if (players > 1) alSynAddPlayer(&gGlob.drvr, &gPlayerB);
    ALVoiceConfig vc = {10, 0, 0};
    for (auto& v : gVoices) alSynAllocVoice(&gGlob.drvr, &v, &vc);
}

// Frames of 736 samples (the game's usual length), appended to out (interleaved left/right).
void Render(std::vector<s16>& out, int frames, int len = 736) {
    static Acmd list[4];
    std::vector<s16> buf((size_t)len * 2);
    for (int f = 0; f < frames; f++) {
        s32 n = 0;
        alAudioFrame(list, &n, buf.data(), len);
        out.insert(out.end(), buf.begin(), buf.end());
    }
}

// A sample's bytes: 16-bit big-endian (or 8-bit signed) from a function of the index.
struct TestWave {
    std::vector<u8> bytes;
    ALRawLoop loop = {};
    ALWaveTable table = {};
};
void MakeWave(TestWave& w, int count, bool eight, const std::function<double(int)>& f, u32 ls, u32 le, u32 lc) {
    w.bytes.clear();
    for (int i = 0; i < count; i++) {
        double v = f(i);
        if (eight) w.bytes.push_back((u8)(s8)lround(v / 256.0));
        else {
            s16 s16v = (s16)lround(v);
            w.bytes.push_back((u8)((u16)s16v >> 8));
            w.bytes.push_back((u8)s16v);
        }
    }
    w.loop = ALRawLoop{ls, le, lc};
    w.table.base = w.bytes.data();
    w.table.len = (s32)w.bytes.size();
    w.table.type = eight ? AL_RAW8_WAVE : AL_RAW16_WAVE;
    w.table.flags = 1;
    w.table.waveInfo.rawWave.loop = &w.loop;
}
double Sine1k(int i) {
    return 16384.0 * sin(2.0 * 3.14159265358979 * 1000.0 * i / 44100.0);
}

// Start voice 0 at the test player's next call (the game: stop, then start).
void StartAtNextCall(TestWave* w, f32 pitch, s16 vol, u8 pan, s32 startSample = 0) {
    gNext = [=]() {
        gVoices[0].pvoice->decoder.sample = startSample;
        alSynStopVoice(&gGlob.drvr, &gVoices[0]);
        alSynStartVoiceParams(&gGlob.drvr, &gVoices[0], &w->table, pitch, vol, pan, 0, 1000);
    };
}

int Peak(const std::vector<s16>& b, size_t from, size_t to, int ch) {
    int p = 0;
    for (size_t i = from; i < to && i * 2 + ch < b.size(); i++) p = std::max(p, abs((int)b[i * 2 + ch]));
    return p;
}
double Frequency(const std::vector<s16>& b, size_t from, size_t to, int ch) {
    int ups = 0;
    for (size_t i = from + 1; i < to; i++)
        if (b[(i - 1) * 2 + ch] < 0 && b[i * 2 + ch] >= 0) ups++;
    return ups * 44100.0 / (double)(to - from);
}
bool Near(double got, double want, double frac) {
    return fabs(got - want) <= fabs(want) * frac;
}

void CheckSynth() {
    Section("A6 S2 the synthesizer");
    Port_AudioCheckSampleMemory(false);   // the samples here are the check's own
    Port_AudioLoadTables();
    std::vector<s16> out;

    // player timing: a call every 44 samples (1000 us), times rounded down to 16; DCM's player (added second) first
    OpenSynth(2);
    Render(out, 60);
    int want = 0;
    for (int t = 0; t < 60 * 736; t += 44) want++;
    int callsA = gCallsA, callsB = gCallsB;
    int o0 = gOrder.size() > 1 ? gOrder[0] : 0, o1 = gOrder.size() > 1 ? gOrder[1] : 0;
    Check(callsA == want && callsB == want, "player calls over 44160 samples: %d and %d (expected %d each)", callsA,
          callsB, want);
    Check(o0 == 2 && o1 == 1, "the player added last is called first at the same time (order %d, %d)", o0, o1);

    // a 1 kHz tone: frequency and level (vol 0x3FC0 squared, centre pan)
    TestWave tone;
    MakeWave(tone, 441, false, Sine1k, 0, 441, 0xFFFFFFFFu);
    OpenSynth(1);
    StartAtNextCall(&tone, 1.0f, 0x3FC0, 64);
    out.clear();
    Render(out, 60);
    double f1 = Frequency(out, 22050, 44100, 0);
    int volume = (0x3FC0 * 0x3FC0) >> 15;
    int gainL = (((volume * Port_AudioPan(64)) >> 15) * 32767 + 0x4000) >> 15;
    int gainR = (((volume * Port_AudioPan(63)) >> 15) * 32767 + 0x4000) >> 15;
    int wantL = (16384 * gainL) >> 15, wantR = (16384 * gainR) >> 15;
    int pL = Peak(out, 22050, 44100, 0), pR = Peak(out, 22050, 44100, 1);
    Check(Near(f1, 1000.0, 0.003), "a 1 kHz tone at pitch 1.0 comes out at %.1f Hz", f1);
    Check(Near(pL, wantL, 0.02) && Near(pR, wantR, 0.02), "its level: left %d, right %d (computed %d, %d)", pL, pR,
          wantL, wantR);
    int first = Peak(out, 0, 8, 0), later = Peak(out, 64, 128, 0);
    Check(first < 60 && later > wantL * 9 / 10, "click-free start: first 8 samples peak %d, samples 64-128 peak %d",
          first, later);

    // pitch 0.5: 500 Hz
    OpenSynth(1);
    StartAtNextCall(&tone, 0.5f, 0x3FC0, 64);
    out.clear();
    Render(out, 60);
    double f2 = Frequency(out, 22050, 44100, 0);
    Check(Near(f2, 500.0, 0.003), "the same tone at pitch 0.5 comes out at %.1f Hz", f2);

    // hard left: the right channel silent
    OpenSynth(1);
    StartAtNextCall(&tone, 1.0f, 0x3FC0, 0);
    out.clear();
    Render(out, 20);
    int hl = Peak(out, 4000, 14000, 0), hr = Peak(out, 4000, 14000, 1);
    int wantHL = (16384 * (((volume * 32767) >> 15) * 32767 + 0x4000 >> 15)) >> 15;
    Check(hr == 0 && Near(hl, wantHL, 0.02), "pan 0: left %d (computed %d), right %d", hl, wantHL, hr);

    // 8-bit samples: the same level
    TestWave tone8;
    MakeWave(tone8, 441, true, Sine1k, 0, 441, 0xFFFFFFFFu);
    OpenSynth(1);
    StartAtNextCall(&tone8, 1.0f, 0x3FC0, 64);
    out.clear();
    Render(out, 60);
    int p8 = Peak(out, 22050, 44100, 0);
    double f8 = Frequency(out, 22050, 44100, 0);
    Check(Near(p8, wantL, 0.02) && Near(f8, 1000.0, 0.003), "an 8-bit tone: %.1f Hz, left %d", f8, p8);

    // a one-shot: its position stops past the end, silence after it
    TestWave shot;
    MakeWave(shot, 1000, false, Sine1k, 0, 1000, 0);
    OpenSynth(1);
    StartAtNextCall(&shot, 1.0f, 0x3FC0, 64);
    out.clear();
    Render(out, 3);
    s32 pos3 = gVoices[0].pvoice->decoder.sample;
    Render(out, 1);
    s32 pos4 = gVoices[0].pvoice->decoder.sample;
    int after = Peak(out, 1010, out.size() / 2, 0), during = Peak(out, 100, 990, 0);
    Check(pos3 >= 1000 && pos3 <= 1160 && pos4 == pos3, "a 1000-sample one-shot: position %d, then %d (stops)", pos3,
          pos4);
    Check(during > 0 && after == 0, "it plays (peak %d), then silence (peak after sample 1010: %d)", during, after);

    // a loop played twice: 2000 to the loop's end, the loop twice more, then on to the end (3000): 5000 in all
    TestWave looped;
    MakeWave(looped, 3000, false, [](int i) { return 8000.0 + 4000.0 * sin(i * 0.05); }, 1000, 2000, 2);
    OpenSynth(1);
    StartAtNextCall(&looped, 1.0f, 0x3FC0, 64);
    out.clear();
    Render(out, 9);
    u32 count = gVoices[0].pvoice->decoder.loop.count;
    int before = Peak(out, 4900, 4990, 0), past = Peak(out, 5010, out.size() / 2, 0);
    Check(count == 0 && before > 0 && past == 0, "loop count 2: ends at 5000 samples (peak before %d, after %d), count %u",
          before, past, count);

    // the start position the game wrote is kept (DCM's sample-position command)
    TestWave ramp;
    MakeWave(ramp, 5000, false, [](int i) { return (double)(i % 1000) * 8.0; }, 0, 5000, 0);
    OpenSynth(1);
    StartAtNextCall(&ramp, 1.0f, 0x3FC0, 64, 500);
    out.clear();
    Render(out, 1);
    s32 kept = gVoices[0].pvoice->decoder.sample;
    Check(kept == 500 + 736, "a start at sample 500: one frame later the position is %d (expected %d)", kept, 1236);

    // stop: silence, the position frozen
    OpenSynth(1);
    StartAtNextCall(&tone, 1.0f, 0x3FC0, 64);
    out.clear();
    Render(out, 2);
    gNext = []() { alSynStopVoice(&gGlob.drvr, &gVoices[0]); };
    Render(out, 1);
    s32 stopAt = gVoices[0].pvoice->decoder.sample;
    size_t mark = out.size() / 2;
    Render(out, 3);
    int afterStop = Peak(out, mark, out.size() / 2, 0);
    s32 stopLater = gVoices[0].pvoice->decoder.sample;
    Check(afterStop == 0 && stopLater == stopAt, "after a stop: silent (peak %d), position %d stays %d", afterStop,
          stopAt, stopLater);

    // volume to 0 (ramped): silent after the ramp
    OpenSynth(1);
    StartAtNextCall(&tone, 1.0f, 0x3FC0, 64);
    out.clear();
    Render(out, 2);
    gNext = []() { alSynSetVol(&gGlob.drvr, &gVoices[0], 0, 1000); };
    Render(out, 1);
    mark = out.size() / 2;
    Render(out, 2);
    int quiet = Peak(out, mark, out.size() / 2, 0);
    Check(quiet <= 1, "volume set to 0: peak afterwards %d", quiet);

    // saturation: 32 voices hard left clip at full scale without wrapping round
    OpenSynth(1);
    gNext = [&]() {
        for (auto& v : gVoices) {
            alSynStopVoice(&gGlob.drvr, &v);
            alSynStartVoiceParams(&gGlob.drvr, &v, &tone.table, 1.0f, 0x3FC0, 0, 0, 1000);
        }
    };
    out.clear();
    Render(out, 4);
    int sat = Peak(out, 1000, out.size() / 2, 0);
    bool sameSign = true;
    for (size_t i = 1000; i < out.size() / 2; i++) {
        s16 got = out[i * 2];
        int expect = (int)lround(Sine1k((int)((i - 3) % 441)));   // (the resampler's 3-sample lag)
        if (abs(expect) > 3000 && ((got < 0) != (expect < 0))) sameSign = false;
    }
    u32 clipped = Port_AudioGetStats()->clipped;
    Check(sat >= 32767 && sameSign && clipped > 0, "32 voices: peak %d, signs kept %s, %u clipped samples", sat,
          sameSign ? "yes" : "no", clipped);

    // the update pool (0x60): changes beyond it are dropped, as libultra drops them
    OpenSynth(1);
    gNext = []() {
        for (int i = 0; i < 100; i++) alSynSetPan(&gGlob.drvr, &gVoices[0], (ALPan)(i & 0x7F));
    };
    out.clear();
    Render(out, 1);
    u32 dropped = Port_AudioGetStats()->eventsDropped;
    gNext = []() { alSynSetPan(&gGlob.drvr, &gVoices[0], 64); };
    Render(out, 1);
    u32 dropped2 = Port_AudioGetStats()->eventsDropped;
    Check(dropped == 4 && dropped2 == 4, "100 changes at once: %u dropped (pool of 96), then none (%u)", dropped,
          dropped2);

    // a sample outside the game's memory (a stale pointer): silence, counted, no crash
    Port_AudioCheckSampleMemory(true);
    OpenSynth(1);
    StartAtNextCall(&tone, 1.0f, 0x3FC0, 64);   // the check's own sample is not in the game's memory
    out.clear();
    Render(out, 2);
    int guarded = Peak(out, 0, out.size() / 2, 0);
    u32 bad = Port_AudioGetStats()->badSamples;
    Check(guarded == 0 && bad > 0, "a sample outside the game's memory: silence (peak %d), %u reads refused", guarded,
          bad);
    alClose(&gGlob);
}


// ---- S3: pacing ----

int32_t gFakeHeld = 0;
bool gFakeGone = false;   // no sound device: it takes nothing and holds nothing
int gFakeCalls = 0;
int32_t FakeBuffered() {
    gFakeCalls++;
    return gFakeGone ? 0 : gFakeHeld;
}
void FakePlay(const uint8_t*, size_t len) {
    gFakeCalls++;
    if (!gFakeGone) gFakeHeld += (int32_t)(len / 4);
}

// The game's loop (CreateAudioList): hand over the last buffer, ask what's queued, make the next.
struct PaceResult {
    int minLen, maxLen;
    double avg;
    int32_t minHeld, maxHeld;
    int dry;   // times the device had less than a retrace's worth
};
// Each frame `perFrame` retraces (the turbo, a skipped conversation: more than one; 0: two frames' time for each, a slow
// PC). The device's clock runs a little fast (a sample in 3 retraces), as real ones do.
PaceResult Pace(bool output, int retraces, int perFrame = 1) {
    static int16_t buf[816 * 2];
    PaceResult r = {1 << 30, 0, 0, 1 << 30, -1, 0};
    long long sum = 0;
    int counted = 0;
    int length = -1;
    for (int i = 0; i < retraces; i++) {
        if (output && (perFrame <= 1 || i % perFrame == 0)) {   // the device plays a retrace's worth
            int32_t use = (perFrame == 0 ? 2 : 1) * 735 + (i % 3 == 0);
            if (gFakeHeld < use) r.dry++;
            gFakeHeld = gFakeHeld < use ? 0 : gFakeHeld - use;
        }
        Port_AudioOutRetrace();
        if (length > 0) Port_AiSetNextBuffer(buf, (size_t)length * 4);
        int queued = (int)(uint16_t)(Port_AiGetLength() >> 2);
        int next = (736 - queued + 0x50) & ~0xF;
        if (next < 720) next = 720;
        length = next;
        if (i >= retraces / 4) {
            if (length < r.minLen) r.minLen = length;
            if (length > r.maxLen) r.maxLen = length;
            sum += length;
            counted++;
            if (output) {
                if (gFakeHeld < r.minHeld) r.minHeld = gFakeHeld;
                if (gFakeHeld > r.maxHeld) r.maxHeld = gFakeHeld;
            }
        }
    }
    r.avg = counted ? (double)sum / counted : 0;
    return r;
}

void CheckPacing() {
    Section("A6 S3 pacing");
    Port_AudioOutSetSink(nullptr);
    uint32_t under0 = Port_AudioOutGetStats()->underruns;
    PaceResult clock = Pace(false, 2400);
    Check(clock.avg > 734.5 && clock.avg < 735.5 && clock.minLen >= 720 && clock.maxLen <= 752,
          "by the model clock: buffers %d-%d samples, %.2f on average (a retrace uses 735)", clock.minLen,
          clock.maxLen, clock.avg);

    static const Port_AudioSink fake = {FakeBuffered, FakePlay};
    gFakeHeld = 0;
    Port_AudioOutSetSink(&fake);
    Port_AudioOutSetTarget(kAudioOutTarget);
    PaceResult dev = Pace(true, 2400);
    uint32_t under = Port_AudioOutGetStats()->underruns - under0;
    Check(dev.avg > 734.5 && dev.avg < 735.5 && dev.minHeld > kAudioOutTarget - 800 &&
              dev.maxHeld < kAudioOutTarget + 900 && under == 0,
          "by an output: buffers %.2f on average, the output holds %d-%d frames (target %d), %u underruns", dev.avg,
          dev.minHeld, dev.maxHeld, kAudioOutTarget, under);
    // an output holding far more than its target (a hitch, a burst): the game is never told more than one buffer
    gFakeHeld = 9000;
    uint32_t told = Port_AiGetLength() / 4;
    Check(told == (uint32_t)kAudioOutMaxQueued, "an output holding 9000 frames: the game is told %u (at most %d, or "
          "its next length wraps)", told, kAudioOutMaxQueued);
    gFakeHeld = kAudioOutTarget;

    // a conversation skipped (8 retraces a frame, the samples dropped) for 4 seconds: the output, run dry, is still there
    // (it was given up on for good here: the sound crackled or ran late until the game was closed)
    Pace(true, 240);
    Port_ToolsSetTurbo(8);
    PaceResult skip = Pace(true, 240 * 8, 8);
    Port_ToolsSetTurbo(1);
    Pace(true, 4);
    PaceResult after = Pace(true, 7200);
    Check(skip.dry > 200 && after.dry == 0 && !Port_AudioOutGetStats()->fixedClock && after.minHeld > kAudioOutTarget - 800 &&
              after.maxHeld < kAudioOutTarget + 900,
          "after a skipped conversation: paced by the output, which ran dry %d times in 2 minutes and holds %d-%d frames",
          after.dry, after.minHeld, after.maxHeld);
    // half speed (a slow PC): the output is empty at each retrace, but it plays
    Pace(true, 600, 0);
    bool slow = !Port_AudioOutGetStats()->fixedClock;
    Pace(true, 240);
    Check(slow && !Port_AudioOutGetStats()->fixedClock, "a slow PC's 30 frames a second: the output isn't given up on");

    // the sound device gone for 5 seconds (a headset unplugged, with no other), then back
    gFakeGone = true;
    gFakeHeld = 0;
    Pace(false, 150);
    bool given = Port_AudioOutGetStats()->fixedClock;
    gFakeCalls = 0;
    PaceResult gone = Pace(false, 600);
    int calls = gFakeCalls;
    gFakeGone = false;
    Pace(true, 180);
    bool again = !Port_AudioOutGetStats()->fixedClock;
    PaceResult back = Pace(true, 7200);
    Check(given && gone.avg > 734.5 && gone.avg < 735.5 && calls <= 12 && again && back.dry == 0 &&
              back.minHeld > kAudioOutTarget - 800 && back.maxHeld < kAudioOutTarget + 900,
          "the sound device gone: paced by the clock (%.2f), asked %d times in 10 seconds; back: paced by it again within 3 "
          "seconds, dry %d times, %d-%d frames", gone.avg, calls, back.dry, back.minHeld, back.maxHeld);
    Port_AudioOutSetSink(nullptr);

    // the levels `expect audio` reads (A6 S4): 60 buffers of a square wave at +-1000, then 60 of silence
    static int16_t square[735 * 2], quiet[735 * 2];
    for (int i = 0; i < 735 * 2; i++) square[i] = (i / 2) % 50 < 25 ? 1000 : -1000;
    for (int i = 0; i < 60; i++) Port_AiSetNextBuffer(square, sizeof square);
    float rms = 0, peak = 0;
    bool have = Port_AudioLevels(60, &rms, &peak);
    Check(have && rms > -30.4f && rms < -30.2f && peak > -30.4f && peak < -30.2f,
          "levels of a +-1000 square: RMS %.2f, peak %.2f dBFS (expected -30.31)", rms, peak);
    for (int i = 0; i < 60; i++) Port_AiSetNextBuffer(quiet, sizeof quiet);
    have = Port_AudioLevels(60, &rms, &peak);
    Check(have && rms == -99.0f && peak == -99.0f, "and of silence: RMS %.0f, peak %.0f (-99: none)", rms, peak);
}

} // namespace

void CheckAudio() {
    CheckAudioTables();
    Guarded("the synthesizer", CheckSynth);
    CheckPacing();
}
