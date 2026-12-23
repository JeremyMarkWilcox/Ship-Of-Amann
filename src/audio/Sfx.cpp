// =============================================================================
// Sound objects: map sounds and one-shot sound effects
//
// Two pools: 82 "audio bubbles" (SoundStructA), one for each sound object of
// the loaded map chunks (water, wind, music zones) plus the one-shot effects,
// and 16 one-shot sound effects (SoundStructB) that each own a bubble with a
// made-up voxel object. Every frame ProcessAudioBubbles fades bubbles in and
// out by the camera's distance, pans them, and starts or stops their DCM song.
// (The original file name is not known; the pseudocode calls it audio2.cpp.)
//
// Used by: the zone engine (loading/freeing map chunks), PLAYSFX all over
// the game, the trek loop (ProcessAudioBubbles).
//
// ROM: 0x4E880-0x4FB10 (Rev 1)
// =============================================================================
// BUILD: sfx 4e880

#include "globals.h"
#include "audio/SFX.h"
#include "world/vobjects.h"
#include "port/volume.h"   // PORT: AMBIENCE
#include "engine/heapN64.h"
#include "engine/crash.h"
#include "borg/freeQueue.h"

#define FILENAME "./src/audio.cpp"

// A bubble's position on the whole loaded map (its voxel plus its map cell).
void adjust_soundstruct_vec3(SoundStructA *bubble) {
    vec2f cell;
    STACK_PAD(cell);
    Vec3Copy(&bubble->voxel->header.pos, &bubble->worldPos);
    MapCellOffset(bubble->zoneDatByte, &cell);
    bubble->worldPos.x += cell.x;
    bubble->worldPos.z += cell.y;
}

// The map moved by one chunk: update every bubble's map cell and position.
void set_SFX_ZoneDatByte(SFX_Struct *sfx, s16 dx, s16 dy) {
    for (s16 i = 0; i < SoundObjCount; i++) {
        SoundStructA *bubble = &sfx->pointerA[i];
        if (bubble->active) {
            bubble->zoneDatByte = get_zoneDatByte(dx, dy, bubble->zoneDatByte);
            adjust_soundstruct_vec3(bubble);
        }
    }
}

// Load a bubble's song if it isn't loaded yet.
void SoundStructA_get_borg12(SoundStructA *bubble) {
    if (!bubble->borg12) bubble->borg12 = loadBorg12(bubble->voxelDat->borg12Index);
}

// Stop and free a bubble's song.
void ClearAudioBubble(SoundStructA *bubble) {
    if (bubble->borg12) {
        DCM::Remove(bubble->voxelDat->dcmIndex, bubble->voxelDat->dcmId);
        FREEQ(bubble->borg12, Borg12);
        bubble->borg12 = NULL;
        bubble->voxelDat->dcmIndex = 0;
        bubble->voxelDat->dcmId = 0;
        bubble->flag |= 1;
    }
}

// Set up both pools.
void init_sfx_struct(SFX_Struct *sfx) {
    s16 i;
    bzero(sfx, sizeof(SFX_Struct));
    sfx->active = true;
    ALLOCS(sfx->pointerA, sizeof(SoundStructA) * SoundObjCount, 162);
    bzero(sfx->pointerA, sizeof(SoundStructA) * SoundObjCount);
    ALLOCS(sfx->pointerB, sizeof(SoundStructB) * 16, 165);
    bzero(sfx->pointerB, sizeof(SoundStructB) * 16);
    for (i = 0; i < SoundObjCount; i++) {
        sfx->shortArrayA[i] = i;
        sfx->pointerA[i].index = i;
    }
    sfx->pointerAIndex = 0;
    for (i = 0; i < 16; i++) {
        sfx->shortArrayB[i] = i;
        sfx->pointerB[i].index = i;
    }
    sfx->pointerBIndex = 0;
}

// Free a bubble.
void SoundStructA_remove(SFX_Struct *sfx, SoundStructA *bubble) {
    if (bubble->active) {
        ClearAudioBubble(bubble);
        s16 index = bubble->index;
        sfx->shortArrayA[--sfx->pointerAIndex] = index;
        bzero(bubble, sizeof(SoundStructA));
        bubble->index = index;
    }
}

