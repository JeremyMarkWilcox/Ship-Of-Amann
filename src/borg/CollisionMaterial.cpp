// =============================================================================
// Borg asset system: type 10, collision material (unused)
//
// The game never uses Borg 10 files, but the code to load and free them is
// still in the ROM. A Borg 10 file has no pointers to fix and no extra data.
// (The original file name was ./src/n64BorgCollisionMaterial.cpp.)
//
// Used by: the Borg loader's function tables (borgmain).
//
// ROM: 0x9E080-0x9E170 (Rev 1)
// =============================================================================
// BUILD: n64Borg/CollisionMaterial 9e080

#include "borg/n64Borg.h"
#include "engine/heapN64.h"

#define FILENAME "./src/n64BorgCollisionMaterial.cpp"

// Attach loaded data to its header (nothing to do for this type).
u8 borg10_func_b(void* header, void* data) {
    return false;
}

// Set up freshly loaded data (nothing to do for this type).
void borg10_func_a(void* data) {
}

// Free a Borg 10 file and update the Borg memory counters.
//   header[0] is the Borg index (-1: not from the Borg list).
void borg_10_free(s32* header) {
    s32 memBefore = get_memUsed();
    if (header[0] == -1) {
        HFREE(header, 123);
    } else {
        dec_borg_count(header[0]);
    }
    borg_mem[10] -= memBefore - get_memUsed();
    borg_count[10]--;
}

// Load Borg 10 file number `index` from the ROM.
void* get_borg_10(s32 index) {
    clearBorgFlag();
    return getBorgItem(index);
}

// Free a Borg 10 file.
void passto_borg_10_free(s32* header) {
    borg_10_free(header);
}
