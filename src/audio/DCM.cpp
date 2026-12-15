// =============================================================================
// DCM: the music and sound effect player
//
// Plays "DCM" songs (Borg12 files). A song has several channels; each
// channel is a stream of small commands (wait, new note, pitch, volume, pan,
// ...) that DCM reads once per synthesizer frame and turns into calls on the
// audio voices (audio.cpp). Up to 32 songs can play at the same time; each
// one is found again with its index and id.
// (The original file name was ./src/dcm.cpp.)
//
// Used by: intro music, zone music, sound effects (SFX), DCMModule.
//
// ROM: 0x91290-0x91EA0 (Rev 1)
// =============================================================================
// BUILD: dcm 91290

#include "globals.h"
#include "audio/SFX.h"
#include "engine/heapN64.h"
#include "engine/mathN64.h"
#include "port/music_new.h"   // PORT: MUSIC NEW

#define FILENAME "./src/dcm.cpp"

// values of DCM_struct.active
#define DCM_FREE 0
#define DCM_PLAYING 2

// Set up the 32 song slots and add the DCM player to the synthesizer.
void DCM::Init() {
    gDCMManager.ALplayer.next = NULL;
    gDCMManager.ALplayer.handler = VoiceHandler;
    gDCMManager.ALplayer.clientData = NULL;
    ALLOCS(gDCMManager.DCMStructPointer, DCMMax * sizeof(DCM_struct), 166);
    N64memset(gDCMManager.DCMStructPointer, 0, DCMMax * sizeof(DCM_struct));
    ALLOCS(gDCMManager.pointer_B, DCMMax, 170);
    for (u8 i = 0; i < DCMMax; i++) {
        DCM_struct *song = gDCMManager.DCMStructPointer + i;
        ALLOCS(song->ptr0, DCMMax * sizeof(DCM_sub), 178);
        N64memset(song->ptr0, 0, DCMMax * sizeof(DCM_sub));
        song->active = DCM_FREE;
        gDCMManager.pointer_B[i] = i;
    }
    gDCMManager.index = 0;
    AddPlayer(&gDCMManager.ALplayer);
}

// Start playing a song in a free slot. "length" is how many frames it plays
// (negative: until removed), "loop" makes it start again at its loop point.
// Returns false if all slots are busy.
bool DCM::Add(u8 *oIndex, s32 *oID, Borg12Sub *song, u8 vol, u8 pan, u8 loop, s32 length,
              u8 steal) {
    bool ok;
    if (gDCMManager.index < DCMMax) {
        u8 index = gDCMManager.pointer_B[gDCMManager.index];
        gDCMManager.index++;
        gDCMManager.Tally++;
        DCM_struct *entry = gDCMManager.DCMStructPointer + index;
        entry->tickLength = 19;
        entry->tickTimer = 19;
        entry->length = length;
        entry->frames = 0;
        entry->byteIndex = 0;
        entry->vol = vol;
        entry->pan = pan;
        entry->loop = loop;
        entry->steal = steal;
        u32 count = song->channelCount;
        entry->borg12 = song;
        for (u8 i = 0; i < count; i++) {
            DCM_sub *chan = &entry->ptr0[i];
            chan->timer = 0;
        }
        entry->id = gDCMManager.Tally;
        entry->active = DCM_PLAYING;
        *oIndex = index;
        ok = true;
        *oID = entry->id;
        Port_MusicSongAdded(index, entry->id, song, loop);   // PORT: MUSIC NEW: an OGG instead? (port/music_new.h)
    } else {
        ok = false;
        *oIndex = 0;
        *oID = 0;
    }
    return ok;
}

// Change a song's volume.
bool DCM::Start(u8 index, u32 id, u8 vol) {
    DCM_struct *entry = gDCMManager.DCMStructPointer + index;
    if (entry->active == DCM_PLAYING) {
        if (entry->id == id) {
            entry->vol = vol;
            u32 count = entry->borg12->channelCount;
            for (u8 i = 0; i < count; i++) {
                DCM_sub *chan = &entry->ptr0[i];
                SetVoiceVol(chan->index, chan->id, (chan->vol * entry->vol) >> 4);
            }
            return true;
        }
        return false;
    }
    return false;
}

// Change a song's stereo position.
bool DCM::Pan(u8 index, u32 id, u8 pan) {
    DCM_struct *entry = gDCMManager.DCMStructPointer + index;
    if (entry->active == DCM_PLAYING) {
        if (entry->id == id) {
            // the further the song is to one side, the narrower its channels' spread
            s32 side = pan - 0x80;   // below 0: left of the middle
            s32 dist = side * 2;
            dist = dist < 0 ? -dist : dist;
            s16 width = 0xFF - dist;
            entry->pan = pan;
            u32 count = entry->borg12->channelCount;
            for (u8 i = 0; i < count; i++) {
                DCM_sub *chan = &entry->ptr0[i];
                u8 chanPan = chan->pan;
                s32 newPan = (chanPan * width) >> 8;
                // (written this way to match the original: side tested as an s16, so the
                // compiler keeps the early side value and a separate copy for the loop)
                if ((s16)side < 0) newPan = (s16)((pan + (width >> 1)) - newPan);
                else newPan = (s16)(newPan + (pan - (width >> 1)));
                SetVoicePan(chan->index, chan->id, newPan);
            }
            return true;
        }
        return false;
    }
    return false;
}

