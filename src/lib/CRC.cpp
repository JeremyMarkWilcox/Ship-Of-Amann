// =============================================================================
// Library: CRC-32 checksums (used to check save data)
//
// CalculateCheckSum32 runs the CRC-32 (polynomial 0x04C11DB7, table from
// CRCTable) over a buffer of 32-bit words. SetChecksum stores a block's
// checksum in its last word (plus 8), and VerifyChecksum checks it: with the
// right checksum in place the CRC over the whole block comes out 0.
//
// Used by: the save files (Controller Pak and game state).
//
// ROM: 0xCC6F0-0xCC840 (Rev 1); yaml name "other/CRC"
// =============================================================================
// BUILD: other/CRC cc6f0

#include "globals.h"
#include "lib/CRC.h"
#include "engine/crash.h"

// The CRC-32 of `size` bytes at `dat` (whole words only).
u32 CRC::CalculateCheckSum32(void* dat, u32 size) {
    u32 crc = 0;
    u32* words = (u32*)dat;
    if (dat == NULL) CRASH("CRC.cpp", "A null pointer was passed to CalculateCheckSum32!");
    if (gCRCTableP == NULL) CRASH("CRC.cpp", "The crc table was not initialized!");
    size /= 4;   // in words
    while (size-- != 0) {
        u32 word = *words++;
        for (u32 i = 0; i < 4; i++) {   // one byte at a time, high byte first
            u32 byte = (word & 0xFF000000) >> 24;
            word <<= 8;
            u32 top = crc >> 24;
            crc = crc << 8 | byte;
            crc ^= gCRCTableP[top];
        }
    }
    return crc;
}

// True if the block's stored checksum is right. (It takes the 8 off the
// stored value, leaving it like SetChecksum's result before the +8.)
u8 CRC::VerifyChecksum(void* dat, u32 size) {
    u32* last = &((u32*)dat)[size / 4 - 1];
    *last -= 8;
    return CalculateCheckSum32(dat, size) == 0;
}

// Store the block's checksum (plus 8) in its last word.
void CRC::SetChecksum(void* dat, u32 size) {
    u32* last = &((u32*)dat)[size / 4 - 1];
    *last = 0;
    *last = CalculateCheckSum32(dat, size) + 8;
}
