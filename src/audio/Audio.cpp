// =============================================================================
// Audio: the sound thread and its 32 voices
//
// Runs the game's own audio thread on top of libultra's synthesizer. Each
// video frame the scheduler wakes the thread, which builds an audio command
// list and sends it to the RSP. The game plays sounds through 32 "voices"
// (Voice_Aidyn): AddVoice reserves one, the Set* functions change it, and
// soundVoiceHandler (called by the synthesizer) passes the changes on.
// (The original file name was ./src/audio.cpp.)
//
// Used by: the app at boot (StartThread), and DCM (dcm.cpp), which plays the
// music and sound effects through these voices.
//
// ROM: 0x90270-0x91290 (Rev 1)
// =============================================================================
// BUILD: audio 90270

#include "globals.h"
#include "include_rom.h"
#include "audio/SFX.h"
#include "engine/heapN64.h"
#include "engine/crash.h"
#include "port/sched.h" // PORT: was <PR/sched.h>
#include "port/ucode.h" // PORT: was <PR/ucode.h>
#include "port/threads.h"   // PORT: the audio thread as a step (A4 M1)
#include "port/audio_out.h"   // PORT: where the samples go (A6 S3)

#define FILENAME "./src/audio.cpp"

// Clamp helpers in the shape the original used: MAX is written out twice, so
// the compiler tests "x > lo" again after the "> hi" test.
#define AUDIO_MAX(a, b) ((a) > (b) ? (a) : (b))
#define AUDIO_MIN(a, b) ((a) > (b) ? (b) : (a))
#define AUDIO_CLAMP(x, lo, hi) AUDIO_MIN(AUDIO_MAX(x, lo), hi)

// Start the audio thread.
void DCM::StartThread(OSSched *sched, u16 freq, u8 pri, u8 id) {
    gAudioManager.sched = sched;
    gAudioManager.frequency = freq;
    ALLOCS(gAudioManager.ThreadStack, 0x448, 177);
    osCreateThread(&gAudioManager.Thread, id, audioProc, NULL,
                   (u8 *)gAudioManager.ThreadStack + 0x448, pri);
    osStartThread(&gAudioManager.Thread);
}

// Stop making audio lists and shut the synthesizer down.
void DCM::ClosePlayer(void) {
    gAudioManager.AudioListBool = true;
    alSynRemovePlayer(&gAudioManager.ALSYNTH, &gAudioManager.ALPLAYER);
    alClose((ALGlobals *)&gAudioManager.ALSYNTH);
}

// Add another player (a sound client) to the synthesizer.
void DCM::AddPlayer(ALPlayer *player) {
    alSynAddPlayer(&gAudioManager.ALSYNTH, player);
}

