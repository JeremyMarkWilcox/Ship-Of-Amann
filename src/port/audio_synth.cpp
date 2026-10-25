// PORT (A6 S2): the native synthesizer. It does what the ROM's libultra synthesizer (the CPU side: players, events,
// the loader, the resampler's and envelope's set-up) and the RSP's audio microcode (the 4-tap resampler, the
// envelope mixer, the saturating mix) did, for the calls the game makes (include/port/libaudio.h). The behaviour is
// written up in docs/PORT_PLAN.md, stage A6, "The ROM's synthesizer"; the CPU-side numbers (_getRate, _getVol, the
// time conversions, the loader's loop and end rules) follow the ROM's code, the microcode side its documented
// behaviour. Its two tables come from the ROM (include/port/audio_tables.h).
//
// One synthesizer (as libultra): alInit sets it up, alAudioFrame makes each frame's samples straight into the
// game's output buffer. Its own records live here, not in the game's audio heap (on PC they are bigger).

#include "port/libaudio.h"
#include "port/audio_tables.h"
#include "port/port_log.h"
#include "port/game_heap.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace {

constexpr int kMaxOutSamples = 160;   // alSynNew: the frame is made in pieces of at most this many samples
constexpr int kMaxVoices = 64;
constexpr int kMaxUpdates = 512;
constexpr float kMaxRatio = 1.99996f; // the resampler's pitch cap

// Event kinds (libultra's AL_FILTER_* for the envelope mixer).
enum : s16 {
    EV_FREE_VOICE = 0,
    EV_SET_PITCH = 7,
    EV_SET_VOLUME = 11,
    EV_SET_PAN = 12,
    EV_START_VOICE_ALT = 13,
    EV_START_VOICE = 14,
    EV_STOP_VOICE = 15,
    EV_SET_FXAMT = 16,
};

struct Event {
    Event* next;
    s32 delta;      // when, in the synthesizer's samples
    s16 type;
    s16 unity;      // start: unity pitch
    f32 pitch;      // start, set pitch
    s32 vol;        // start, set volume (as libultra: s16 in a 32-bit slot)
    s32 pan;        // start, set pan
    s32 fxMix;      // start, set effect amount
    s32 samples;    // ramp length (start, set volume)
    ALWaveTable* wave;
};

struct Voice {
    PVoice_s pv;              // the record the game reads; the loader's loop, table and sample are in pv.decoder
    bool allocated = false;
    // loader
    u32 memin = 0;            // read position, in samples from the table's base
    // resampler (CPU side)
    f32 ratio = 1.0f;
    f32 frac = 0.0f;          // the input position's fraction carried between pulls
    bool unity = false;
    bool rsFirst = true;      // the next resample starts with cleared history
    // resampler (microcode side)
    s16 hist[4] = {};
    u16 accu = 0;
    // envelope mixer (CPU side)
    bool playing = false;     // libultra's motion: AL_PLAYING
    bool envFirst = true;     // the next mix starts its ramps again (A_INIT)
    s16 volume = 1, pan = 0, dryamt = 0, wetamt = 0;
    s16 cvolL = 1, cvolR = 1, ltgt = 0, rtgt = 0, lratm = 1, rratm = 1;
    u16 lratl = 0, rratl = 0;
    s32 delta = 0, segEnd = 0;
    Event* ctrlList = nullptr;
    Event* ctrlTail = nullptr;
    // envelope mixer (microcode side)
    s32 rampValue[2] = {}, rampTarget[2] = {}, expRate[2] = {}, expSeq[2] = {};
    s16 mixDry = 0, mixWet = 0;
};

struct Synth {
    bool open = false;
    s32 outputRate = 44100;
    ALPlayer* head = nullptr;
    s32 curSamples = 0;
    s32 paramSamples = 0;
    int maxPVoices = 0;
    Voice voices[kMaxVoices];
    Event events[kMaxUpdates];
    Event* freeEvents = nullptr;
    ALSynth* drvr = nullptr;
};