// Set how many more frames a song plays.
bool DCM::SetField8(u8 index, u32 id, s32 length) {
    DCM_struct *entry = gDCMManager.DCMStructPointer + index;
    if (entry->active == DCM_PLAYING && entry->id == id) {
        entry->length = length;
        entry->frames = 0;
        return true;
    }
    return false;
}

// How many frames a song has played (0 if the id doesn't fit).
u32 DCM::GetFrames(u8 index, u32 id) {
    DCM_struct *entry = gDCMManager.DCMStructPointer + index;
    u32 frames = 0;
    if (id == entry->id) frames = entry->frames;
    return frames;
}

// Is the song with this id still playing? (Returns its state.)
u8 DCM::search(u8 index, u32 id) {
    DCM_struct *entry = gDCMManager.DCMStructPointer + index;
    u8 state = 0;
    if (id == entry->id) state = entry->active;
    return state;
}

// Stop a song and free its slot.
bool DCM::Remove(u8 index, u32 id) {
    DCM_struct *entry = gDCMManager.DCMStructPointer + index;
    if (entry->active == DCM_PLAYING && entry->id == id) {
        gDCMManager.index--;
        gDCMManager.pointer_B[gDCMManager.index] = index;
        entry->active = DCM_FREE;
        u32 count = entry->borg12->channelCount;
        for (u8 i = 0; i < count; i++) {
            DCM_sub *chan = &entry->ptr0[i];
            StopVoice(chan->index, chan->id);
        }
        Port_MusicSongRemoved(index, id);   // PORT: MUSIC NEW: its OGG stops too
        return true;
    }
    return false;
}

// Stop all songs (their slots stay taken).
void DCM::StopAll() {
    for (u8 i = 0; i < DCMMax; i++) {
        DCM_struct *entry = gDCMManager.DCMStructPointer + i;
        if (entry->active == DCM_PLAYING) {
            entry->active = DCM_FREE;
            Port_MusicSongRemoved(i, entry->id);   // PORT: MUSIC NEW: its OGG stops too
            u32 count = entry->borg12->channelCount;
            for (u8 j = 0; j < count; j++) {
                DCM_sub *chan = &entry->ptr0[j];
                StopVoice(chan->index, chan->id);
            }
        }
    }
}

// A channel's pan inside the song's stereo position: the further the song is
// to one side, the narrower its channels' spread. (A macro, because the original
// works in VoiceHandler's own songPan, chanPan, width and pan variables: an
// inline function or separate locals give other registers.)
#define CHANNEL_PAN(entry, chan)                                    \
    {                                                               \
        songPan = (entry)->pan;                                     \
        s32 side = songPan - 0x80;                                  \
        s32 dist = side * 2;                                        \
        dist = dist < 0 ? -dist : dist;                             \
        width = 0xFF - dist;                                        \
        chanPan = (chan)->pan;                                      \
        pan = (chanPan * width) >> 8;                               \
        if (side < 0) pan = (s16)((songPan + (width >> 1)) - pan);  \
        else pan = (s16)(pan + (songPan - (width >> 1)));           \
    }