// Reserve a voice and set it up to play a sample. If all voices are busy and
// "steal" is set, the oldest playing voice is taken over. Returns true when a
// voice was found; its index and id are written to oIndex and oID.
u32 DCM::AddVoice(u8 *oIndex, u32 *oID, Borg11Data *sample, u32 samplePos, u32 loopStart,
                  u32 loopEnd, s8 loops, u16 pitch, u8 vol, u8 pan, u8 steal) {
    u8 stolen = false;
    u8 index;
    u32 found;

    if (gAudioManager.VoicesUsed < PVoiceCount) {
        // take the next free voice
        found = true;
        index = gAudioManager.indecies[gAudioManager.VoicesUsed];
        gAudioManager.VoicesUsed++;
        gAudioManager.VoicesUsedTotal++;
    } else if (steal) {
        // take the voice with the smallest id (the one started first)
        u32 oldest = -1;
        s8 best = 0;
        for (u8 i = 0; i < PVoiceCount; i++) {
            if (gAudioManager.voicesAidyn[i].isActive == true) {
                if (gAudioManager.voicesAidyn[i].id < oldest) {
                    oldest = gAudioManager.voicesAidyn[i].id;
                    best = i;
                }
            }
        }
        index = best;
        stolen = true;
        found = true;
        gAudioManager.VoicesUsedTotal++;
    } else {
        index = 0;
        found = false;
    }
    if (found) {
        gAudioManager.voicesAidyn[index].instrumentData = sample;
        gAudioManager.voicesAidyn[index].sampleCount = samplePos;
        gAudioManager.voicesAidyn[index].loopStart = loopStart;
        gAudioManager.voicesAidyn[index].loopEnd = loopEnd;
        gAudioManager.voicesAidyn[index].loopCount = loops;
        gAudioManager.voicesAidyn[index].pitch = pitch;
        gAudioManager.voicesAidyn[index].vol = vol;
        gAudioManager.voicesAidyn[index].pan = pan;
        // a stolen voice must be stopped before it starts again
        // (written this way to match the original: the voice's address as offset + base,
        // and the stolen arm's value through an int, so the compiler keeps a real if/else)
        {
            u32 off = index * sizeof(Voice_Aidyn);
            Voice_Aidyn* v = (Voice_Aidyn*)(off + (uintptr_t)gAudioManager.voicesAidyn);   // PORT: uintptr_t (was a 32-bit cast of a pointer)
            if (!stolen) v->flag = VOICE_FLAG4;
            else {
                s32 flag = VOICE_FLAG4 | VOICE_STOP;
                v->flag = flag;
            }
        }
        gAudioManager.voicesAidyn[index].id = gAudioManager.VoicesUsedTotal;
        gAudioManager.voicesAidyn[index].isActive = true;
        gAudioManager.voicesAidyn[index].steal = steal;
        *oIndex = index;
        *oID = gAudioManager.voicesAidyn[index].id;
    }
    return found;
}

// Change a voice's pitch. Returns false if the voice is no longer the one with that id.
u32 DCM::SetVoicePitch(u8 voice, u32 id, u16 pitch) {
    u32 ok;
    if (gAudioManager.voicesAidyn[voice].isActive == true) {
        ok = false;
        if (gAudioManager.voicesAidyn[voice].id == id) {
            ok = true;
            gAudioManager.voicesAidyn[voice].pitch = pitch;
            gAudioManager.voicesAidyn[voice].flag |= VOICE_SETPITCH;
        }
    } else ok = false;
    return ok;
}

// Change a voice's volume. Returns false if the voice is no longer the one with that id.
u32 DCM::SetVoiceVol(u8 voice, u32 id, u8 vol) {
    u32 ok;
    if (gAudioManager.voicesAidyn[voice].isActive == true) {
        ok = false;
        if (gAudioManager.voicesAidyn[voice].id == id) {
            gAudioManager.voicesAidyn[voice].vol = vol;
            ok = true;
            gAudioManager.voicesAidyn[voice].flag |= VOICE_SETVOL;
        }
    } else ok = false;
    return ok;
}

// Change a voice's stereo pan. Returns false if the voice is no longer the one with that id.
u32 DCM::SetVoicePan(u8 voice, u32 id, u8 pan) {
    u32 ok;
    if (gAudioManager.voicesAidyn[voice].isActive == true) {
        ok = false;
        if (gAudioManager.voicesAidyn[voice].id == id) {
            gAudioManager.voicesAidyn[voice].pan = pan;
            ok = true;
            gAudioManager.voicesAidyn[voice].flag |= VOICE_SETPAN;
        }
    } else ok = false;
    return ok;
}

// Stop a voice and give it back to the free list.
u32 DCM::StopVoice(u8 voice, u32 id) {
    u32 ok;
    if (gAudioManager.voicesAidyn[voice].isActive == true) {
        ok = false;
        if (gAudioManager.voicesAidyn[voice].id == id) {
            gAudioManager.VoicesUsed--;
            gAudioManager.indecies[gAudioManager.VoicesUsed] = voice;
            gAudioManager.voicesAidyn[voice].flag = VOICE_STOP;
            ok = true;
            gAudioManager.voicesAidyn[voice].isActive = false;
        }
    } else ok = false;
    return ok;
}

// Is this voice playing?
u8 DCM::IsVoiceActive(u8 voice) {
    return gAudioManager.voicesAidyn[voice].isActive;
}