Synth sSyn;
Port_AudioStats sStats;
bool sCheckMemory = true;   // samples must lie in the game's memory (off for check mode's own samples)
int sBadLogged = 0;

// Is the sample inside the game's memory? On the N64 the RSP read samples by DMA, which used only the address's low
// 24 bits: a sample pointer left over from freed or reused memory read some other part of RAM (noise or silence),
// never crashed. On PC such a pointer can point anywhere, so a sample outside the game's arena is read as silence
// (counted, and the first few logged).
bool SampleInMemory(const ALWaveTable* t) {
    if (!sCheckMemory) return true;
    const u8* start = (const u8*)Port_GameHeapStart();
    size_t size = Port_GameHeapSize();
    if (!start || !size) return true;
    uintptr_t b = (uintptr_t)t->base, s0 = (uintptr_t)start;
    bool ok = b >= s0 && t->len >= 0 && b - s0 <= size && (size_t)t->len <= size - (b - s0);
    if (!ok) {
        sStats.badSamples++;
        if (sBadLogged < 8) {
            sBadLogged++;
            Port_Log("audio: a voice's sample is outside the game's memory (base %p, %d bytes, type %d); read as "
                     "silence", (const void*)t->base, (int)t->len, (int)t->type);
        }
    }
    return ok;
}

inline s16 Clamp16(s32 v) {
    return (s16)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
}

// ---- time (the ROM's _timeToSamplesNoRound / _timeToSamples: float maths, +0.5, truncated) ----
s32 TimeToSamplesNoRound(s32 us) {
    f32 f = (f32)us * (f32)sSyn.outputRate;
    return (s32)(f32)((f64)f / 1000000.0 + 0.5);
}
s32 TimeToSamples(s32 us) {
    return TimeToSamplesNoRound(us) & ~0xF;
}

// ---- events ----
Event* AllocEvent() {
    Event* e = sSyn.freeEvents;
    if (!e) {
        sStats.eventsDropped++;
        return nullptr;
    }
    sSyn.freeEvents = e->next;
    memset(e, 0, sizeof *e);
    return e;
}
void FreeEvent(Event* e) {
    e->next = sSyn.freeEvents;
    sSyn.freeEvents = e;
}
// AL_FILTER_ADD_UPDATE: to the end of the voice's list.
void AddUpdate(Voice* v, Event* e) {
    e->next = nullptr;
    if (v->ctrlTail) v->ctrlTail->next = e;
    else v->ctrlList = e;
    v->ctrlTail = e;
}
Voice* VoiceOf(ALVoice* voice) {
    if (!voice || !voice->pvoice) return nullptr;
    return (Voice*)voice->pvoice->synth;
}
Event* NewEvent(ALVoice* voice, s16 type, Voice** outVoice) {
    Voice* v = VoiceOf(voice);
    if (!v || !sSyn.open) return nullptr;
    Event* e = AllocEvent();
    if (!e) return nullptr;
    e->type = type;
    e->delta = sSyn.paramSamples;   // + the voice's offset, always 0 here
    *outVoice = v;
    return e;
}

// ---- the loader (raw 16-bit, and the game's raw 8-bit) ----
s16 ReadSample(const ALWaveTable* t, u32 index) {
    if (!t || !t->base) return 0;
    if (t->type == AL_RAW8_WAVE) {
        if (index >= (u32)t->len) {
            sStats.badReads++;
            return 0;
        }
        return (s16)((s8)t->base[index] * 256);
    }
    if ((u64)index * 2 + 1 >= (u64)(u32)t->len) {
        sStats.badReads++;
        return 0;
    }
    const u8* p = t->base + (size_t)index * 2;
    return (s16)((p[0] << 8) | p[1]);   // big-endian, as in the ROM
}
void Copy(Voice* v, s16* out, u32 from, s32 n) {
    const ALWaveTable* t = v->pv.decoder.table;
    if (!t || !SampleInMemory(t)) {
        memset(out, 0, sizeof(s16) * (size_t)(n > 0 ? n : 0));
        return;
    }
    for (s32 i = 0; i < n; i++) out[i] = ReadSample(t, from + (u32)i);
}

