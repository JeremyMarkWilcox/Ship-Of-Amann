// PORT (A3 D15): Borg type 2, geometry (docs/formats/borg-models.md, type 2).
//
// N64 file (offsets from the start of the data): a 0x50-byte Borg2Data (alpha, dsplistcount, scale, pos, rot,
// locator, hidden; u32 dsplists, vertlist, vertlist2 offsets; u32 vertcount; u32 unk0x3c and materials offsets;
// 3 unknown words), the vertices of segment 0xE (vertlist, up to vertlist2), the vertices of segment 0xA (vertlist2,
// vertcount of them), the display lists, the table of display list offsets, and one 20-byte material per list.
//
// PC data: the 112-byte Borg2Data, both vertex lists (Vtx, 24 bytes with GBI_FLOATS (N7a): the position as three
// floats, the three other 16-bit fields swapped, the 4 colour or normal bytes kept; a G_VTX's byte offset into its
// segment is rescaled from 16-byte to PC-sized vertices), the display list table (8-byte entries), the display lists (Gfx, 16 bytes: F3DEX2 encoding
// kept, each word widened), the materials (u32 flags and 4 floats, swapped). The offsets point at the PC parts.
//
// The ROM's display lists use only G_VTX, G_MODIFYVTX, G_CULLDL, G_TRI1, G_TRI2 and G_ENDDL, and every G_VTX
// address is in segment 0xA or 0xE. Fast3D treats an address as segmented only when bit 0 is set (libultraship's
// marking; the offset mask drops it), so those addresses get `| 1`. Any other command, a G_VTX outside those two
// lists, or unk0x3c set (in no file; the lines in borg2_func_a and InitBorgScene that would use it are unreachable)
// is rejected.

#include <cstdio>
#include <cstring>
#include <vector>
#include "borg/borg2.h"
#include "port/borg/converters.h"
#include "port/rom_records.h"

