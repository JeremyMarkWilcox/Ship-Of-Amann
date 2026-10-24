// PORT (A3 D6): the asset pipeline. Every Borg file the game loads passes through Port_LoadBorgFile, called by
// getBorgItem (src/borg/BorgMain.cpp) where the N64 allocated the file's memory and unpacked it.
//
// On the N64 a file's unpacked bytes were the runtime data: the type's func_a only turned the offsets in it into
// pointers. On PC the numbers are big-endian and the structs are bigger (pointers are 8 bytes, Gfx 16), so each
// type has a converter that writes the data in its PC layout. Offsets stay offsets, moved to where their target
// is in the PC layout, so the game's own func_a / func_b and free functions work unchanged.
//
// Every Borg type that has files in the ROM has a converter (src/port/borg/; A3 D6-D17). Loading a type without
// one (0, 10 or 14: no files) CRASHes, naming the file.

#pragma once

#include <cstddef>
#include "typedefs.h"

struct BorgListing;

constexpr int kBorgTypes = 15;

// One Borg type's converter. `n64` is the file unpacked (big-endian N64 layout), `n64Size` bytes (the listing's
// uncompressed size). On a file that doesn't have the expected shape both return failure and say why.
struct PortBorgConverter {
    const char* name;   // the type's name, e.g. "lights"
    // The size of the converted data, or 0 if the file doesn't have the expected shape.
    size_t (*pcSize)(const u8* n64, size_t n64Size, char* why, size_t whyLen);
    // Write the converted data to `out` (outSize bytes, as pcSize said, zeroed).
    bool (*convert)(u8* out, size_t outSize, const u8* n64, size_t n64Size, char* why, size_t whyLen);
};

// The converter for a Borg type, or null for the types without files (0, 10, 14).
const PortBorgConverter* Port_BorgConverter(int type);

// A listing entry as copied from the ROM (big-endian) in the PC's byte order.
void Port_SwapBorgListing(BorgListing* listing);

// Allocate `headerBytes` plus the file's data in its PC layout, and fill the data part: unpack file `index`
// (through the game's decompressBorg) and convert it. The whole allocation is zeroed first, as the N64's
// header-and-data loads did. Returns the allocation; the data starts `headerBytes` into it. CRASHes, naming
// the file, if its converter rejects it. `line` is the caller's line, for the heap's records.
u8* Port_LoadBorgFile(s32 index, const BorgListing* listing, size_t headerBytes, u32 line);

// The size Port_LoadBorgFile gives the data part of file `index` (its PC size), for the checks.
size_t Port_BorgDataSize(s32 index, const BorgListing* listing);
