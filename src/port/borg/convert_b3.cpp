// PORT (A3 D12): Borg type 3, cameras (camera perspective; docs/formats/borg-models.md).
//
// N64 file (the data follows the header): a 32-byte Borg3Data (f32 unk0, fovy, nearplane, farplane, unk10, aspect;
// u32 viewportP, an offset from the start of the data; u32 mtx_, 0: borg3_func_a sets it to NULL), then the
// viewport (Vp: s16 vscale[4], vtrans[4]). In the ROM all 5 files are 48 bytes with the viewport at 0x20.
// PC data: the 40-byte Borg3Data (two 8-byte pointers), then the viewport with its eight s16 swapped (the game
// writes them on the CPU, and libultraship reads a Vp's fields natively). The offset moves by 8.

#include <cstdio>
#include <cstring>
#include "borg/borg3.h"
#include "port/borg/converters.h"
#include "port/rom_records.h"

namespace {

constexpr size_t kN64Header = 32;
constexpr size_t kMove = sizeof(Borg3Data) - kN64Header;   // 8 on PC
static_assert(sizeof(Vp) == 16, "a viewport is 16 bytes, as in the ROM");

float ReadBeF32(const u8* p) {
    u32 bits = Port_ReadBe32(p);
    float f;
    memcpy(&f, &bits, 4);
    return f;
}

size_t PcSize(const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    if (n64Size < kN64Header) {
        snprintf(why, whyLen, "%zu bytes (shorter than the 32-byte header)", n64Size);
        return 0;
    }
    u32 vp = Port_ReadBe32(n64 + 24);
    if (vp < kN64Header || (u64)vp + sizeof(Vp) > n64Size || (vp & 7)) {
        snprintf(why, whyLen, "its viewport at 0x%X doesn't fit in the file's %zu bytes", vp, n64Size);
        return 0;
    }
    return sizeof(Borg3Data) + (n64Size - kN64Header);
}

bool Convert(u8* out, size_t outSize, const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    if (PcSize(n64, n64Size, why, whyLen) != outSize) return false;
    Borg3Data* d = (Borg3Data*)out;
    d->unk0 = ReadBeF32(n64);
    d->fovy = ReadBeF32(n64 + 4);
    d->nearplane = ReadBeF32(n64 + 8);
    d->farplane = ReadBeF32(n64 + 12);
    d->unk10 = ReadBeF32(n64 + 16);
    d->aspect = ReadBeF32(n64 + 20);
    u32 vp = Port_ReadBe32(n64 + 24);
    d->viewportP = (Vp*)(uintptr_t)(vp + kMove);   // an offset from the data: borg3_func_a adds &header->dat
    d->mtx_ = nullptr;
    memcpy(out + sizeof(Borg3Data), n64 + kN64Header, n64Size - kN64Header);
    Port_Swap16Array((u16*)(out + vp + kMove), sizeof(Vp) / 2);
    return true;
}

} // namespace

const PortBorgConverter kBorg3Converter = { "cameras", PcSize, Convert };
