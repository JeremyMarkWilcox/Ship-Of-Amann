// PORT (A3 D8): Borg type 1, textures (docs/formats/borg-models.md, type 1).
//
// N64 file: a 24-byte Borg1Data (u16 type, flag; u8 Width, Height, lods, move; u32 dList, bmp, pallette offsets
// from the start of the data; u32 unk14, always 0), then the pixels (every mipmap level, one after another) and
// the palette (CI8: 256 x u16, CI4: 16 x u16).
// PC data: the 40-byte Borg1Data (three 8-byte pointers), then the rest of the file. The offsets move by 16.
//
// The pixels are stored TMEM-interleaved: the game loads a texture with one LoadBlock and dxt 0, so the RDP
// doesn't swap the odd rows and the file has them swapped already (each 8 bytes' two 4-byte halves; for
// RGBA32 each 16 bytes' two 8-byte halves). Fast3D reads the bitmap in plain row order, so the converter
// un-swaps the odd rows of every mipmap level (sizes as the game's own GetBitmapSize and half give them).
// moveBitmap16/moveBitmap32 (src/borg/Anim.cpp) scroll plain rows to match. Bytes keep their N64 order
// (Fast3D reads pixels and palettes big-endian). No texture in the ROM has a display list (dList is 0).

#include <cstdio>
#include <cstring>
#include "borg/borg1.h"
#include "borg/n64Borg.h"
#include "port/borg/converters.h"
#include "port/rom_records.h"

namespace {

constexpr size_t kN64Header = 24;
constexpr size_t kMove = sizeof(Borg1Data) - kN64Header;   // 16 on PC

// Bytes per pixel as GetN64ImageDimension gives them (-1: 4 bits), or 0 for an unknown type.
s32 Depth(u16 type) {
    switch (type) {
        case B1_RGBA32: return 4;
        case B1_RGBA16: case B1_IA16: return 2;
        case B1_CI8: case B1_IA8: case B1_I8: return 1;
        case B1_CI4: case B1_IA4: case B1_I4: return -1;
        default: return 0;
    }
}

// A row's bytes in the file (at least 8: a TMEM word), as GetBitmapSize counts them.
u32 RowBytes(u32 w, s32 depth) {
    return (u32)GetBitmapSize(w, 1, depth);
}

// The size of all mipmap levels, as borganim_LoadTextureImage adds it up.
u64 PixelBytes(u32 w, u32 h, s32 depth, s32 lods) {
    u64 total = 0;
    for (s32 i = 0; i <= lods; i++) {
        total += (u64)GetBitmapSize(w, h, depth);
        w = half(w);
        h = half(h);
    }
    return total;
}

u32 PaletteBytes(u16 type) {
    return type == B1_CI8 ? 256 * 2 : type == B1_CI4 ? 16 * 2 : 0;
}

size_t PcSize(const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    if (n64Size < kN64Header) {
        snprintf(why, whyLen, "%zu bytes (shorter than the 24-byte header)", n64Size);
        return 0;
    }
    u16 type = Port_ReadBe16(n64);
    u32 w = n64[4], h = n64[5];
    s32 lods = (s8)n64[6];
    u32 dList = Port_ReadBe32(n64 + 8), bmp = Port_ReadBe32(n64 + 12), pal = Port_ReadBe32(n64 + 16);
    s32 depth = Depth(type);
    if (depth == 0) {
        snprintf(why, whyLen, "type %u (not a texture format)", type);
        return 0;
    }
    if (w == 0 || h == 0 || (w & (w - 1)) || (h & (h - 1)) || lods < 0) {
        snprintf(why, whyLen, "a %ux%u texture with %d mipmap levels (expected powers of two)", w, h, lods);
        return 0;
    }
    if (dList != 0) {
        snprintf(why, whyLen, "a display list at 0x%X (none in the ROM; the converter doesn't handle one)", dList);
        return 0;
    }
    u64 pixels = PixelBytes(w, h, depth, lods);
    if (bmp < kN64Header || bmp + pixels > n64Size) {
        snprintf(why, whyLen, "its %llu bytes of pixels at 0x%X don't fit in the file's %zu bytes",
                 (unsigned long long)pixels, bmp, n64Size);
        return 0;
    }
    u32 palBytes = PaletteBytes(type);
    if (palBytes && (pal < kN64Header || (u64)pal + palBytes > n64Size)) {
        snprintf(why, whyLen, "its palette at 0x%X doesn't fit in the file's %zu bytes", pal, n64Size);
        return 0;
    }
    return sizeof(Borg1Data) + (n64Size - kN64Header);
}

// Swap the two `half`-byte halves of each 2*half bytes of a row.
void SwapHalves(u8* row, u32 bytes, u32 half) {
    u8 tmp[8];
    for (u32 i = 0; i + 2 * half <= bytes; i += 2 * half) {
        memcpy(tmp, row + i, half);
        memcpy(row + i, row + i + half, half);
        memcpy(row + i + half, tmp, half);
    }
}

} // namespace

// Un-swap the odd rows of every mipmap level (TMEM order to plain row order). Doing it twice gives back the
// TMEM order, which the check uses to compare with the file.
void Port_TextureFromTmemOrder(u8* pixels, u16 type, u32 w, u32 h, s32 lods) {
    s32 depth = Depth(type);
    u32 halfBytes = type == B1_RGBA32 ? 8 : 4;
    for (s32 i = 0; i <= lods; i++) {
        u32 row = RowBytes(w, depth);
        for (u32 y = 1; y < h; y += 2) SwapHalves(pixels + y * row, row, halfBytes);
        pixels += GetBitmapSize(w, h, depth);
        w = half(w);
        h = half(h);
    }
}

namespace {

bool Convert(u8* out, size_t outSize, const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    if (PcSize(n64, n64Size, why, whyLen) != outSize) return false;
    Borg1Data* d = (Borg1Data*)out;
    d->type = Port_ReadBe16(n64);
    d->flag = Port_ReadBe16(n64 + 2);
    d->Width = n64[4];
    d->Height = n64[5];
    d->lods = n64[6];
    d->move = n64[7];
    u32 bmp = Port_ReadBe32(n64 + 12), pal = Port_ReadBe32(n64 + 16);
    // offsets from the start of the data (borg1_func_a adds the data's address to the ones that are set)
    d->dList = nullptr;
    d->bmp = (u8*)(uintptr_t)(bmp + kMove);
    d->pallette = pal ? (u16*)(uintptr_t)(pal + kMove) : nullptr;
    d->unk14 = Port_ReadBe32(n64 + 20);
    memcpy(out + sizeof(Borg1Data), n64 + kN64Header, n64Size - kN64Header);
    Port_TextureFromTmemOrder(out + bmp + kMove, d->type, d->Width, d->Height, (s8)d->lods);
    return true;
}

} // namespace

const PortBorgConverter kBorg1Converter = { "textures", PcSize, Convert };
