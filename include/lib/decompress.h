// LZ decompression of ROM data.
// Code: src/lib/LZ01.cpp, src/lib/LZB.cpp

#pragma once

#include "typedefs.h"

// What the unpackers return.
enum UnpackResult {
    UNPACK_OK = 0,
    UNPACK_INPUT_LEFT = 1,            // unpacked, with packed data to spare (the Borg files' padding)
    UNPACK_ERROR = -1,
    UNPACK_INPUT_OVERRUN = -2,        // the packed data ended early
    UNPACK_OUTPUT_OVERRUN = -3,       // no room left for what it unpacks to
    UNPACK_LOOKBEHIND_OVERRUN = -4,   // a match from before the output's start
};

// *OutSize: in, the room in OutDat (0: no limit); out, the unpacked size. wrkmem is unused (the ROM's callers pass 0).
s32 decompress_LZ01(u8 *compDat,u32 compSize,u8 *OutDat,u32 *OutSize,void *wrkmem=NULL); // LZO1X
s32 decompress_LZB(u8 *compDat,u32 CompSize,u8 *OutDat,u32 *outSize,void *wrkmem=NULL); // NRV2B
