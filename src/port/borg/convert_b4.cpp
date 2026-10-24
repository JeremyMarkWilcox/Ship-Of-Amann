// PORT (A3 D6): Borg type 4, lights. The reference converter: the smallest type, and the first to go through
// the asset pipeline.
//
// N64 file (24 bytes): f32 unk0, red, green, blue; u32 l (always 0 in the ROM: InitBorgScene sets it to the
// scene's Light); u8 unk14[4] (left-over bytes, kept as they are).
// PC data: Borg4Data (32 bytes: the pointer is 8 bytes, then padding).

#include <cstdio>
#include <cstring>
#include "borg/borg4.h"
#include "port/borg/converters.h"
#include "port/rom_records.h"

namespace {

constexpr size_t kN64Size = 24;

float ReadBeF32(const u8* p) {
    u32 bits = Port_ReadBe32(p);
    float f;
    memcpy(&f, &bits, 4);
    return f;
}

size_t PcSize(const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    if (n64Size != kN64Size) {
        snprintf(why, whyLen, "%zu bytes (a light is %zu)", n64Size, kN64Size);
        return 0;
    }
    if (Port_ReadBe32(n64 + 16) != 0) {
        snprintf(why, whyLen, "its Light pointer slot holds 0x%08X (always 0 in the ROM)", Port_ReadBe32(n64 + 16));
        return 0;
    }
    return sizeof(Borg4Data);
}

bool Convert(u8* out, size_t outSize, const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    if (PcSize(n64, n64Size, why, whyLen) != outSize) return false;
    Borg4Data* light = (Borg4Data*)out;
    light->unk0 = ReadBeF32(n64 + 0);
    light->red = ReadBeF32(n64 + 4);
    light->green = ReadBeF32(n64 + 8);
    light->blue = ReadBeF32(n64 + 12);
    light->l = nullptr;
    memcpy(light->unk14, n64 + 20, 4);
    return true;
}

} // namespace

const PortBorgConverter kBorg4Converter = { "lights", PcSize, Convert };