// Called by the synthesizer each frame: read each song's channel commands
// and pass them on to the voices.
ALMicroTime DCM::VoiceHandler(void *arg) {
    // pitch command: the top two bits pick an octave shift and a base
    // (a union, because the original table is copied as whole words)
    union {
        u16 step[4][2];
        u32 word[4];
    } octaves = {{{0, 0}, {0, 0x4000}, {0, 0xC000}, {1, 0xC000}}};
    STACK_PAD(octaves);
    // shared by the pan command and new voices (the pan math's variables too:
    // see CHANNEL_PAN)
    u8 vol;
    u8 songPan;
    s32 pan;
    u8 chanPan;
    s16 width;

    for (u8 i = 0; i < DCMMax; i++) {
        DCM_struct *entry = gDCMManager.DCMStructPointer + i;
        // (written this way to match the original: one channel pointer and one counter
        // for both channel loops)
        DCM_sub *chan;
        u8 j;
        if (entry->active != DCM_PLAYING) continue;
        if ((s32)entry->length >= 0 && (s32)entry->frames >= (s32)entry->length) {
            // played long enough
            Remove(i, entry->id);
        } else {
            if (entry->tickTimer >= entry->tickLength) {
                Borg12Sub *song = entry->borg12;
                u8 count = song->channelCount;
                for (j = 0; j < count; j++) {
                    chan = &entry->ptr0[j];
                    if (chan->timer) {
                        chan->timer--;
                        continue;
                    }
                    u8 cmd = GetByte(song->channelDat + entry->byteIndex);
                    entry->byteIndex++;
                    if (cmd & DCMCMD_Wait) {
                        chan->timer = (cmd & 0x7F) + 1;
                        continue;
                    }
                    u8 newVoice = cmd & DCMCMD_NewVoice;
                    if (cmd & DCMCMD_Pitch) {
                        // (written this way to match the original: value is set inside the expression)
                        u16 value;
                        chan->pitch = (value = GetShortLE(song->channelDat + entry->byteIndex)) & 0x3FFF;
                        entry->byteIndex += 2;
                        u16 *step = octaves.step[value >> 14];
                        chan->pitch = step[1] + (chan->pitch << (value >> 14));
                        if (!newVoice) SetVoicePitch(chan->index, chan->id, chan->pitch);
                    }
                    if (cmd & DCMCMD_Vol) {
                        chan->vol = GetByte(song->channelDat + entry->byteIndex);
                        entry->byteIndex++;
                        chan->vol = _sqrtf(chan->vol);
                        vol = (chan->vol * entry->vol) >> 4;
                        if (!newVoice) SetVoiceVol(chan->index, chan->id, vol);
                    }
                    if (cmd & DCMCMD_Pan) {
                        chan->pan = GetByte(song->channelDat + entry->byteIndex);
                        entry->byteIndex++;
                        CHANNEL_PAN(entry, chan);
                        if (!newVoice) SetVoicePan(chan->index, chan->id, pan);
                    }
                    if (cmd & DCMCMD_ChanIndex) {
                        chan->chanInd = GetByte(song->channelDat + entry->byteIndex);
                        entry->byteIndex++;
                    }
                    if (cmd & DCMCMD_SamplePos) {
                        chan->samplePos = GetByte(song->channelDat + entry->byteIndex);
                        entry->byteIndex++;
                        chan->samplePos <<= 8;
                    } else chan->samplePos = 0;
                    // (written this way to match the original: a separate bool, so the
                    // channel counter wins the better register)
                    bool isNew = newVoice != 0;
                    if (cmd & DCMCMD_Stop) {
                        u8 cmd2 = GetByte(song->channelDat + entry->byteIndex);
                        entry->byteIndex++;
                        if (cmd2 & 0x80) StopVoice(chan->index, chan->id);
                        if (cmd2 & 0x40) {
                            // tempo
                            entry->tickLength = GetByte(song->channelDat + entry->byteIndex);
                            entry->byteIndex++;
                            if (entry->tickLength) entry->tickLength = 125000 / (entry->tickLength * 50) - 1;
                        }
                        if (cmd2 & 0x20) entry->byteIndex++;
                    }
                    if (isNew == true) {
                        StopVoice(chan->index, chan->id);
                        vol = (chan->vol * entry->vol) >> 4;
                        dcmStruct2 *inst = &song->ptr0x18[chan->chanInd];
                        CHANNEL_PAN(entry, chan);
                        // PORT: MUSIC NEW: a song whose OGG plays instead starts none of its music notes (its
                        // sound effects still play); the rest of it runs as shipped (port/music_new.h)
                        if (!Port_MusicMutesNote(i, entry->id, chan->chanInd))
                            AddVoice(&chan->index, &chan->id, inst->instrumentDat, chan->samplePos,
                                     inst->sampleStart, inst->sampleEnd, inst->loops[3], chan->pitch,
                                     vol, pan, entry->steal);
                    }
                }
                if (entry->byteIndex < song->dataSize) {
                    entry->tickTimer = 0;
                } else if (entry->loop) {
                    // loop the song
                    entry->byteIndex = song->byteIndex;
                    for (j = 0; j < song->channelCount; j++) {
                        chan = &entry->ptr0[j];
                        StopVoice(chan->index, chan->id);
                        chan->timer = 0;
                    }
                    entry->tickTimer = 0;
                } else {
                    Remove(i, entry->id);
                    entry->tickTimer = 0;
                }
            } else {
                entry->tickTimer++;
            }
        }
        entry->frames++;
    }
    return MTIME;
}

// Read a byte from a song's data.
u8 DCM::GetByte(u8 *data) {
    return *data;
}

// Read a 16-bit little-endian value from a song's data.
s32 DCM::GetShortLE(u8 *data) {
    return data[0] | (data[1] << 8);
}

// Read a 32-bit little-endian value from a song's data.
u32 DCM::GetWordLE(u8 *data) {
    return data[0] | (data[1] << 8) | (data[2] << 16) | (data[3] << 24);
}