void LoaderSetWavetable(Voice* v, ALWaveTable* t) {
    auto& d = v->pv.decoder;
    d.table = t;
    if (!t) return;
    if (t->type == AL_ADPCM_WAVE) {
        sStats.unsupported++;
        d.sample = 0;
    }
    v->memin = (u32)d.sample;   // the ROM keeps the sample position (base + sample)
    ALRawLoop* l = t->waveInfo.rawWave.loop;
    if (l) {
        d.loop.start = l->start;
        d.loop.end = l->end;
        d.loop.count = l->count;
    } else {
        d.loop.start = d.loop.end = d.loop.count = 0;
    }
}
void LoaderReset(Voice* v) {
    auto& d = v->pv.decoder;
    if (!d.table) return;
    v->memin = 0;   // the table's base; decoder.sample is left as it is
    if (d.table->waveInfo.rawWave.loop) d.loop.count = d.table->waveInfo.rawWave.loop->count;
}

// Pull n samples into out (alRaw16Pull, and the ROM's 8-bit twin).
void LoaderPull(Voice* v, s16* out, s32 n) {
    auto& d = v->pv.decoder;
    const ALWaveTable* t = d.table;
    if (n <= 0) return;
    if (!t || t->type == AL_ADPCM_WAVE) {
        memset(out, 0, sizeof(s16) * (size_t)n);
        return;
    }
    if ((u32)d.sample + (u32)n > d.loop.end && d.loop.count != 0) {
        s32 nSam = (s32)(d.loop.end - (u32)d.sample);
        if (nSam > 0) Copy(v, out, v->memin, nSam);
        else nSam = 0;   // (past the loop's end already: the N64 wrote before its buffer; kept in range here)
        v->memin = d.loop.start;
        d.sample = (s32)d.loop.start;
        s32 op = 0;
        s32 left = n;
        while (left > nSam) {
            op += nSam;
            left -= nSam;
            if (d.loop.count != 0xFFFFFFFFu && d.loop.count != 0) d.loop.count--;
            u32 len = d.loop.end - d.loop.start;
            nSam = (u32)left < len ? left : (s32)len;
            if (nSam <= 0) {   // (an empty loop: the N64 spun here; give zeros)
                memset(out + op, 0, sizeof(s16) * (size_t)left);
                return;
            }
            Copy(v, out + op, v->memin, nSam);
        }
        d.sample += left;
        v->memin += (u32)left;
        return;
    }
    // to the end of the data, then zeros
    s32 bps = t->type == AL_RAW8_WAVE ? 1 : 2;
    s64 nbytes = (s64)n * bps;
    s64 overflow = (s64)v->memin * bps + nbytes - (s64)(u32)t->len;
    if (overflow < 0) overflow = 0;
    if (overflow > nbytes) overflow = nbytes;
    s32 real = (s32)((nbytes - overflow) / bps);
    if (overflow < nbytes) {
        Copy(v, out, v->memin, real);
        d.sample += n;
    }
    v->memin += (u32)n;
    if (real < n) memset(out + real, 0, sizeof(s16) * (size_t)(n - real));
}

