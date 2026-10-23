// Sound effects, voices and the audio manager.
// Code: src/audio/Sfx.cpp, src/audio/Audio.cpp, src/audio/DCM.cpp

#pragma once

#include "borg/n64Borg.h"
#include "engine/camera/Camera.h"

// Forward declarations: these types are used below before their definitions.
struct SoundStructA;

#ifndef AL_RAW8_WAVE
#define AL_RAW8_WAVE 2 //not in libreultra, 8-bit PCM sample type
#endif

struct SoundStructB {
    u16 index;
    s16 timer;
    u16 active;
    u16 pad6; // (padding)
    voxelObject voxel;
    SoundStructA *soundStruct;
};

struct SoundStructA {
    vec3f worldPos;
    int mapTally;
    s16 index;
    u8 zoneDatByte;
    u8 active;
    u16 timer;
    u16 flag;
    Borg12Header *borg12;
    voxelObject *voxel;
    audio_obj_dat *voxelDat;
};


//retail has 2 more sound obj entries.
#if DEBUGVER
#define SoundObjCount 80
#else
#define SoundObjCount 82
#endif

struct SFX_Struct {
    SoundStructA *pointerA; /* (SoundObjCount) entries */
    u16 shortArrayA[SoundObjCount];
    u16 pointerAIndex;
    SoundStructB *pointerB; /* 16 entries */
    u16 shortArrayB[16];
    u16 pointerBIndex;
    u16 active;
};

// libultra's private synthesizer voice (ultra/src/audio/synthInternals.h, PVoice), only the
// part the game reads: the sample loader's position and loop count.
struct PVoice_s {
    ALLink node;
    struct ALVoice_s *vvoice;
    void *channelKnob;
    struct {                    // ALLoadFilter decoder
        u8 filter[0x14];        // ALFilter
        void *state;
        void *lstate;
        ALRawLoop loop;
        ALWaveTable *table;
        s32 bookSize;
        void *dma;
        void *dmaState;
        s32 sample;
    } decoder;
};

struct Voice_Aidyn {
    ALVoice voice;
    ALWaveTable wavetable;
    Borg11Data *instrumentData;
    u32 id;
    u32 sampleCount;
    u32 loopStart;
    u32 loopEnd;
    u16 pitch;
    s8 loopCount; //signed in the ROM (lb)
    u8 isActive;
    u8 vol;
    u8 pan;
    u8 flag;
    u8 steal; // may take over a busy voice (DCM::AddVoice)
};

struct Audio_manager {
    ALPlayer ALPLAYER;
    ALHeap ALHEAP;
    ALSynth ALSYNTH;
    void *ThreadStack;
    OSMesg *OsMsgPtr0x74;
    OSSched *sched;
    Acmd *ACMDList;
    Voice_Aidyn *voicesAidyn;
    s16 *buffer_pointers[3];
    u8* scaleBufferA;
    u8* scaleBufferB;
    u8 *indecies;
    u32 pad9c; // (unused)
    OSThread Thread;
    OSScClient Client;
    OSScTask Task; // (with the debug fields startTime/totalTime, see typedefs.h)
    u16 taskMsg;
    u8 pad2c2[30]; // (unused)
    OSMesg OSmesg0x2e0;
    OSMesgQueue mesgQ;
    OSMesgQueue mesgQ_2;
    OSMesgQueue *MesgQ_3;
    s32 AudiolistCount;
    u32 VoicesUsedTotal;
    u16 frequency;
    u16 audioLength;
    u16 samplesPerFrame; // output samples per video frame, rounded up to 16
    u16 audioLengthMin;
    u16 bufferSize;
    u8 VoicesUsed;
    u8 audio_tally;
    u8 buffer_choice; //0xFF: none yet
    u8 AudioListBool;
};

typedef enum VoiceFlag {
    VOICE_STOP=2,
    VOICE_FLAG4=4, //play? loop?
    VOICE_SETPITCH=8,
    VOICE_SETVOL=0x10,
    VOICE_SETPAN=0x20
} VoiceFlag;

struct DCM_sub {
    u32 id;
    u32 samplePos; // where the next voice starts in its sample (a command byte << 8)
    u16 pitch;
    u8 index;
    u8 chanInd;
    u8 vol;
    u8 pan;
    u8 timer;
    u8 pad0f;
};

struct DCM_struct {
    DCM_sub *ptr0;
    Borg12Sub *borg12;
    u32 length; // frames to play; negative (as s32): until removed
    u32 frames; // frames played so far
    u32 byteIndex;
    u32 id;
    u8 active;
    u8 tickLength; // frames between two steps of the song (set by the tempo command)
    u8 tickTimer;  // frames since the last step
    u8 vol;
    u8 pan;
    u8 loop;  // start again at the end
    u8 steal; // its voices may take over busy ones (DCM::AddVoice)
    u8 pad1f;
};

struct DCMManager {
    ALPlayer ALplayer;
    DCM_struct *DCMStructPointer;
    u8 *pointer_B;
    u32 Tally;
    u8 index;
}; 

