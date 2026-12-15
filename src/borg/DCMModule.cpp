// =============================================================================
// Borg asset system: type 12, music ("DCM module")
//
// A Borg 12 file holds one piece of music: its channel data, and a list of
// the instruments (Borg 11 sound samples) it plays.
// When the file is loaded from the ROM, its pointers are stored as offsets
// from the start of the data; borg12_func_a turns them into real pointers
// and loads every instrument. n64BorgDCMModule_free undoes all of that.
// (The original file name was ./src/n64BorgDCMModule.cpp.)
//
// Used by: the audio code (music player), intro music, zone engine, credits.
//
// ROM: 0x9DE20-0x9E080 (Rev 1), 0x9DEF0-0x9E150 (v1.0)
//
// All 5 functions match.
// =============================================================================
// BUILD: n64borg4 9de20

#include "borg/n64Borg.h"
#include "audio/SFX.h"
#include "engine/heapN64.h"
#include "port/music_new.h"   // PORT: MUSIC NEW

#define FILENAME "./src/n64BorgDCMModule.cpp"

// Set up a freshly loaded music file: fix its pointers and load its instruments.
void borg12_func_a(Borg12Data* music) {
    // the file stores offsets from its own start; make them real pointers
    // (written this way to match the original: one temporary for the three fix-ups)
    Borg12Sub* sub = &music->sub;
    uintptr_t t = (uintptr_t)music->instrumentsI;
    t += (uintptr_t)music;
    music->instrumentsI = (u32*)t;
    t = (uintptr_t)sub->ptr0x18;
    t += (uintptr_t)music;
    sub->ptr0x18 = (dcmStruct2*)t;
    t = (uintptr_t)sub->channelDat;
    t += (uintptr_t)music;
    sub->channelDat = (u8*)t;

    // the instrument list holds Borg file numbers: replace each with the loaded file
    for (u32 i = 0; i < sub->instrument_count; i++) {
        // PORT: the number is read from the pointer slot it shares (8 bytes on PC; port/borg/convert_b12.cpp)
        Port_MusicNoteInstrument(sub, i, (u32)(uintptr_t)music->intrumentsP[i]);   // PORT: MUSIC NEW: its samples
        Borg11Header* instrument = loadBorg11((u32)(uintptr_t)music->intrumentsP[i]);
        music->intrumentsP[i] = instrument;
        sub->ptr0x18[i].instrumentDat = instrument->dat;
    }
}

// Attach the music data to its Borg header.
u8 borg12_func_b(Borg12Header* header, Borg12Data* music) {
    header->dat = music;
    return 0;
}

// Free a music file and its instruments, and update the Borg memory counters.
void n64BorgDCMModule_free(Borg12Header* header) {
    u32 count;
    u32 i;
    s32 memBefore = get_memUsed();

    if (header->head.index == -1) {
        // not from the Borg list (made at run time): always free everything
        count = header->dat->sub.instrument_count;
        for (i = 0; i < count; i++) {
            passto_borg11_free(header->dat->intrumentsP[i]);
        }
        HFREE(header->dat, 166);
    } else {
        // from the Borg list: free the instruments only if this is the last user
        if (get_borg_index_count(header->head.index) == 1) {
            count = header->dat->sub.instrument_count;
            for (i = 0; i < count; i++) {
                passto_borg11_free(header->dat->intrumentsP[i]);
            }
        }
        dec_borg_count(header->head.index);
    }
    HFREE(header, 185);
    borg_mem[12] -= memBefore - get_memUsed();
    borg_count[12]--;
}

// Load music file number `index` from the ROM.
Borg12Header* loadBorg12(u32 index) {
    clearBorgFlag();
    Borg12Header* header = (Borg12Header*)getBorgItem(index);
    Port_MusicNoteBorg12(header, index);   // PORT: which song it is, for MUSIC NEW (port/music_new.h)
    return header;
}

// Free a music file.
void free_borg_12(Borg12Header* header) {
    n64BorgDCMModule_free(header);
}