// ---- the resampler ----
// The microcode's 4-tap interpolation over the voice's last 4 input samples and the new ones.
void Resample(Voice* v, s16* out, s32 n, const s16* in, s32 inCount, u16 pitch) {
    static std::vector<s16> s;
    s.resize((size_t)inCount + 8);
    if (v->rsFirst) {
        memset(v->hist, 0, sizeof v->hist);
        v->accu = 0;
    }
    memcpy(s.data(), v->hist, sizeof v->hist);
    memcpy(s.data() + 4, in, sizeof(s16) * (size_t)inCount);
    for (int k = 0; k < 4; k++) s[(size_t)inCount + 4 + k] = 0;
    u32 step = (u32)pitch << 1;   // 16.16
    u32 accu = v->accu;
    s32 ipos = 0;
    for (s32 k = 0; k < n; k++) {
        const s16* lut = Port_AudioResampleRow((int)((accu & 0xFC00) >> 10));
        s32 acc = 0;
        for (int i = 0; i < 4; i++) {
            s32 at = ipos + i;
            s32 sample = at < inCount + 8 ? s[(size_t)at] : 0;
            acc += sample * lut[i];
        }
        out[k] = Clamp16(acc >> 15);
        accu += step;
        ipos += (s32)(accu >> 16);
        accu &= 0xFFFF;
    }
    for (int i = 0; i < 4; i++) {
        s32 at = ipos + i;
        v->hist[i] = at < inCount + 8 ? s[(size_t)at] : 0;
    }
    v->accu = (u16)accu;
    v->rsFirst = false;
}

void ResamplerPull(Voice* v, s16* out, s32 n) {
    if (n <= 0) return;
    if (v->unity) {
        LoaderPull(v, out, n);
        return;
    }
    if ((f64)v->ratio > (f64)kMaxRatio) v->ratio = kMaxRatio;
    s32 q = (s32)(v->ratio * 32768.0f);
    v->ratio = (f32)q / 32768.0f;
    f32 fin = v->frac + v->ratio * (f32)n;
    s32 inCount = (s32)fin;
    v->frac = fin - (f32)inCount;
    static std::vector<s16> in;
    in.resize((size_t)(inCount > 0 ? inCount : 0) + 1);
    LoaderPull(v, in.data(), inCount);
    Resample(v, out, n, in.data(), inCount > 0 ? inCount : 0, (u16)(s32)(v->ratio * 32768.0f));
}

void ResamplerReset(Voice* v) {
    v->frac = 0.0f;
    v->rsFirst = true;
    v->unity = false;
    LoaderReset(v);
}

// ---- the envelope mixer: the ROM's _getRate and _getVol ----
const f64 kLog2Mant[8] = {-0.912537, -0.752072, -0.607683, -0.476438, -0.356144, -0.245112, -0.142019, -0.045804};

s16 GetRate(f64 vol, f64 tgt, s32 count, u16* ratel) {
    if (count == 0) {
        if (vol <= tgt) {
            *ratel = 0xFFFF;
            return 0x7FFF;
        }
        *ratel = 0;
        return 0;
    }
    f64 invn = 1.0 / (f64)count;
    if (tgt < 1.0) tgt = 1.0;
    if (vol <= 0.0) vol = 1.0;
    f64 a = tgt / vol;
    s32 iInvn = (s32)(invn * 1073741824.0);
    s32 ex = 0;
    f64 fs = a < 0 ? -a : a;
    while (fs >= 1.0) {
        fs *= 0.5;
        ex++;
    }
    while (fs < 0.5) {
        fs += fs;
        ex--;
    }
    f64 mant = a > 0 ? fs : -fs;
    s32 indx = (s32)(mant * 16.0);
    f64 eps = (kLog2Mant[(indx - 8) & 7] + (f64)ex) * 0.6931471805599453 / 1073741824.0 + 1.0;
    f64 r = 1.0;
    for (s32 i = iInvn; i != 0; i >>= 1) {
        if (i & 1) r *= eps;
        eps *= eps;
    }
    r *= r;
    r *= r;
    r *= r;   // the rate for 8 samples
    s16 s = (s16)(s32)r;
    *ratel = (u16)(s32)((r - (f64)(f32)s) * 65535.0);
    return s;
}