struct dcmStruct2 {
    Borg11Data *instrumentDat;
    u32 sampleStart; //same index for loop start(?)
    u32 sampleEnd;//same index for loop end(?)
    u8 loops[4]; // only [3] is used: the loop count for AddVoice (usually 0xFF)
};

#define ALHeapSize 0x12000 //size of ALHeap Base
#define PVoiceCount 0x20 //length of Voice_Aidyn array
#define ACMDSize 0x800 //count af Acmd's
#define MTIME 1000 //sound handler return result

void adjust_soundstruct_vec3(SoundStructA *bubble);
void set_SFX_ZoneDatByte(SFX_Struct *sfx, s16 dx, s16 dy);
void SoundStructA_get_borg12(SoundStructA *bubble);
void ClearAudioBubble(SoundStructA *bubble);

//redo following functions as SFX_Struct methods?

void init_sfx_struct(SFX_Struct *sfx);
void SoundStructA_remove(SFX_Struct *sfx, SoundStructA *bubble);
SoundStructA * soundStructA_set(SFX_Struct *sfx, voxelObject *vox, int mapTally, u8 zone);
SoundStructB * PlayAudioSound(SFX_Struct *sfx, u32 borg12, float pan, float vol, s16 timer, s16 delay);
void FreeAudioSound(SFX_Struct *sfx, SoundStructB *sound);
void clear_sfx_substruct_2(SFX_Struct *sfx, u16 keep);
void play_sfx_before_delete(SFX_Struct *sfx, SoundStructA *bubble);
SoundStructB * get_audio_substruct_2_by_index(SFX_Struct *sfx, u16 borg12);
void EndCarriedOverMusic(SFX_Struct *sfx);
void audio_ref_objs(SFX_Struct *sfx, Borg9Data *map, u32 mapTally, u8 zone);
void clear_sfx_entries(SFX_Struct *sfx, u16 keepCarried);
void sfx_struct_free(SFX_Struct *sfx);
void clear_sfx_on_map(SFX_Struct *sfx, s32 mapTally);
void renderAudioVoxel(SoundStructA *bubble);

float Sound_Volume_proximity(vec3f *pos, float range, Camera_struct *cam);
float GetPanFromCamera(vec3f *pos, float loudness, Camera_struct *cam);
void GetSoundVolumePan(vec3f *pos, float range, Camera_struct *cam, u8 *volOut, u8 *panOut);
void ProcessAudioBubbles(SFX_Struct *sfx, vec3f *pos, s16 delta);

#define DCMMax 0x20

#define DCMCMD_Wait 0x80
#define DCMCMD_Pitch 0x40
#define DCMCMD_Vol 0x20
#define DCMCMD_Pan 0x10
#define DCMCMD_ChanIndex 0x08
#define DCMCMD_SamplePos 0x04   // a byte follows: where to start in the sample (x256)
#define DCMCMD_NewVoice 0x02
#define DCMCMD_Stop 0x01

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct DCM {

    //dcm.cpp

    static void Init();
    static bool Add(u8 *oIndex, s32 *oID, Borg12Sub *song, u8 vol, u8 pan, u8 loop, s32 length, u8 steal);
    static bool Start(u8 index, u32 id, u8 vol);
    static bool Pan(u8 index, u32 id, u8 pan);
    static bool SetField8(u8 index, u32 id, s32 length);
    static u32 GetFrames(u8 index, u32 id); //how many frames a song has played
    static u8 search(u8 index, u32 id);
    static bool Remove(u8 index, u32 id);
    static void StopAll();
    static ALMicroTime VoiceHandler(void* arg);
    static u8 GetByte(u8 *data);
    static s32 GetShortLE(u8 *data); // s32: the caller masks the value to 16 bits itself
    static u32 GetWordLE(u8 *data);

    //audio.cpp

    static void StartThread(OSSched *sched,u16 freq,u8 pri,u8 id);
    static void ClosePlayer(void);
    static void AddPlayer(ALPlayer *x);
    static u32 AddVoice(u8 *oIndex,u32 *oID,Borg11Data *sample,u32 samplePos,u32 loopStart,u32 loopEnd,s8 loops,u16 pitch,u8 vol,u8 pan,u8 steal);
    static u32 SetVoicePitch(u8 voice,u32 id,u16 p);
    static u32 SetVoiceVol(u8 voice,u32 id,u8 vol);
    static u32 SetVoicePan(u8 voice,u32 id,u8 pan);
    static u32 StopVoice(u8 voice,u32 id);
    static u8 IsVoiceActive(u8 voice);
    static u32 GetVoiceID(u8 voice);
    static u32 GetSampleCount(u8 voice);
};

extern Audio_manager gAudioManager;
extern DCMManager gDCMManager;
void audioProc(void *arg);
void AudioProcInit(void);
void * _amDmaNew(void);
u8 * dmaProc(u8 *src,s32 len,s32 type);
ALMicroTime soundVoiceHandler(void* arg);
Acmd * CreateAudioList(void);
void AudioSetTask(Acmd *listEnd);
u16 GetSamplesLastFrame(void);
s32 GetCommandsLastList(void);
void* GetScaleBufferUsed(void);
u8 GetFreeVoiceCount(void);
