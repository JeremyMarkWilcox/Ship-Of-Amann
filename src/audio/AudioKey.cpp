// =============================================================================
// Audio keys: footsteps and other sounds tied to a character's animation
//
// When an actor's animation reaches a "key" frame, the animation code calls
// player_audiokey with the key's ids. A table loaded from the ROM (the
// audiokey file) says, for each kind of actor, which sounds belong to which
// keys: footsteps that depend on the ground (grass, stone, ...), the actor's
// own sounds (grunts, wing beats), and a queued spell sound. The sound is
// louder the closer the actor is to the camera, and panned to its side.
// (The original file name was ./src/audiokey.cpp.)
//
// Used by: the actor code (load at start, player_audiokey on animation keys).
//
// ROM: 0x53B30-0x543B0 (Rev 1)
// =============================================================================
// BUILD: audiokey 53b30

#include "globals.h"
#include "audio/SFX.h"
#include "engine/heapN64.h"
#include "engine/romcopy.h"
#include "combat/CombatStruct.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets
#include "port/rom_records.h"   // PORT: the table is converted to its PC layout (A3 D5)

#define FILENAME "./src/audiokey.cpp"

// Start and end of the audio key table in the cartridge ROM (set by the linker).
static u8* const audiokey_ROM_START = ROM_PTR(u8, audiokey_ROM_START_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const audiokey_ROM_END = ROM_PTR(u8, audiokey_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

// Load the audio key table and turn its three offsets into pointers.
audiokey_struct *load_audiokey(void) {
    // PORT: the N64 copied the table straight into the struct. On PC the struct is bigger (its three offsets
    // become 8-byte pointers) and the numbers are big-endian, so the ROM bytes go to a scratch buffer first
    // and are converted into the PC struct.
    u32 romSize = audiokey_ROM_END - audiokey_ROM_START;
    u8 *rom = (u8 *)HALLOC(romSize, 70);
    ROMCOPYS(rom, audiokey_ROM_START, romSize, 72);
    audiokey_struct *key = (audiokey_struct *)HALLOC(sizeof(audiokey_struct), 70);
    Port_ConvertAudiokey(key, rom, romSize);
    HFREE(rom, 72);
    key->a = (audiokeyEntryA *)set_pointer_offset(key, key->a);
    key->b = (audioKeyEntryB *)set_pointer_offset(key, key->b);
    key->c = (u16 *)set_pointer_offset(key, key->c);
    return key;
}

// Free the audio key table.
void Audiokey_free(audiokey_struct *key) {
    if (key) HFREE(key, 92);
}

// Does this entry belong to the key? (id1 is the key's kind, id2 its frame:
// the entry's frame is a fraction of the animation's length amp.)
static inline u16 KeyMatches(audioKeyEntryB *entry, u16 id1, u16 id2, u16 amp) {
    if (id1 != entry->id1) return false;
    u16 frame = (f32)entry->frame / 65500.0f * (f32)amp;
    if (frame == 0) frame = 1;
    if (frame != id2) return false;
    return true;
}

// Play every sound of a list (ground sounds) whose key matches.
void PlayKeyedSounds(playerData *pDat, audioKeyEntryB *entries, u16 id1, u16 id2, u16 amp, u8 vol,
                  u8 pan, u8 *list, u8 listSize, u16 type) {
    vol = vol * gGlobals.VolSFX;
    if (vol == 0) return;
    for (u8 i = 0; i < listSize; i++) {
        audioKeyEntryB *entry = &entries[list[i]];
        if (KeyMatches(entry, id1, id2, amp) && entry->arrLen) {
            DCMSub2 *sound = AllocPlayerAudio(pDat, entry, type, 0);
            DCM::Add(&sound->id, &sound->index, &sound->borg12->dat->sub, vol, pan, 0, -1, 0);
        }
    }
}

// Play the actor's own sound for this key (a random one of its list).
// Returns false if no entry has this key.
bool PlayActorAudioKey(playerData *pDat, audiokey_struct *key, audiokeyEntryA *actor, u16 id1, u16 id2,
                  u16 amp, u8 vol, u8 pan) {
    vol = vol * gGlobals.VolSFX;
    if (vol == 0) return true;
    for (u16 i = 0; i < actor->count; i++) {
        audioKeyEntryB *entry = &key->b[key->c[actor->first + i]];
        if (KeyMatches(entry, id1, id2, amp)) {
            u16 borg12;
            if (entry->arrLen) borg12 = entry->arr[RAND.MultiByB(entry->arrLen)];
            else borg12 = GetWeaponHitSound(pDat);
            if (borg12 == 0) return true;
            DCMSub2 *sound = AllocPlayerAudio(pDat, NULL, 1, borg12);
            DCM::Add(&sound->id, &sound->index, &sound->borg12->dat->sub, vol, pan, 0, -1, 0);
            return true;
        }
    }
    return false;
}

// Play the actor's queued spell sound when its key comes.
bool PlayQueuedSpellSound(playerData *pDat, u16 id1, u16 id2, u16 amp, u8 vol, u8 pan) {
    if (pDat->movement_ == 0) return false;
    if (id1 != pDat->movement_) return false;
    DCMSub2 *sound = AllocPlayerAudio(pDat, NULL, 2, pDat->spellUsed);
    DCM::Add(&sound->id, &sound->index, &sound->borg12->dat->sub, vol, pan, 0, -1, 0);
    pDat->movement_ = 0;
    pDat->spellUsed = 0;
    return true;
}

// An actor's animation reached a sound key: play its sounds.
void player_audiokey(playerData *pDat, u16 id1, u16 id2, u16 amp) {
    vec3f pos;
    STACK_PAD(pos);
    u8 loudness, pan;
    audiokey_struct *key = PHANDLE.audiokey;
    audiokeyEntryA *actor = &key->a[pDat->Ent_index];
    // ground types 0-2 keep the last ground for footsteps
    switch (pDat->Ground_type) {
        case 0:
        case 1:
        case 2:
            break;
        default:
            pDat->Ground_Type_New = pDat->Ground_type;
    }
    Actor::GetPosOnLoadedMap(pDat, &pos);
    GetSoundVolumePan(&pos, 15.0f, &gCamera, &loudness, &pan);
    if (loudness == 0) return;
    u8 vol;
    switch (actor->footsteps) {
        case 0: return;
        case 1: vol = (f32)loudness * 0.5; break;
        case 2: vol = (f32)loudness * 0.75; break;
        default: vol = loudness;
    }
    if (vol) {
        // footsteps: which ground sounds this kind of actor makes
        switch (actor->footsteps) {
            case 1:
            case 2:
                PlayKeyedSounds(pDat, audioKeyEntryB_ARRAY_800ee9d0, id1, id2, amp, vol, pan,
                             audiokey_unk1[pDat->Ground_Type_New], 3, 0);
                break;
            case 3:
                PlayKeyedSounds(pDat, audioKeyEntryB_ARRAY_800ee9d0, id1, id2, amp, vol, pan,
                             audiokey_unk2[pDat->Ground_Type_New], 3, 0);
                break;
            case 4:
                PlayKeyedSounds(pDat, audioKeyEntryB_ARRAY_800ee9d0, id1, id2, amp, vol, pan,
                             audiokey_unk3[pDat->Ground_Type_New], 3, 0);
                break;
            case 5:
                PlayKeyedSounds(pDat, audioKeyEntryB_ARRAY_800ee9d0, id1, id2, amp, vol, pan,
                             audiokey_unk4[pDat->Ground_Type_New], 3, 0);
                break;
        }
    }
    PlayActorAudioKey(pDat, key, actor, id1, id2, amp, loudness, pan);
    PlayQueuedSpellSound(pDat, id1, id2, amp, loudness, pan);
}