f32 GetVol(f32 ivol, s32 samples, s16 ratem, u16 ratel) {
    samples >>= 3;
    if (samples == 0) return ivol;
    f32 r = ((f32)(ratem << 16) + (f32)ratel) / 65536.0f;
    f32 a = 1.0f;
    for (int i = 0; i < 32; i++) {
        if (samples & 1) a *= r;
        samples >>= 1;
        if (samples == 0) break;
        r *= r;
    }
    return ivol * a;
}

// ---- the envelope mixer: the microcode's exponential ramps and mix ----
s16 RampStep(s32& value, s32& step, s32 target) {
    value += step;
    bool reached = step <= 0 ? value <= target : value >= target;
    if (reached) {
        value = target;
        step = 0;
    }
    return (s16)(value >> 16);
}
s32 SatMul32(s64 a, s64 b, int shift) {
    s64 r = (a * b) >> shift;
    return (s32)(r > INT32_MAX ? INT32_MAX : r < INT32_MIN ? INT32_MIN : r);
}

void EnvMix(Voice* v, const s16* in, s32 n, s16* dl, s16* dr, bool init) {
    if (init) {
        v->rampValue[0] = (s32)v->cvolL * 65536;
        v->rampValue[1] = (s32)v->cvolR * 65536;
        v->rampTarget[0] = (s32)v->ltgt * 65536;
        v->rampTarget[1] = (s32)v->rtgt * 65536;
        v->expRate[0] = (s32)(((u32)(u16)v->lratm << 16) | v->lratl);
        v->expRate[1] = (s32)(((u32)(u16)v->rratm << 16) | v->rratl);
        v->expSeq[0] = SatMul32(v->cvolL, v->expRate[0], 0);
        v->expSeq[1] = SatMul32(v->cvolR, v->expRate[1], 0);
        v->mixDry = v->dryamt;
        v->mixWet = v->wetamt;
    }
    s32 blocks = n >> 3;
    s32 p = 0;
    for (s32 b = 0; b < blocks; b++) {
        s32 step0 = (s32)(((s64)v->expSeq[0] - v->rampValue[0]) >> 3);
        s32 step1 = (s32)(((s64)v->expSeq[1] - v->rampValue[1]) >> 3);
        for (int x = 0; x < 8; x++, p++) {
            s32 lv = RampStep(v->rampValue[0], step0, v->rampTarget[0]);
            s32 rv = RampStep(v->rampValue[1], step1, v->rampTarget[1]);
            s32 gl = Clamp16((lv * v->mixDry + 0x4000) >> 15);
            s32 gr = Clamp16((rv * v->mixDry + 0x4000) >> 15);
            // (the effect bus gets l/r * mixWet: always 0 in this game, and no reverb is run)
            dl[p] = Clamp16(dl[p] + ((in[p] * gl) >> 15));
            dr[p] = Clamp16(dr[p] + ((in[p] * gr) >> 15));
        }
        v->expSeq[0] = SatMul32(v->expSeq[0], v->expRate[0], 16);
        v->expSeq[1] = SatMul32(v->expSeq[1], v->expRate[1], 16);
    }
}

// _pullSubFrame: n samples of this voice mixed in at pos.
void PullSubFrame(Voice* v, s32 pos, s32 n, s16* dl, s16* dr) {
    if (!v->playing || n == 0) return;
    static std::vector<s16> in;
    in.resize((size_t)n);
    ResamplerPull(v, in.data(), n);
    bool init = v->envFirst;
    if (init) {
        v->envFirst = false;
        v->ltgt = (s16)((v->volume * Port_AudioPan(v->pan)) >> 15);
        v->lratm = GetRate((f64)v->cvolL, (f64)v->ltgt, v->segEnd, &v->lratl);
        v->rtgt = (s16)((v->volume * Port_AudioPan(127 - v->pan)) >> 15);
        v->rratm = GetRate((f64)v->cvolR, (f64)v->rtgt, v->segEnd, &v->rratl);
    }
    EnvMix(v, in.data(), n, dl + pos, dr + pos, init);
    v->delta += n;
}

