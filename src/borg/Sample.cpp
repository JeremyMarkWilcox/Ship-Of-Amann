// =============================================================================
// Borg asset system: type 11, sound sample
//
// A Borg 11 file holds one sound sample (PCM): its flags, length, sample
// count and the wave data. The music (Borg 12) loads its instruments as
// Borg 11 files.
// (The original file name was ./src/n64BorgSample.cpp.)
//
// Used by: the music loader (DCMModule), sound effects, the Borg loader.
//
// ROM: 0x9E170-0x9E280 (Rev 1)
// =============================================================================
// BUILD: n64Borg/Sample 9e170

#include "borg/n64Borg.h"
#include "engine/heapN64.h"

#define FILENAME "./src/n64BorgSample.cpp"

// Set up a freshly loaded sample: its wave pointer is stored as an offset.
void borg11_func_a(Borg11Data* sample) {
    sample->wav = (u8*)((uintptr_t)sample->wav + (uintptr_t)sample);
}

// Attach the sample data to its Borg header.
u8 borg11_func_b(Borg11Header* header, Borg11Data* sample) {
    header->dat = sample;
    return false;
}

// Free a sample and update the Borg memory counters.
void borg11_free(Borg11Header* header) {
    s32 memBefore = get_memUsed();
    if (header->head.index == -1) {
        HFREE(header->dat, 125);
    } else {
        dec_borg_count(header->head.index);
    }
    HFREE(header, 132);
    borg_mem[11] -= memBefore - get_memUsed();
    borg_count[11]--;
}

// Load sample file number `index` from the ROM.
Borg11Header* loadBorg11(u32 index) {
    clearBorgFlag();
    return (Borg11Header*)getBorgItem(index);
}

// Free a sample.
void passto_borg11_free(Borg11Header* header) {
    borg11_free(header);
}
