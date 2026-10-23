// =============================================================================
// Save system: bit stream
//
// The game packs save data as tightly as possible, because a Controller Pak
// holds very little. Values are written bit by bit: a skill level that only
// needs 4 bits takes exactly 4 bits, not a whole byte.
//
// A SaveFile is a "cursor" into a byte buffer:
//   dat = the buffer
//   pos = the position of the next bit to read or write (counted in bits)
//
// Bits are numbered from the lowest bit of each byte up:
//   bit position p  ->  byte p / 8, bit p % 8 inside that byte.
//
// Used by: skills, stats, inventory, quest data and others
// (see src_pseudo/gameclasses/skills.cpp for an example).
//
// ROM: 0x32F0-0x3484 (same in v1.0 and Rev 1)
// =============================================================================
// BUILD: SaveFile 32f0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "save/savefiles.h"

// Point the cursor at the start of a buffer.
// Returns the cursor (the original code does this too; it may really be a
// constructor).
SaveFile* SaveParty::Init(SaveFile* sav, u8* dat) {
    sav->dat = dat;
    sav->pos = 0;
    return sav;
}

// Write the lowest `bits` bits of `dat`, lowest bit first.
void SaveParty::SaveBits(SaveFile* sav, u32 dat, u32 bits) {
    for (u32 i = 0; i < bits; i++) {
        WriteData(sav->dat, sav->pos, RShift(dat, i));
        sav->pos++;
    }
}

// Read `bits` bits back, lowest bit first, into one number.
u32 SaveParty::LoadBits(SaveFile* sav, u32 bits) {
    u32 value = 0;
    for (u32 i = 0; i < bits; i++) {
        GetData(&value, i, GetBit(sav->dat, sav->pos));
        sav->pos++;
    }
    return value;
}

// Skip `bits` bits without reading or writing them.
void SaveParty::Advance(SaveFile* sav, u32 bits) {
    sav->pos += bits;
}

// Return bit number `shift` of `x` (0 or 1).
u32 SaveParty::RShift(u32 x, u32 shift) {
    return (x >> shift) & 1;
}

// Return the bit at bit position `pos` in the buffer (0 or 1).
u32 SaveParty::GetBit(u8* buffer, u32 pos) {
    return (buffer[pos >> 3] >> (pos & 7)) & 1;
}

// Set the bit at bit position `pos` in the buffer to `bit` (0 or 1).
void SaveParty::WriteData(u8* buffer, u32 pos, u32 bit) {
    buffer += pos >> 3;       // the byte that holds this bit
    pos &= 7;                 // the bit's number inside that byte
    u8 mask = ~(1 << pos);
    *buffer = (*buffer & mask) | (bit << pos);
}

// Set bit number `shift` of *value to `bit` (0 or 1).
void SaveParty::GetData(u32* value, u32 shift, int bit) {
    *value = (*value & ~(1 << shift)) | (bit << shift);
}