void EnvReset(Voice* v) {
    v->playing = false;
    v->envFirst = true;
    v->volume = 1;
    ResamplerReset(v);
}

// Where the current ramps stand (used before a new volume, pan or send).
void EnvUpdateCurrent(Voice* v) {
    if (v->delta >= v->segEnd) {
        v->ltgt = (s16)((v->volume * Port_AudioPan(v->pan)) >> 15);
        v->rtgt = (s16)((v->volume * Port_AudioPan(127 - v->pan)) >> 15);
        v->delta = v->segEnd;
        v->cvolL = v->ltgt;
        v->cvolR = v->rtgt;
    } else {
        v->cvolL = (s16)(s32)GetVol((f32)v->cvolL, v->delta, v->lratm, v->lratl);
        v->cvolR = (s16)(s32)GetVol((f32)v->cvolR, v->delta, v->rratm, v->rratl);
    }
    if (v->cvolL == 0) v->cvolL = 1;
    if (v->cvolR == 0) v->cvolR = 1;
}

// alEnvmixerPull: n samples from sampleOffset, mixed in at dl/dr, applying the voice's events as their times come.
void EnvPull(Voice* v, s32 n, s32 sampleOffset, s16* dl, s16* dr) {
    s32 pos = 0;
    while (v->ctrlList) {
        Event* e = v->ctrlList;
        s32 samples = e->delta - sampleOffset;
        if (samples > n) break;
        if (samples < 0) samples = 0;   // (never: events are never queued in the past)
        switch (e->type) {
        case EV_START_VOICE_ALT:
            // no pull before it: the game stops a voice (which pulls) before it starts it again
            if (e->unity) v->unity = true;
            LoaderSetWavetable(v, e->wave);
            v->playing = true;   // AL_FILTER_START
            v->envFirst = true;
            v->delta = 0;
            v->segEnd = e->samples;
            v->volume = (s16)((e->vol * e->vol) >> 15);
            v->pan = (s16)e->pan;
            v->dryamt = Port_AudioPan(e->fxMix);
            v->wetamt = Port_AudioPan(127 - e->fxMix);
            if (v->segEnd) {
                v->cvolL = 1;
                v->cvolR = 1;
            } else {
                v->cvolL = (s16)((v->volume * Port_AudioPan(v->pan)) >> 15);
                v->cvolR = (s16)((v->volume * Port_AudioPan(127 - v->pan)) >> 15);
            }
            v->ratio = e->pitch;   // AL_FILTER_SET_PITCH
            break;
        case EV_START_VOICE:
            if (e->unity) v->unity = true;
            LoaderSetWavetable(v, e->wave);
            v->playing = true;
            break;
        case EV_SET_VOLUME:
        case EV_SET_PAN:
        case EV_SET_FXAMT:
            PullSubFrame(v, pos, samples, dl, dr);
            EnvUpdateCurrent(v);
            if (e->type == EV_SET_PAN) v->pan = (s16)e->pan;
            else if (e->type == EV_SET_VOLUME) {
                v->delta = 0;
                v->volume = (s16)((e->vol * e->vol) >> 15);
                v->segEnd = e->samples;
            } else {
                v->dryamt = Port_AudioPan(e->fxMix);
                v->wetamt = Port_AudioPan(127 - e->fxMix);
            }
            v->envFirst = true;
            break;
        case EV_STOP_VOICE:
            PullSubFrame(v, pos, samples, dl, dr);
            EnvReset(v);
            break;
        case EV_FREE_VOICE:
            break;   // (the game never frees a voice)
        case EV_SET_PITCH:
        default:
            PullSubFrame(v, pos, samples, dl, dr);
            if (e->type == EV_SET_PITCH) v->ratio = e->pitch;
            break;
        }
        n -= samples;
        pos += samples;
        sampleOffset = e->delta;
        v->ctrlList = e->next;
        if (!v->ctrlList) v->ctrlTail = nullptr;
        FreeEvent(e);
    }
    PullSubFrame(v, pos, n, dl, dr);
    if (v->delta > v->segEnd) v->delta = v->segEnd;
}