// The id of the sound this voice plays now.
u32 DCM::GetVoiceID(u8 voice) {
    return gAudioManager.voicesAidyn[voice].id;
}

// How far into its sample this voice is.
u32 DCM::GetSampleCount(u8 voice) {
    return gAudioManager.voicesAidyn[voice].sampleCount;
}

// The audio thread: on every retrace, build an audio list and run it on the RSP.
static bool audioProc_Step();   // PORT: one pass of audioProc's loop (include/port/threads.h)
// PORT: the loop's wait for the audio task, which is a separate step on PC: true from sending the task
// until its done message has come back.
static bool sAudioTaskInFlight = false;

// PORT: on PC this is the part before the loop; the loop is audioProc_Step, run by the scheduler (A4 M1).
void audioProc(void *arg) {
    sAudioTaskInFlight = false;
    ALLOCS(gAudioManager.OsMsgPtr0x74, sizeof(OSMesg) * 4, 449);
    osCreateMesgQueue(&gAudioManager.mesgQ, gAudioManager.OsMsgPtr0x74, 4);
    osCreateMesgQueue(&gAudioManager.mesgQ_2, &gAudioManager.OSmesg0x2e0, 1);
    gAudioManager.MesgQ_3 = osScGetCmdQ(gAudioManager.sched);
    AudioProcInit();
    gAudioManager.taskMsg = 2;
    osScAddClient(gAudioManager.sched, &gAudioManager.Client, &gAudioManager.mesgQ);
    Port_SetThreadStep(audioProc_Step);
}

// PORT: one pass of audioProc's loop: handle one message, or return false if there is none.
static bool audioProc_Step() {
    Acmd *listEnd;
    s16 *msg;
    OSMesg rawMsg;   // PORT: received here, then msg = its .ptr
    if (sAudioTaskInFlight) {
        // wait until the RSP has finished it
        if (osRecvMesg(&gAudioManager.mesgQ_2, &rawMsg, OS_MESG_NOBLOCK) == -1) return false;   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union); waiting
        msg = (s16 *)rawMsg.ptr;
        sAudioTaskInFlight = false;
        return true;
    }
    {   // (the loop's body, as it was)
        if (osRecvMesg(&gAudioManager.mesgQ, &rawMsg, OS_MESG_NOBLOCK) == -1) return false;   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union); waiting
        msg = (s16 *)rawMsg.ptr;
        if (*msg == OS_SC_RETRACE_MSG) {
            listEnd = NULL;
            if (!gAudioManager.AudioListBool) listEnd = CreateAudioList();
            if (listEnd && gAudioManager.ACMDList < listEnd) {
                AudioSetTask(listEnd);
                osSendMesg(gAudioManager.MesgQ_3, MesgPtr(&gAudioManager.Task), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
                sAudioTaskInFlight = true;   // PORT: the wait for it is the next step
            }
        }
    }
    return true;
}

