// =============================================================================
// Library: LZO1X decompression ("LZ01")
//
// The game's text tables and cinematic captions are packed with LZO1X. This is lzokay's decompressor (MIT licence,
// below), changed to count positions, to check every read and to take "no limit" for the room in the output.
// Replaced the recreation of miniLZO (GPL) in U111. The source: https://github.com/AxioDL/lzokay, commit
// db2df1fcbebc2ed06c10f727f72567d40f06a2be.
//
// Used by: RomString::Load, CinematicText::LoadNextLine, decompressBorg (no file in the ROM uses it there).
//
// The MIT License
// Copyright (c) 2018 Jack Andersen
//
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
// documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
// rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
// permit persons to whom the Software is furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all copies or substantial portions of
// the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
// WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
// COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
// OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
// =============================================================================

#include "lib/decompress.h"

namespace {

// The packed data and how far it has been read, the output and how far it has been written.
struct Lzo {
    const u8* in;
    u32 inSize;
    u32 inPos;
    u8* out;
    u32 outSize;
    u32 outPos;

    bool HasIn(u32 count) const { return count <= inSize - inPos; }
    bool HasOut(u32 count) const { return count <= outSize - outPos; }

    // `count` bytes straight from the packed data.
    s32 Literals(u32 count) {
        if (!HasIn(count)) return UNPACK_INPUT_OVERRUN;
        if (!HasOut(count)) return UNPACK_OUTPUT_OVERRUN;
        for (u32 i = 0; i < count; i++) out[outPos++] = in[inPos++];
        return UNPACK_OK;
    }

    // `count` bytes from `distance` bytes back in the output (the two may overlap).
    s32 Match(u32 distance, u32 count) {
        if (distance > outPos) return UNPACK_LOOKBEHIND_OVERRUN;
        if (!HasOut(count)) return UNPACK_OUTPUT_OVERRUN;
        for (u32 i = 0; i < count; i++, outPos++) out[outPos] = out[outPos - distance];
        return UNPACK_OK;
    }

    // A length too long for its command: 255 for each zero byte, then a last byte. False if the data ends.
    bool LongLength(u32* length, u32 base) {
        u32 total = base;
        while (inPos < inSize && in[inPos] == 0) {
            total += 255;
            inPos++;
        }
        if (!HasIn(1)) return false;
        *length += total + in[inPos++];
        return true;
    }

    s32 Run();
};

s32 Lzo::Run() {
    u32 state = 0;   // the literals the last command copied: 0, 1-3, or 4 for a run of four or more
    s32 result;

    if (!HasIn(3)) return UNPACK_INPUT_OVERRUN;
    // the first byte can stand for a run of literals
    if (in[inPos] > 17) {
        u32 count = in[inPos++] - 17;
        result = Literals(count);
        if (result != UNPACK_OK) return result;
        state = count < 4 ? count : 4;
    }

    for (;;) {
        u32 distance, length, next;
        if (!HasIn(1)) return UNPACK_INPUT_OVERRUN;
        u32 inst = in[inPos++];
        if (inst >= 64) {
            // LLLDDDSS HHHHHHHH: 3-8 bytes from at most 2 KB back
            if (!HasIn(1)) return UNPACK_INPUT_OVERRUN;
            distance = ((u32)in[inPos++] << 3) + ((inst >> 2) & 7) + 1;
            length = (inst >> 5) + 1;
            next = inst & 3;
        } else if (inst >= 16) {
            // 001LLLLL: from at most 16 KB back; 0001HLLL: from 16-48 KB back; then DDDDDDSS DDDDDDDD
            bool isFar = inst < 32;
            length = inst & (isFar ? 7 : 31);
            if (length == 0 && !LongLength(&length, isFar ? 7 : 31)) return UNPACK_INPUT_OVERRUN;
            length += 2;
            if (!HasIn(2)) return UNPACK_INPUT_OVERRUN;
            u32 word = in[inPos] | ((u32)in[inPos + 1] << 8);
            inPos += 2;
            next = word & 3;
            distance = word >> 2;
            if (isFar) {
                distance += (inst & 8) << 11;
                if (distance == 0) {
                    // the end of the data
                    if (length != 3) return UNPACK_ERROR;
                    return inPos == inSize ? UNPACK_OK : UNPACK_INPUT_LEFT;
                }
                distance += 16384;
            } else {
                distance += 1;
            }
        } else if (state == 0) {
            // 0000LLLL: a run of four or more literals
            length = inst;
            if (length == 0 && !LongLength(&length, 15)) return UNPACK_INPUT_OVERRUN;
            result = Literals(length + 3);
            if (result != UNPACK_OK) return result;
            state = 4;
            continue;
        } else {
            // 0000DDSS HHHHHHHH: 2 bytes from at most 1 KB back, or after a long run 3 bytes from 2-3 KB back
            if (!HasIn(1)) return UNPACK_INPUT_OVERRUN;
            distance = (inst >> 2) + ((u32)in[inPos++] << 2) + (state == 4 ? 2049 : 1);
            length = state == 4 ? 3 : 2;
            next = inst & 3;
        }
        result = Match(distance, length);
        if (result == UNPACK_OK) result = Literals(next);
        if (result != UNPACK_OK) return result;
        state = next;
    }
}

}  // namespace

// Unpack `compSize` bytes at `compDat` into `OutDat`. *OutSize: in, the room there (0: no limit, as two of the game's
// callers pass it); out, the unpacked size. Returns UNPACK_OK or why it stopped.
s32 decompress_LZ01(u8* compDat, u32 compSize, u8* OutDat, u32* OutSize, void* wrkmem) {
    Lzo lzo = {compDat, compSize, 0, OutDat, *OutSize != 0 ? *OutSize : 0xFFFFFFFFu, 0};
    s32 result = lzo.Run();
    *OutSize = lzo.outPos;
    return result;
}