// __nextSampleTime: the player due first (ties: the one nearer the list's head).
ALPlayer* NextPlayer(s32* when) {
    ALPlayer* best = nullptr;
    s32 delta = 0x7FFFFFFF;
    for (ALPlayer* p = sSyn.head; p; p = p->next) {
        if (p->samplesLeft - sSyn.curSamples < delta) {
            best = p;
            delta = p->samplesLeft - sSyn.curSamples;
        }
    }
    *when = best ? best->samplesLeft : 0;
    return best;
}

} // namespace

// ---- the calls ----

void alInit(ALGlobals* glob, ALSynConfig* config) {
    Port_AudioLoadTables();
    sSyn.open = true;
    sSyn.drvr = &glob->drvr;
    sSyn.outputRate = config->outputRate > 0 ? config->outputRate : 44100;
    glob->drvr.outputRate = sSyn.outputRate;
    sSyn.head = nullptr;
    sSyn.curSamples = 0;
    sSyn.paramSamples = 0;
    sSyn.maxPVoices = config->maxPVoices < kMaxVoices ? config->maxPVoices : kMaxVoices;
    for (int i = 0; i < kMaxVoices; i++) sSyn.voices[i] = Voice();
    int updates = config->maxUpdates < kMaxUpdates ? config->maxUpdates : kMaxUpdates;
    sSyn.freeEvents = nullptr;
    for (int i = updates - 1; i >= 0; i--) FreeEvent(&sSyn.events[i]);
    Port_AudioResetStats();
    Port_Log("audio: synthesizer open, %d Hz, %d voices, %d updates, tables %s", sSyn.outputRate, sSyn.maxPVoices,
             updates, Port_AudioTablesLoaded() ? "from the ROM" : "MISSING (silent)");
}

void alClose(ALGlobals* glob) {
    sSyn.open = false;
    sSyn.head = nullptr;
}

void alSynAddPlayer(ALSynth* synth, ALPlayer* player) {
    player->samplesLeft = sSyn.curSamples;
    player->next = sSyn.head;
    sSyn.head = player;
}

void alSynRemovePlayer(ALSynth* synth, ALPlayer* player) {
    for (ALPlayer** p = &sSyn.head; *p; p = &(*p)->next) {
        if (*p == player) {
            *p = player->next;
            player->next = nullptr;
            return;
        }
    }
}

s32 alSynAllocVoice(ALSynth* synth, ALVoice* voice, ALVoiceConfig* config) {
    voice->pvoice = nullptr;
    voice->priority = config->priority;
    voice->fxBus = config->fxBus;
    voice->unityPitch = config->unityPitch;
    for (int i = 0; i < sSyn.maxPVoices; i++) {
        Voice& v = sSyn.voices[i];
        if (v.allocated) continue;
        v = Voice();
        v.allocated = true;
        v.pv.vvoice = voice;
        v.pv.synth = &v;
        voice->pvoice = &v.pv;
        return 1;
    }
    return 0;
}

void alSynStopVoice(ALSynth* synth, ALVoice* voice) {
    Voice* v;
    Event* e = NewEvent(voice, EV_STOP_VOICE, &v);
    if (e) AddUpdate(v, e);
}

void alSynStartVoiceParams(ALSynth* synth, ALVoice* voice, ALWaveTable* wave, f32 pitch, s16 vol, ALPan pan,
                           u8 fxMix, ALMicroTime t) {
    Voice* v;
    Event* e = NewEvent(voice, EV_START_VOICE_ALT, &v);
    if (!e) return;
    e->unity = voice->unityPitch;
    e->pitch = pitch;
    e->vol = vol;
    e->pan = pan;
    e->fxMix = fxMix > 127 ? 127 : fxMix;
    e->samples = TimeToSamples(t);
    e->wave = wave;
    AddUpdate(v, e);
}