// Set up the synthesizer, the 32 voices and the output buffers.
void AudioProcInit(void) {
    u8 *heapBase;
    u8 i;
    ALSynConfig synConf;
    STACK_PAD(synConf);
    ALVoiceConfig voiceConf;
    STACK_PAD(voiceConf);

    ALLOCS(heapBase, ALHeapSize, 502);
    bzero(heapBase, ALHeapSize);
    alHeapInit(&gAudioManager.ALHEAP, heapBase, ALHeapSize);

    synConf.maxPVoices = PVoiceCount;
    synConf.maxUpdates = 0x60;
    synConf.maxVVoices = 0;
    synConf.dmaproc = (void *)_amDmaNew;
    synConf.fxType = AL_FX_SMALLROOM;
    synConf.outputRate = osAiSetFrequency(gAudioManager.frequency);
    synConf.heap = &gAudioManager.ALHEAP;
    alInit((ALGlobals *)&gAudioManager.ALSYNTH, &synConf);
    gAudioManager.ALPLAYER.next = NULL;
    gAudioManager.ALPLAYER.handler = soundVoiceHandler;
    gAudioManager.ALPLAYER.clientData = NULL;
    alSynAddPlayer(&gAudioManager.ALSYNTH, &gAudioManager.ALPLAYER);

    voiceConf.priority = 10;
    voiceConf.fxBus = 0;
    voiceConf.unityPitch = 0;
    ALLOCS(gAudioManager.voicesAidyn, sizeof(Voice_Aidyn) * PVoiceCount, 527);
    ALLOCS(gAudioManager.indecies, PVoiceCount, 528);
    for (i = 0; i < PVoiceCount; i++) {
        alSynAllocVoice(&gAudioManager.ALSYNTH, &gAudioManager.voicesAidyn[i].voice, &voiceConf);
        gAudioManager.voicesAidyn[i].wavetable.waveInfo.rawWave.loop =
            (ALRawLoop *)alHeapAlloc(&gAudioManager.ALHEAP, 1, sizeof(ALRawLoop));
        gAudioManager.voicesAidyn[i].isActive = false;
        gAudioManager.voicesAidyn[i].flag = 0;
        gAudioManager.indecies[i] = i;
    }
    gAudioManager.VoicesUsed = 0;
    gAudioManager.VoicesUsedTotal = 0;

    // samples per video frame (60 Hz, or 50 Hz for PAL)
    if (osTvType == OS_TV_NTSC) gAudioManager.samplesPerFrame = gAudioManager.frequency / 60 + 1;
    else if (osTvType == OS_TV_MPAL) gAudioManager.samplesPerFrame = gAudioManager.frequency / 60 + 1;
    else if (osTvType == OS_TV_PAL) gAudioManager.samplesPerFrame = gAudioManager.frequency / 50 + 1;
    else CRASH("audio.cpp, AudioProcInit()", "Unknown osTvType");
    // round up to a multiple of 16
    if (gAudioManager.samplesPerFrame & 0xF)
        gAudioManager.samplesPerFrame = (gAudioManager.samplesPerFrame & 0xFFF0) + 0x10;
    // PORT: 16 fewer than a frame's samples (was samplesPerFrame). On the N64 a retrace came 59.83 times a second, so
    // a frame used about 737 samples and the minimum of 736 let the queue drain; at 60.00 a frame uses 735, and the
    // game could only ever make more than that. With 720 its own feedback loop balances (A6 S3).
    gAudioManager.audioLengthMin = gAudioManager.samplesPerFrame - 16;
    gAudioManager.bufferSize = gAudioManager.samplesPerFrame + 0x50;
    for (i = 0; i < 3; i++) {
        gAudioManager.buffer_pointers[i] =
            (s16 *)alHeapAlloc(&gAudioManager.ALHEAP, 1, gAudioManager.bufferSize << 2);
    }
    gAudioManager.audio_tally = 0;
    gAudioManager.buffer_choice = 0xFF;  // no buffer made yet
    gAudioManager.scaleBufferB = gAudioManager.scaleBufferA =
        (u8 *)alHeapAlloc(&gAudioManager.ALHEAP, 1, 0x5000);
    gAudioManager.ACMDList = (Acmd *)alHeapAlloc(&gAudioManager.ALHEAP, 1, sizeof(Acmd) * ACMDSize);
    gAudioManager.AudioListBool = false;
}

// The synthesizer asks for its sample loader here once.
void *_amDmaNew(void) {
    return (void *)dmaProc;
}

// Sample loader: samples are already in RAM, so only 8-bit samples need work:
// they are widened to 16 bits in the scale buffer.
u8 *dmaProc(u8 *src, s32 len, s32 type) {
    if (type == AL_RAW8_WAVE) {
        if (gAudioManager.scaleBufferB + len * 2 - gAudioManager.scaleBufferA >= 0x5000)
            CRASH("audio.cpp, dmaProc()", "Scale buffer overrun!");
        u8 *in = src;
        u8 *start = gAudioManager.scaleBufferB;
        u16 *out = (u16 *)start;
        s32 n = len;
        while (n--) {
            *out++ = *in++ << 8;
        }
        // the next free 8-byte aligned address (written as its own local: that gives the ROM's registers)
        u8 *next = (u8 *)(((uintptr_t)out & ~7) + 8);   // PORT: uintptr_t (was a 32-bit cast of a pointer)
        gAudioManager.scaleBufferB = next;
        return start;
    }
    return src;
}