// Make a bubble for a sound voxel object.
SoundStructA *soundStructA_set(SFX_Struct *sfx, voxelObject *vox, int mapTally, u8 zone) {
    SoundStructA *bubble = &sfx->pointerA[sfx->shortArrayA[sfx->pointerAIndex++]];
    s16 index = bubble->index;
    bzero(bubble, sizeof(SoundStructA));
    bubble->voxel = vox;
    bubble->active = true;
    bubble->flag = 1;
    bubble->mapTally = mapTally;
    bubble->zoneDatByte = zone;
    audio_obj_dat *dat = &vox->audio;
    bubble->voxelDat = dat;
    bubble->index = index;
    dat->dcmIndex = 0;
    dat->bubbleIndex = index;
    bubble->voxelDat->dcmId = 0;
    bubble->voxelDat->volumeFade = 0.0f;
    bubble->voxelDat->pan = bubble->voxelDat->startPan;
    adjust_soundstruct_vec3(bubble);
    return bubble;
}

// Play a one-shot sound effect (a Borg12 song). Returns NULL if all 16 are busy.
SoundStructB *PlayAudioSound(SFX_Struct *sfx, u32 borg12, float pan, float vol, s16 timer, s16 delay) {
    SoundStructB *sound;
    if (sfx->pointerBIndex >= 16 || sfx->pointerAIndex >= SoundObjCount) return NULL;   // PORT FIX: or no bubble left (Overworld (8, 14) has 70 sounds)
    {
        sound = &sfx->pointerB[sfx->shortArrayB[sfx->pointerBIndex++]];
        bzero(&sound->voxel, sizeof(voxelObject));
        sound->voxel.audio.borg12Index = borg12;
        sound->voxel.audio.startPan = 0;
        sound->active = true;
        sound->voxel.header.type = VOXEL_Audio;
        sound->timer = timer;
        sound->voxel.header.flagC = 1;
        sound->voxel.audio.volume = gGlobals.VolSFX;
        sound->voxel.audio.soundFlag = VoxAudio_0004 | VoxAudio_0008;
        sound->voxel.header.size = 1000.0f;
        sound->soundStruct = soundStructA_set(sfx, &sound->voxel, 0, 0);
        sound->voxel.audio.pan = pan;
        sound->voxel.audio.volumeFade = vol;
        if (delay) {
            sound->timer = delay + sound->timer;
            sound->soundStruct->timer = delay;
            sound->soundStruct->flag |= 2;
        }
    }
    return sound;
}

// Free a one-shot sound effect.
void FreeAudioSound(SFX_Struct *sfx, SoundStructB *sound) {
    if (sound->active) {
        if (!sfx->pointerBIndex) CRASH("FreeAudioSound", "Free'ing too many sounds!");
        sfx->shortArrayB[--sfx->pointerBIndex] = sound->index;
        SoundStructA_remove(sfx, sound->soundStruct);
        sound->soundStruct = NULL;
        sound->active = false;
        sound->timer = 0;
    }
}

// Free all one-shot sounds (keep: let the carried-over music ones end soon).
void clear_sfx_substruct_2(SFX_Struct *sfx, u16 keep) {
    for (s16 i = 0; i < 16; i++) {
        if (keep != 0 && sfx->pointerB[i].soundStruct && sfx->pointerB[i].soundStruct->mapTally == -2)
            sfx->pointerB[i].timer = 2;  // carried-over music: end soon
        else FreeAudioSound(sfx, &sfx->pointerB[i]);
    }
}

