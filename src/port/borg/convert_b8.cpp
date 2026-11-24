// PORT (A3 D7): Borg type 8, pictures (docs/formats/borg8-image.md).
//
// N64 file: a 16-byte Borg8Data (u16 format, Width, Height, unk06; u32 palette, u32 offset: offsets from the
// start of the data), then the palette (CI8: 256 x u16, CI4: 16 x u16) and the pixels, padded to 8 bytes.
// In the ROM the palette is at 16 and the pixels follow it (or are at 16); a non-palette picture's palette
// slot holds 16 too (borg8_func_a sets it to NULL).
// PC data: the 24-byte Borg8Data (two 8-byte pointers), then the rest of the file as it is. Fast3D reads
// palettes and pixels in N64 byte order, and the game's own reads of the pixels (font widths, sky colours)
// compare whole pixels or read bytes, so they don't depend on the byte order either. The two offsets move
// by 8 (the bigger header).
//
// HD pictures (Borg8_PortScale, borg8.h): the word at 0x06 is k (2-8) and the pixels are Width x k by Height x k.
// The ROM's pictures all have 0 there. An HD picture is 8, 16 or 32 bits a pixel (no 4-bit ones: a pixel must have
// its own bytes) and at most 4096 pixels wide (the texture image command's width).

#include <cstdio>
#include <cstring>
#include "borg/borg8.h"
#include "port/borg/converters.h"
#include "port/rom_records.h"

namespace {

constexpr size_t kN64Header = 16;
constexpr size_t kMove = sizeof(Borg8Data) - kN64Header;   // 8 on PC

// Bits per pixel of each format (0: not a format).
u32 Bits(u16 format) {
    switch (format) {
        case BORG8_RBGA32: return 32;
        case BORG8_RGBA16: case BORG8_IA16: return 16;
        case BORG8_CI8: case BORG8_IA8: case BORG8_I8: return 8;
        case BORG8_CI4: case BORG8_IA4: case BORG8_I4: return 4;
        default: return 0;
    }
}

u32 PaletteBytes(u16 format) {
    return format == BORG8_CI8 ? 256 * 2 : format == BORG8_CI4 ? 16 * 2 : 0;
}

size_t PcSize(const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    if (n64Size < kN64Header) {
        snprintf(why, whyLen, "%zu bytes (shorter than the 16-byte header)", n64Size);
        return 0;
    }
    u16 format = Port_ReadBe16(n64), w = Port_ReadBe16(n64 + 2), h = Port_ReadBe16(n64 + 4);
    u32 pal = Port_ReadBe32(n64 + 8), off = Port_ReadBe32(n64 + 12);
    u32 bits = Bits(format);
    if (bits == 0) {
        snprintf(why, whyLen, "format %u (not a picture format)", format);
        return 0;
    }
    if (w == 0 || h == 0) {
        snprintf(why, whyLen, "a %ux%u picture", w, h);
        return 0;
    }
    u16 k = Port_ReadBe16(n64 + 6);
    if (k > kBorg8MaxPortScale) {
        snprintf(why, whyLen, "an HD factor of %u (2 to %d, or 0 for an ordinary picture)", k, kBorg8MaxPortScale);
        return 0;
    }
    if (k < 2) k = 1;
    if (k > 1 && bits == 4) {
        snprintf(why, whyLen, "an HD picture (factor %u) in a 4-bit format (%u): 8, 16 or 32 bits a pixel only", k, format);
        return 0;
    }
    if (k > 1 && (u32)w * k > 4096) {
        snprintf(why, whyLen, "an HD picture %u pixels wide (%u x %u): 4096 at most", (u32)w * k, w, k);
        return 0;
    }
    u64 pixels = ((u64)w * k * h * k * bits + 7) / 8;
    if (off < kN64Header || off + pixels > n64Size) {
        snprintf(why, whyLen, "its %llu bytes of pixels at 0x%X don't fit in the file's %zu bytes",
                 (unsigned long long)pixels, off, n64Size);
        return 0;
    }
    u32 palBytes = PaletteBytes(format);
    if (palBytes && (pal < kN64Header || (u64)pal + palBytes > n64Size)) {
        snprintf(why, whyLen, "its palette at 0x%X doesn't fit in the file's %zu bytes", pal, n64Size);
        return 0;
    }
    return sizeof(Borg8Data) + (n64Size - kN64Header);
}

bool Convert(u8* out, size_t outSize, const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    if (PcSize(n64, n64Size, why, whyLen) != outSize) return false;
    Borg8Data* d = (Borg8Data*)out;
    d->format = Port_ReadBe16(n64);
    d->Width = Port_ReadBe16(n64 + 2);
    d->Height = Port_ReadBe16(n64 + 4);
    d->unk06 = Port_ReadBe16(n64 + 6);
    // offsets from the start of the data (borg8_func_a adds &dat), moved past the bigger header
    d->palette = (u16*)(uintptr_t)(Port_ReadBe32(n64 + 8) + kMove);
    d->offset = (void*)(uintptr_t)(Port_ReadBe32(n64 + 12) + kMove);
    memcpy(out + sizeof(Borg8Data), n64 + kN64Header, n64Size - kN64Header);
    return true;
}

} // namespace

const PortBorgConverter kBorg8Converter = { "pictures", PcSize, Convert };