namespace {

constexpr size_t kN64Header = 0x50, kN64Vtx = 16, kN64Gfx = 8, kN64Material = 0x14;
static_assert(sizeof(Vtx) == 24 && sizeof(Gfx) == 16 && sizeof(Borg2Struct) == 0x14, "PC Vtx (GBI_FLOATS), Gfx and material sizes");

constexpr u8 kVtx = 0x01, kModifyVtx = 0x02, kCullDl = 0x03, kTri1 = 0x05, kTri2 = 0x06, kEndDl = 0xDF;

struct Plan {
    u32 count, dsplists, vertlist, vertlist2, vertcount, materials;
    u32 vtx1, vtx2;                  // vertices in each list
    std::vector<u32> lists, sizes;   // each display list's offset and command count
    size_t pcVtx1, pcVtx2, pcTable, pcLists, pcMaterials, pcSize;
};

bool Read(const u8* n64, size_t size, Plan* p, char* why, size_t whyLen) {
    if (size < kN64Header) {
        snprintf(why, whyLen, "%zu bytes (shorter than the 0x50-byte header)", size);
        return false;
    }
    s32 count = (s32)Port_ReadBe32(n64 + 0x04);
    p->dsplists = Port_ReadBe32(n64 + 0x2C);
    p->vertlist = Port_ReadBe32(n64 + 0x30);
    p->vertlist2 = Port_ReadBe32(n64 + 0x34);
    p->vertcount = Port_ReadBe32(n64 + 0x38);
    u32 unk3c = Port_ReadBe32(n64 + 0x3C);
    p->materials = Port_ReadBe32(n64 + 0x40);
    if (count < 0 || count > 4096) {
        snprintf(why, whyLen, "%d display lists", count);
        return false;
    }
    p->count = (u32)count;
    if (unk3c != 0) {
        snprintf(why, whyLen, "unk0x3c is set (0x%X; in no file of the ROM, not converted)", unk3c);
        return false;
    }
    // the two vertex lists: segment 0xE from vertlist up to vertlist2, segment 0xA vertcount from vertlist2
    if (p->vertlist < kN64Header || p->vertlist2 < p->vertlist || (p->vertlist2 - p->vertlist) % kN64Vtx ||
        (u64)p->vertlist2 + (u64)p->vertcount * kN64Vtx > size) {
        snprintf(why, whyLen, "its vertex lists (0x%X, 0x%X, %u vertices) don't fit", p->vertlist, p->vertlist2,
                 p->vertcount);
        return false;
    }
    p->vtx1 = (p->vertlist2 - p->vertlist) / kN64Vtx;
    p->vtx2 = p->vertcount;
    if (p->count && ((u64)p->dsplists + 4ull * p->count > size || p->dsplists < kN64Header)) {
        snprintf(why, whyLen, "its display list table at 0x%X doesn't fit", p->dsplists);
        return false;
    }
    if (p->count && ((u64)p->materials + (u64)p->count * kN64Material > size || p->materials < kN64Header)) {
        snprintf(why, whyLen, "its materials at 0x%X don't fit", p->materials);
        return false;
    }
    size_t commands = 0;
    for (u32 i = 0; i < p->count; i++) {
        u32 at = Port_ReadBe32(n64 + p->dsplists + 4 * i), n = 0;
        if (at < kN64Header || (at & 7)) {
            snprintf(why, whyLen, "display list %u at 0x%X", i, at);
            return false;
        }
        for (;; n++) {
            u64 cmd = (u64)at + (u64)n * kN64Gfx;
            if (cmd + kN64Gfx > size) {
                snprintf(why, whyLen, "display list %u doesn't end inside the file", i);
                return false;
            }
            u32 w0 = Port_ReadBe32(n64 + cmd), w1 = Port_ReadBe32(n64 + cmd + 4);
            u8 op = (u8)(w0 >> 24);
            if (op == kEndDl) break;
            if (op == kVtx) {
                u32 seg = w1 >> 24, off = w1 & 0xFFFFFF, num = (w0 >> 12) & 0xFF;
                u32 have = seg == 0xE ? p->vtx1 : seg == 0xA ? p->vtx2 : 0;
                if ((seg != 0xE && seg != 0xA) || (off % kN64Vtx) || off / kN64Vtx + num > have) {
                    snprintf(why, whyLen, "display list %u loads %u vertices from 0x%08X (outside segments 0xA, 0xE)", i,
                             num, w1);
                    return false;
                }
            } else if (op != kModifyVtx && op != kCullDl && op != kTri1 && op != kTri2) {
                snprintf(why, whyLen, "display list %u has command 0x%02X (not converted)", i, op);
                return false;
            }
        }
        p->lists.push_back(at);
        p->sizes.push_back(n + 1);
        commands += n + 1;
    }
    p->pcVtx1 = sizeof(Borg2Data);
    p->pcVtx2 = p->pcVtx1 + (size_t)p->vtx1 * sizeof(Vtx);
    p->pcTable = p->pcVtx2 + (size_t)p->vtx2 * sizeof(Vtx);
    p->pcLists = p->pcTable + (size_t)p->count * sizeof(Gfx*);
    p->pcMaterials = p->pcLists + commands * sizeof(Gfx);
    p->pcSize = p->pcMaterials + (size_t)p->count * sizeof(Borg2Struct);
    return true;
}

size_t PcSize(const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    Plan p;
    return Read(n64, n64Size, &p, why, whyLen) ? p.pcSize : 0;
}

float ReadBeF32(const u8* p) {
    u32 bits = Port_ReadBe32(p);
    float f;
    memcpy(&f, &bits, 4);
    return f;
}

void ConvertVertices(Vtx* out, const u8* n64, u32 count) {
    for (u32 i = 0; i < count; i++) {
        const u8* v = n64 + i * kN64Vtx;
        for (int k = 0; k < 3; k++) out[i].v.ob[k] = (float)(s16)Port_ReadBe16(v + 2 * k);   // ob[3]: floats (GBI_FLOATS)
        out[i].v.flag = Port_ReadBe16(v + 6);
        out[i].v.tc[0] = (s16)Port_ReadBe16(v + 8);
        out[i].v.tc[1] = (s16)Port_ReadBe16(v + 10);
        memcpy(out[i].v.cn, v + 12, 4);                                                      // cn[4] / n[3] + a
    }
}

// A G_VTX's segment address with its byte offset rescaled to PC-sized vertices (the N64's are 16 bytes), marked for
// Fast3D (bit 0).
uintptr_t PcVertexAddress(u32 w1) {
    u32 offset = (w1 & 0x00FFFFFF) / kN64Vtx * (u32)sizeof(Vtx);
    return (uintptr_t)((w1 & 0xFF000000u) | offset | 1u);
}

bool Convert(u8* out, size_t outSize, const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    Plan p;
    if (!Read(n64, n64Size, &p, why, whyLen) || p.pcSize != outSize) return false;
    Borg2Data* d = (Borg2Data*)out;
    d->alpha = ReadBeF32(n64);
    d->dsplistcount = (int)p.count;
    d->scale = ReadBeF32(n64 + 0x08);
    d->pos = { ReadBeF32(n64 + 0x0C), ReadBeF32(n64 + 0x10), ReadBeF32(n64 + 0x14) };
    d->rot = { ReadBeF32(n64 + 0x18), ReadBeF32(n64 + 0x1C), ReadBeF32(n64 + 0x20) };
    memcpy(&d->locator, n64 + 0x24, 4);
    d->hidden = Port_ReadBe32(n64 + 0x28);
    // offsets from the data (borg2_func_a adds its address)
    d->dsplists = (Gfx**)(uintptr_t)p.pcTable;
    d->vertlist = (Vtx*)(uintptr_t)p.pcVtx1;
    d->vertlist2 = (Vtx*)(uintptr_t)p.pcVtx2;
    d->vertcount = p.vertcount;
    d->unk0x3c = nullptr;
    d->materials = (Borg2Struct*)(uintptr_t)p.pcMaterials;
    d->unk0x44 = Port_ReadBe32(n64 + 0x44);
    d->unk0x48 = Port_ReadBe32(n64 + 0x48);
    d->unk0x4c = Port_ReadBe32(n64 + 0x4C);

    ConvertVertices((Vtx*)(out + p.pcVtx1), n64 + p.vertlist, p.vtx1);
    ConvertVertices((Vtx*)(out + p.pcVtx2), n64 + p.vertlist2, p.vtx2);

    uintptr_t* table = (uintptr_t*)(out + p.pcTable);
    Gfx* gfx = (Gfx*)(out + p.pcLists);
    size_t at = 0;
    for (u32 i = 0; i < p.count; i++) {
        table[i] = p.pcLists + at * sizeof(Gfx);   // an offset, like the others
        for (u32 c = 0; c < p.sizes[i]; c++, at++) {
            const u8* cmd = n64 + p.lists[i] + c * kN64Gfx;
            u32 w0 = Port_ReadBe32(cmd), w1 = Port_ReadBe32(cmd + 4);
            gfx[at].words.w0 = w0;
            // a vertex load's segment address, marked for Fast3D (bit 0); everything else as it is
            gfx[at].words.w1 = (w0 >> 24) == kVtx ? PcVertexAddress(w1) : (uintptr_t)w1;
        }
    }
    Borg2Struct* mats = (Borg2Struct*)(out + p.pcMaterials);
    for (u32 i = 0; i < p.count; i++) {
        const u8* m = n64 + p.materials + i * kN64Material;
        mats[i].flags = Port_ReadBe32(m);
        mats[i].tint = { ReadBeF32(m + 4), ReadBeF32(m + 8), ReadBeF32(m + 12), ReadBeF32(m + 16) };
    }
    return true;
}

} // namespace

const PortBorgConverter kBorg2Converter = { "geometry", PcSize, Convert };