void alSynSetPitch(ALSynth* synth, ALVoice* voice, f32 pitch) {
    Voice* v;
    Event* e = NewEvent(voice, EV_SET_PITCH, &v);
    if (!e) return;
    e->pitch = pitch;
    AddUpdate(v, e);
}

void alSynSetVol(ALSynth* synth, ALVoice* voice, s16 vol, ALMicroTime t) {
    Voice* v;
    Event* e = NewEvent(voice, EV_SET_VOLUME, &v);
    if (!e) return;
    e->vol = vol;
    e->samples = TimeToSamples(t);
    AddUpdate(v, e);
}

void alSynSetPan(ALSynth* synth, ALVoice* voice, ALPan pan) {
    Voice* v;
    Event* e = NewEvent(voice, EV_SET_PAN, &v);
    if (!e) return;
    e->pan = pan;
    AddUpdate(v, e);
}

Acmd* alAudioFrame(Acmd* cmdList, s32* cmdLen, s16* outBuf, s32 outLen) {
    if (!sSyn.open || !sSyn.head) {
        *cmdLen = 0;
        return cmdList;
    }
    // every player due inside this frame first, in time order
    ALPlayer* client;
    s32 when;
    for (client = NextPlayer(&when), sSyn.paramSamples = when; sSyn.paramSamples - sSyn.curSamples < outLen;
         client = NextPlayer(&when), sSyn.paramSamples = when) {
        sSyn.paramSamples &= ~0xF;
        client->samplesLeft += TimeToSamplesNoRound(client->handler(client));
        sStats.playerCalls++;
    }
    sSyn.paramSamples &= ~0xF;

    // then the samples, in pieces
    s16 dl[kMaxOutSamples], dr[kMaxOutSamples];
    s16* out = outBuf;
    s32 left = outLen;
    s16 peakL = 0, peakR = 0;
    while (left > 0) {
        s32 n = left < kMaxOutSamples ? left : kMaxOutSamples;
        memset(dl, 0, sizeof dl);
        memset(dr, 0, sizeof dr);
        for (int i = 0; i < sSyn.maxPVoices; i++) {
            Voice& v = sSyn.voices[i];
            if (v.allocated) EnvPull(&v, n, sSyn.curSamples, dl, dr);
        }
        for (s32 k = 0; k < n; k++) {
            s16 l = dl[k], r = dr[k];
            *out++ = l;
            *out++ = r;
            s16 al = l < 0 ? (s16)(l == -32768 ? 32767 : -l) : l;
            s16 ar = r < 0 ? (s16)(r == -32768 ? 32767 : -r) : r;
            if (al > peakL) peakL = al;
            if (ar > peakR) peakR = ar;
            if (al >= 32767) sStats.clipped++;
            if (ar >= 32767) sStats.clipped++;
        }
        left -= n;
        sSyn.curSamples += n;
    }
    s32 playing = 0;
    for (int i = 0; i < sSyn.maxPVoices; i++)
        if (sSyn.voices[i].allocated && sSyn.voices[i].playing) playing++;
    sStats.frames++;
    sStats.samples += (u64)outLen;
    sStats.voicesPlaying = playing;
    sStats.peakL = peakL;
    sStats.peakR = peakR;

    // one marker command, so the game sends its audio task as on the N64
    cmdList[0].words.w0 = 0x50524F54;   // "PROT"
    cmdList[0].words.w1 = (u32)outLen;
    *cmdLen = 1;
    return cmdList + 1;
}

void Port_AudioCheckSampleMemory(bool on) {
    sCheckMemory = on;
}

const Port_AudioStats* Port_AudioGetStats(void) {
    return &sStats;
}

void Port_AudioResetStats(void) {
    memset(&sStats, 0, sizeof sStats);
}
