// PORT: the N64 data block, read from the player's ROM, and the start-up fill of the game's global tables.
//
// On the N64 the data block (0x800CCEB0-0x800E6660, ROM 0xCDAB0-0xE7260) was part of the program. On PC its
// globals are ordinary C++ definitions (zero at first); at start-up Port_FillData() copies each one's initial
// values from the ROM, converted to its PC layout. The code that does it is generated from the types by
// tools/port/gen_data_table.py into include/port/data/*.inc, one file per source file, included at the end
// of that file. Text the tables point at stays in this image (so it lives as long as the program).

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include "typedefs.h"

constexpr u32 kDataBlockStart = 0x800CCEB0;   // N64 address of the block
constexpr u32 kDataBlockEnd = 0x800E6660;
constexpr u32 kDataBlockRom = 0xCDAB0;        // its ROM offset

// Big-endian reads from the image (named ReadN: libultraship's r4300.h defines a U32 macro), by N64 address (inside the data block).
struct PortDataImage {
    u8 Read8(u32 a) const;
    u16 Read16(u32 a) const;
    u32 Read32(u32 a) const;
    u64 Read64(u32 a) const;
    float ReadF32(u32 a) const;
    double ReadF64(u32 a) const;
    void ReadBytes(void* dst, u32 a, size_t n) const;
    const u8* Ptr(u32 a) const;   // a pointer into the image itself (text, bytes)
};
const PortDataImage& Port_DataImage();

// One N64 display-list command (8 bytes at a) as a libultraship Gfx (16 bytes).
void Port_ConvertGfx(Gfx* dst, u32 a);

// Each generated .inc registers one of these.
typedef void (*PortDataFillFn)();
struct PortDataFiller {
    PortDataFiller(PortDataFillFn fn, const char* file);
};

// Load the data block from the ROM (Rom must be loaded) and run every filler. Returns the number of fillers
// run, or -1 (with *error) if the ROM isn't loaded.
int Port_FillData(std::string* error);
int Port_DataFillerCount();
