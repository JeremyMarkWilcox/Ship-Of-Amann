// =============================================================================
// Borg asset system: type 14, game states (unused)
//
// The game never uses Borg 14 files, but the code to load and free them is
// still in the ROM. The header is three words: Borg index, an unknown word,
// and a pointer to the data; the data starts with two words that hold
// offsets, at 0x8 and 0xC.
// (The original file name was ./src/n64BorgGameStates.cpp.)
//
// Used by: the Borg loader's function tables (borgmain).
//
// ROM: 0x9E430-0x9E550 (Rev 1)
//
// All 5 functions match.
// =============================================================================
// BUILD: n64Borg/GameStates 9e430

#include "borg/n64Borg.h"
#include "engine/heapN64.h"

#define FILENAME "./src/n64BorgGameStates.cpp"

// Attach loaded data to its header (stored in the header's third word).
// PORT: N64 layout (a word offset into a header that holds pointers); unreachable on PC: the ROM has no Borg type 14
// files, and loading one CRASHes (no converter, A3). Kept as it is.
u8 borg14_func_b(void* header, s32 data) {
    ((s32*)header)[2] = data;
    return false;
}

// Set up freshly loaded data: the words at 0x8 and 0xC are offsets.
void borg14_func_a(void* data) {
    // written this way to match the original: one temporary for all the fix-ups,
    // so each one is finished (load, add, store) before the next
    s32* words = (s32*)data;   // PORT (A3): unreachable: Borg type 14 has no files (getBorgItem refuses it)
    s32 t = words[2];
    t += (s32)data;
    words[2] = t;
    t = words[3];
    t += (s32)data;
    words[3] = t;
}

// Free a Borg 14 file and update the Borg memory counters.
//   header[0] is the Borg index (-1: not from the Borg list), header[2] the data.
void ofunc_borg14_free(s32* header) {
    s32 memBefore = get_memUsed();
    if (header[0] == -1) {
        HFREE((void*)header[2], 146);   // PORT (A3): unreachable: Borg type 14 has no files
    } else {
        dec_borg_count(header[0]);
    }
    HFREE(header, 153);
    borg_mem[14] -= memBefore - get_memUsed();
    borg_count[14]--;
}

// Load Borg 14 file number `index` from the ROM.
void* get_borg_14(s32 index) {
    clearBorgFlag();
    return getBorgItem(index);
}

// Free a Borg 14 file.
void passto_borg_14_free(s32* header) {
    ofunc_borg14_free(header);
}