// Before a music bubble is freed, carry its song over into a one-shot sound
// so it keeps playing (and can fade out) after the map chunk is gone.
void play_sfx_before_delete(SFX_Struct *sfx, SoundStructA *bubble) {
    audio_obj_dat *dat = bubble->voxelDat;
    if (dat && (dat->soundFlag & VoxAudio_BGM) && bubble->mapTally) {
        SoundStructB *sound = PlayAudioSound(sfx, dat->borg12Index, dat->pan, dat->volumeFade, 1, 0);
        if (!sound) return;   // PORT FIX: all 16 one-shot sounds busy: the song ends with the map (the original wrote to NULL)
        sound->timer = 2;
        sound->soundStruct->mapTally = -2;
        sound->voxel = *bubble->voxel;
        sound->soundStruct->borg12 = bubble->borg12;
        adjust_soundstruct_vec3(sound->soundStruct);
        // the song now belongs to the one-shot sound
        audio_obj_dat *old = bubble->voxelDat;
        old->dcmIndex = 0;
        old->dcmId = 0;
        bubble->borg12 = NULL;
    }
}

// A carried-over music sound playing this song, if there is one.
SoundStructB *get_audio_substruct_2_by_index(SFX_Struct *sfx, u16 borg12) {
    for (u16 i = 0; i < 16; i++) {
        SoundStructB *sound = &sfx->pointerB[i];
        if (sound->active && sound->soundStruct->mapTally == -2 &&
            sound->soundStruct->voxelDat->borg12Index == borg12)
            return sound;
    }
    return NULL;
}

// Let all carried-over music sounds end.
void EndCarriedOverMusic(SFX_Struct *sfx) {
    for (u16 i = 0; i < 16; i++) {
        SoundStructB *sound = &sfx->pointerB[i];
        if (sound->active && sound->soundStruct->mapTally == -2) sound->timer = 0x7FFE;  // no more counting down
    }
}

// Make bubbles for a map chunk's sound objects. Music that is already
// playing (carried over from the last chunk) goes on without a restart.
void audio_ref_objs(SFX_Struct *sfx, Borg9Data *map, u32 mapTally, u8 zone) {
    for (s16 i = 0; i < map->voxelObjCount; i++) {
        // (offset + base, in that order, is how the ROM adds them)
        voxelObject *vox = (voxelObject *)(i * sizeof(voxelObject) + (uintptr_t)map->voxelObjs);   // PORT: uintptr_t (was a 32-bit cast of a pointer)
        if (vox->header.type != VOXEL_Audio) continue;
        if (gGlobals.gameVars.gamemodeType == GameMode_Title) {
            // no music (and no sounds without the Expansion Pak) during the title flyover
            if ((vox->audio.soundFlag & VoxAudio_BGM) || !gExpPakFlag) continue;
        }
        if ((!(vox->header.Bitfeild & VOXEL_EXPPak) || gExpPakFlag) &&
            (!(vox->header.Bitfeild & VOXEL_JumperPak) || !gExpPakFlag)) {
            if (sfx->pointerAIndex >= SoundObjCount) return;   // PORT FIX: no bubble left: these sounds stay silent (the original wrote past the pool)
            SoundStructA *bubble = soundStructA_set(sfx, vox, mapTally, zone);
            SoundStructB *old = get_audio_substruct_2_by_index(sfx, map->voxelObjs[i].audio.borg12Index);
            if (old) {
                // Hand the playing voice over from the old bubble to the new one.
                audio_obj_dat *oldDat = old->soundStruct->voxelDat;
                bubble->borg12 = old->soundStruct->borg12;
                bubble->voxelDat->dcmIndex = oldDat->dcmIndex;
                SoundStructA *oldBubble = old->soundStruct;
                audio_obj_dat *oldDat2 = oldBubble->voxelDat;
                audio_obj_dat *dat = bubble->voxelDat;
                dat->volumeFade = oldDat2->volumeFade;
                bubble->timer = 2000;
                oldBubble->borg12 = NULL;
                dat->dcmId = oldDat2->dcmId;
                oldDat2->dcmId = 0;
                dat->pan = oldDat2->pan;
                oldDat2->dcmIndex = 0;
                FreeAudioSound(sfx, old);
            }
        }
    }
}

