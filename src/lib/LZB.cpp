// =============================================================================
// Library: NRV2B decompression ("LZB")
//
// Most of the game's art is packed with NRV2B. The data mixes control bits with bytes: a 1 bit means "copy the next
// byte"; otherwise the following bits give a match: how far back in the output, and how many bytes to copy. The control
// bits are read a byte at a time, the top bit first. This is RetDec's decompressor (MIT licence, below), changed to work
// on plain buffers and to check where a match starts. Replaced the recreation of UCL's (GPL) in U111. The source:
// https://github.com/avast/retdec, commit 9450585772e6f1c18e5f0b2ad5518a18d6bce71e, src/unpacker/decompression/nrv/
// nrv2b_data.cpp and bit_parsers.h.
//
// Used by: decompressBorg (the Borg asset loader).
//
// The MIT License (MIT)
// Copyright (c) 2017 Avast Software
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

// The packed data: its bytes, and the control bits of the byte read last.
struct BitReader {
    const u8* data;
    u32 size;
    u32 pos;
    u8 bits;       // the bits not used yet, at the top
    u8 bitsLeft;

    bool GetByte(u32* byte) {
        if (pos >= size) return false;
        *byte = data[pos++];
        return true;
    }

    bool GetBit(u32* bit) {
        if (bitsLeft == 0) {
            u32 byte;
            if (!GetByte(&byte)) return false;
            bits = (u8)byte;
            bitsLeft = 8;
        }
        *bit = (bits >> 7) & 1;
        bits = (u8)(bits << 1);
        bitsLeft--;
        return true;
    }

    // A number of any size: after each of its bits another bit says whether it ends there (1).
    bool GetNumber(u32* number) {
        u32 bit, last;
        u32 value = 1;
        do {
            if (!GetBit(&bit) || !GetBit(&last)) return false;
            value = value * 2 + bit;
        } while (last == 0);
        *number = value;
        return true;
    }
};

s32 Unpack(BitReader& in, u8* out, u32 outSize, u32* outPos) {
    u32 lastDistance = 1;
    u32 pos = 0;
    u32 bit, byte;

    for (;; *outPos = pos) {
        if (!in.GetBit(&bit)) return UNPACK_INPUT_OVERRUN;
        while (bit == 1) {
            if (!in.GetByte(&byte)) return UNPACK_INPUT_OVERRUN;
            if (pos >= outSize) return UNPACK_OUTPUT_OVERRUN;
            out[pos++] = (u8)byte;
            *outPos = pos;
            if (!in.GetBit(&bit)) return UNPACK_INPUT_OVERRUN;
        }

        // how far back: 2 means the same as the match before
        u32 distance;
        if (!in.GetNumber(&distance)) return UNPACK_INPUT_OVERRUN;
        if (distance == 2) {
            distance = lastDistance;
        } else {
            if (!in.GetByte(&byte)) return UNPACK_INPUT_OVERRUN;
            distance = ((distance - 3) << 8) | byte;
            if (distance == 0xFFFFFFFFu) return in.pos == in.size ? UNPACK_OK : UNPACK_INPUT_LEFT;  // the end
            lastDistance = ++distance;
        }

        // how many bytes
        u32 high, count;
        if (!in.GetBit(&high) || !in.GetBit(&bit)) return UNPACK_INPUT_OVERRUN;
        count = high * 2 + bit;
        if (count == 0) {
            if (!in.GetNumber(&count)) return UNPACK_INPUT_OVERRUN;
            count += 2;
        }
        count += distance > 0xD00 ? 2 : 1;

        if (distance > pos) return UNPACK_LOOKBEHIND_OVERRUN;
        if (count > outSize - pos) return UNPACK_OUTPUT_OVERRUN;
        for (; count != 0; count--, pos++) out[pos] = out[pos - distance];
    }
}

}  // namespace

// Unpack `CompSize` bytes at `compDat` into `OutDat`. *outSize: in, the room there (0: no limit); out, the unpacked
// size. Returns UNPACK_OK or why it stopped.
s32 decompress_LZB(u8* compDat, u32 CompSize, u8* OutDat, u32* outSize, void* wrkmem) {
    BitReader in = {compDat, CompSize, 0, 0, 0};
    u32 size = 0;
    s32 result = Unpack(in, OutDat, *outSize != 0 ? *outSize : 0xFFFFFFFFu, &size);
    *outSize = size;
    return result;
}