// Called by the synthesizer each frame: notice voices that ended, and pass the
// changes made by AddVoice and the Set* functions on to the synthesizer.
ALMicroTime soundVoiceHandler(void *arg) {
    for (u8 i = 0; i < PVoiceCount; i++) {
        Voice_Aidyn *v = &gAudioManager.voicesAidyn[i];
        // (written this way to match the original: one vol and one pan for both the
        // restart block and the set-volume / set-pan blocks)
        u8 pan;
        u16 vol;
        if (v->isActive == true && !(v->flag & VOICE_FLAG4)) {
            PVoice_s *pv = v->voice.pvoice;
            u32 pos = pv->decoder.sample;
            v->sampleCount = pos;
            v->loopCount = pv->decoder.loop.count;
            // a sample that doesn't loop has ended
            if (v->loopCount == 0 && pos >= v->instrumentData->samples) {
                gAudioManager.VoicesUsed--;
                gAudioManager.indecies[gAudioManager.VoicesUsed] = i;
                v->sampleCount = v->instrumentData->samples;
                v->flag = VOICE_STOP;
                v->isActive = false;
            }
        }
        if (v->flag & VOICE_STOP) {
            alSynStopVoice(&gAudioManager.ALSYNTH, &v->voice);
            v->flag &= ~VOICE_STOP;
        }
        if (v->flag & VOICE_FLAG4) {
            // (re)start the voice with its sample
            v->voice.pvoice->decoder.sample = v->sampleCount;
            if (v->instrumentData->flag & BORG11_8bit) v->wavetable.type = AL_RAW8_WAVE;
            else v->wavetable.type = AL_RAW16_WAVE;
            v->wavetable.len = v->instrumentData->len;
            v->wavetable.waveInfo.rawWave.loop->start = v->loopStart;
            v->wavetable.waveInfo.rawWave.loop->end = v->loopEnd;
            v->wavetable.base = v->instrumentData->wav;
            v->wavetable.flags = 1;
            v->wavetable.waveInfo.rawWave.loop->count = v->loopCount;
            f32 rate = (f32)v->pitch / (f32)gAudioManager.ALSYNTH.outputRate;
            f32 pitch = AUDIO_CLAMP(rate, 0.0f, 2.0f);
            // the synthesizer's ranges: volume 0..0x7FFF, pan 0..0x7F
            vol = v->vol << 6;
            vol = AUDIO_CLAMP(vol, 0, 0x7FFF);
            pan = v->pan >> 1;
            pan = AUDIO_CLAMP(pan, 0, 0x7F);
            alSynStopVoice(&gAudioManager.ALSYNTH, &v->voice);
            alSynStartVoiceParams(&gAudioManager.ALSYNTH, &v->voice, &v->wavetable, pitch,
                                  vol, pan, 0, MTIME);
            v->flag &= ~VOICE_FLAG4;
        }
        if (v->flag & VOICE_SETPITCH) {
            f32 rate = (f32)v->pitch / (f32)gAudioManager.ALSYNTH.outputRate;
            f32 pitch = AUDIO_CLAMP(rate, 0.0f, 2.0f);
            alSynSetPitch(&gAudioManager.ALSYNTH, &v->voice, pitch);
            v->flag &= ~VOICE_SETPITCH;
        }
        if (v->flag & VOICE_SETVOL) {
            vol = v->vol << 6;
            vol = AUDIO_CLAMP(vol, 0, 0x7FFF);
            alSynSetVol(&gAudioManager.ALSYNTH, &v->voice, vol, MTIME);
            v->flag &= ~VOICE_SETVOL;
        }
        if (v->flag & VOICE_SETPAN) {
            pan = v->pan >> 1;
            pan = AUDIO_CLAMP(pan, 0, 0x7F);
            alSynSetPan(&gAudioManager.ALSYNTH, &v->voice, pan);
            v->flag &= ~VOICE_SETPAN;
        }
    }
    return MTIME;
}