// Free all bubbles (keepCarried: not the carried-over music).
void clear_sfx_entries(SFX_Struct *sfx, u16 keepCarried) {
    clear_sfx_substruct_2(sfx, 1);
    for (s16 i = 0; i < SoundObjCount; i++) {
        SoundStructA *bubble = &sfx->pointerA[i];
        if (!keepCarried || bubble->mapTally != -2) {
            play_sfx_before_delete(sfx, bubble);
            SoundStructA_remove(sfx, bubble);
        }
    }
}

// Free everything.
void sfx_struct_free(SFX_Struct *sfx) {
    sfx->active = false;
    clear_sfx_substruct_2(sfx, 0);
    clear_sfx_entries(sfx, 0);
    HFREE(sfx->pointerA, 527);
    sfx->pointerA = NULL;
    sfx->pointerAIndex = 0;
    HFREE(sfx->pointerB, 531);
    sfx->pointerB = NULL;
    sfx->pointerBIndex = 0;
}

// Free the bubbles of one map chunk.
void clear_sfx_on_map(SFX_Struct *sfx, s32 mapTally) {
    for (s16 i = 0; i < SoundObjCount; i++) {
        SoundStructA *bubble = &sfx->pointerA[i];
        if (bubble->mapTally == mapTally) {
            play_sfx_before_delete(sfx, bubble);
            SoundStructA_remove(sfx, bubble);
        }
    }
}

// PORT: the bubble is a one-shot effect's (its voxel is one of the 16 sounds' own), not a map sound object.
static bool IsOneShotBubble(SoundStructA *bubble) {
    SFX_Struct *sfx = &gGlobals.SFXStruct;
    if (!sfx->pointerB) return false;
    for (int i = 0; i < 16; i++)
        if (bubble->voxel == &sfx->pointerB[i].voxel) return true;
    return false;
}

// Start a bubble's song, or update its volume and pan.
void renderAudioVoxel(SoundStructA *bubble) {
    u8 repeat = false;
    if (bubble->borg12) {
        audio_obj_dat *dat = bubble->voxelDat;
        s16 vol = dat->volumeFade * dat->volume * 255.0;
        s16 pan = (dat->pan + 1.0f) * 0.5f * 255.0;
        CLAMP(vol, 0, 0xFF);
        CLAMP(pan, 0, 0xFF);
        // scaled by the music or the sound volume setting
        if (bubble->voxel->audio.soundFlag & VoxAudio_BGM) vol *= gGlobals.VolBGM;
        // PORT (2026-10-30): a one-shot effect has the SFX volume as its own already (PlayAudioSound): the ROM scaled
        // it twice (SFX 50% gave 25%). The maps' background sounds: SFX x AMBIENCE (port/volume.h)
        else if (!IsOneShotBubble(bubble)) vol *= gGlobals.VolSFX * gAmannVolAmbience;
        if (DCM::search(bubble->voxelDat->dcmIndex, bubble->voxelDat->dcmId) == 0) {
            // not playing: start it (once, or again and again)
            if (run_voxelFuncs2(bubble->voxel, NULL) && (bubble->flag & 1)) {
                bubble->flag &= ~1;
                if (bubble->voxelDat->soundFlag & VoxAudio_0001) {
                    bubble->flag |= 1;
                    repeat = true;
                }
                DCM::Add(&bubble->voxelDat->dcmIndex, &bubble->voxelDat->dcmId, &bubble->borg12->dat->sub,
                         vol, pan, repeat, 2000, 0);
            }
        } else {
            DCM::SetField8(bubble->voxelDat->dcmIndex, bubble->voxelDat->dcmId, -1);
            DCM::Start(bubble->voxelDat->dcmIndex, bubble->voxelDat->dcmId, vol);
            DCM::Pan(bubble->voxelDat->dcmIndex, bubble->voxelDat->dcmId, pan);
        }
    }
}

// Loudness by distance from the camera's target: 1 close, 0 at "range".
float Sound_Volume_proximity(vec3f *pos, float range, Camera_struct *cam) {
    return 1.0f - Vec3Dist(pos, &cam->aim) / range;
}

// Stereo pan of a sound from where the camera looks (-1..1), weaker when loud.
float GetPanFromCamera(vec3f *pos, float loudness, Camera_struct *cam) {
    vec2f camPos;
    STACK_PAD(camPos);
    vec2f camAim;
    STACK_PAD(camAim);
    vec2f soundPos;
    STACK_PAD(soundPos);
    camPos.x = cam->pos.x;
    camPos.y = cam->pos.z;
    camAim.x = cam->aim.x;
    camAim.y = cam->aim.z;
    soundPos.x = pos->x;
    soundPos.y = pos->z;
    return -big_vec2_math_func(&camPos, &camAim, &soundPos) * (1.0f - loudness);
}

// Volume and pan (0..255 each) of a sound at "pos".
void GetSoundVolumePan(vec3f *pos, float range, Camera_struct *cam, u8 *volOut, u8 *panOut) {
    f32 loudness = Sound_Volume_proximity(pos, range, cam);
    u16 pan = (GetPanFromCamera(pos, loudness, cam) + 1.0f) * 0.5f * 255.0;
    *volOut = loudness * 255.0;
    *panOut = pan;
}

// Every frame: fade, pan, start and stop the bubbles; end finished one-shots.
void ProcessAudioBubbles(SFX_Struct *sfx, vec3f *pos, s16 delta) {
    s16 i;
    for (i = 0; i < SoundObjCount; i++) {
        SoundStructA *bubble = &sfx->pointerA[i];
        if (bubble->active) {
            f32 dist = Vec3Dist(&bubble->worldPos, pos);
            f32 range = bubble->voxel->header.size;
            if (range < dist) {
                // out of range: fade out, then free the song
                audio_obj_dat *dat = bubble->voxelDat;
                if (0.0f < dat->volumeFade) {
                    dat->volumeFade -= (f32)delta / 90.0;
                    if (dat->volumeFade < 0.0f) dat->volumeFade = 0.0f;
                    renderAudioVoxel(bubble);
                } else if (bubble->borg12) ClearAudioBubble(bubble);
            } else {
                f32 loudness = Sound_Volume_proximity(&bubble->worldPos, range, &gCamera);
                audio_obj_dat *dat = bubble->voxelDat;
                if (dat->soundFlag & VoxAudio_0004) {
                    // fade in
                    if (dat->volumeFade < 1.0f) {
                        dat->volumeFade += (f32)delta / 90.0;
                        if (1.0f < dat->volumeFade) dat->volumeFade = 1.0f;
                    }
                } else dat->volumeFade = loudness;
                if (!(bubble->voxelDat->soundFlag & VoxAudio_0008))
                    bubble->voxelDat->pan = GetPanFromCamera(&bubble->worldPos, loudness, &gCamera);
                if (bubble->borg12 == NULL) {
                    if (!NoExpPak_memCheck(MEMCHECK_Sound)) continue;  // no room for it now
                    SoundStructA_get_borg12(bubble);
                }
                bubble->timer -= delta;
                if ((s16)bubble->timer < 1) {
                    dat = bubble->voxelDat;
                    if (dat->soundFlag & VoxAudio_0002) {
                        // repeat after a random pause
                        DCM::Remove(dat->dcmIndex, dat->dcmId);
                        bubble->flag |= 1;
                        bubble->timer = (s16)((RAND.GetFloat0ToX(bubble->voxelDat->randB - bubble->voxelDat->randA) +
                                               bubble->voxelDat->randA) * 60.0);
                    } else bubble->timer = 0;
                }
                // a delayed sound starts when its timer runs out
                if (!(bubble->flag & 2) || (bubble->timer == 0 && (bubble->flag & 2))) renderAudioVoxel(bubble);
            }
        }
    }
    for (i = 0; i < 16; i++) {
        SoundStructB *sound = &sfx->pointerB[i];
        if (sound->active) {
            if (sound->timer < 0x7FFE) sound->timer -= delta;
            if (sound->timer < 1) {
                sound->soundStruct->mapTally = 0;
                FreeAudioSound(sfx, sound);
            }
        }
    }
}