// Hand the last finished buffer to the audio DAC and build the next audio
// list. Returns the end of the list.
Acmd *CreateAudioList(void) {
    if (gAudioManager.buffer_choice != 0xFF) {
        Port_AiSetNextBuffer(gAudioManager.buffer_pointers[gAudioManager.buffer_choice],   // PORT: was osAiSetNextBuffer
                          gAudioManager.audioLength << 2);
    }
    gAudioManager.scaleBufferB = gAudioManager.scaleBufferA;
    // make enough samples to fill up the DAC's queue again
    u16 queued = Port_AiGetLength() >> 2;  // samples still waiting in the DAC   (PORT: was osAiGetLength)
    gAudioManager.audioLength = (gAudioManager.samplesPerFrame - queued + 0x50) & ~0xF;
    if (gAudioManager.audioLength < gAudioManager.audioLengthMin)
        gAudioManager.audioLength = gAudioManager.audioLengthMin;
    gAudioManager.AudiolistCount = 0;
    Acmd *listEnd = alAudioFrame(gAudioManager.ACMDList, &gAudioManager.AudiolistCount,
                                 gAudioManager.buffer_pointers[gAudioManager.audio_tally],
                                 gAudioManager.audioLength);
    if (gAudioManager.AudiolistCount >= ACMDSize)
        CRASH("audio.cpp, CreateAudioList()", "Audio list overrun!");
    // three output buffers, used in turn
    u8 tally = gAudioManager.audio_tally;
    gAudioManager.audio_tally++;
    gAudioManager.audio_tally %= 3;
    gAudioManager.buffer_choice = tally;
    return listEnd;
}

// Fill in the RSP task that runs the audio list.
void AudioSetTask(Acmd *listEnd) {
    gAudioManager.Task.list.t.type = M_AUDTASK;
    gAudioManager.Task.list.t.ucode_boot = (u64 *)rspbootTextStart;
    gAudioManager.Task.list.t.ucode_boot_size = (u8 *)rspbootTextEnd - (u8 *)rspbootTextStart;
    gAudioManager.Task.list.t.ucode = (u64 *)aspMainTextStart;
    gAudioManager.Task.list.t.ucode_data = (u64 *)aspMainDataStart;
    gAudioManager.Task.list.t.ucode_data_size = 0x800;
    gAudioManager.Task.msgQ = &gAudioManager.mesgQ_2;
    gAudioManager.Task.list.t.flags = 0;
    gAudioManager.Task.list.t.dram_stack = NULL;
    gAudioManager.Task.list.t.dram_stack_size = 0;
    gAudioManager.Task.list.t.output_buff = NULL;
    gAudioManager.Task.list.t.output_buff_size = NULL;
    gAudioManager.Task.list.t.yield_data_ptr = NULL;
    gAudioManager.Task.list.t.yield_data_size = 0;
    gAudioManager.Task.next = NULL;
    gAudioManager.Task.flags = OS_SC_NEEDS_RSP;
    gAudioManager.Task.msg = MesgPtr(&gAudioManager.taskMsg);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    gAudioManager.Task.list.t.data_ptr = (u64 *)gAudioManager.ACMDList;
    gAudioManager.Task.list.t.data_size = (u8 *)listEnd - (u8 *)gAudioManager.ACMDList;
}

// Samples made in the last frame.
u16 GetSamplesLastFrame(void) {
    return gAudioManager.audioLength;
}

// Commands in the last audio list.
s32 GetCommandsLastList(void) {
    return gAudioManager.AudiolistCount;
}

// How much of the scale buffer is in use.
void *GetScaleBufferUsed(void) {
    return (void *)(gAudioManager.scaleBufferB - gAudioManager.scaleBufferA);
}

// How many voices are free.
u8 GetFreeVoiceCount(void) {
    return PVoiceCount - gAudioManager.VoicesUsed;
}
