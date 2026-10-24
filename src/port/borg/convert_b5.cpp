// PORT (A3 D16): Borg type 5, models (docs/formats/borg-models.md, type 5).
//
// N64 file (the data follows the header; offsets from the start of the data): a 0x44-byte Borg5Data (s32
// transformCount, borg4Count, borg2Count, borg1Count, aniTextureCount, instructionCount; u32 transforms, unused1c,
// unused20, borg3i (the camera's file number), borg4i, borg2i, borg1i (offsets of the light, geometry and texture
// file number lists), aniTextures, instructions, ParticleDat (offsets), ParticleCount); then the transforms
// (Borg5Transform, 64 bytes: u16 flag, u8 mtxOp, u8 tier; u32 links, the offset of `tier` transform numbers; u32
// unk8; u32 matrices; 12 floats), the lists, the instructions (u16 each) and the particle emitters (0xC0 bytes).
//
// PC data, laid out again: the 112-byte Borg5Data, the 80-byte transforms, then 8-byte slots for every transform's
// links and for the three file number lists (InitBorgScene replaces each number with a pointer in its own slot:
// on the N64 numbers and pointers shared 4-byte slots), the instructions (swapped), and the emitters (the same
// 0xC0 bytes, each field swapped by its size). The offsets point at the PC parts.
//
// In the ROM unused1c, unused20 and aniTextureCount are 0 in every model; the converter rejects them set (an
// animated texture holds a pointer and is "not implemented" in the game). Every model has a camera.

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <vector>
#include "borg/borg5.h"
#include "port/borg/converters.h"
#include "port/rom_records.h"

namespace {

constexpr size_t kN64Header = 0x44, kN64Transform = 64, kParticle = 0xC0;
static_assert(sizeof(Borg5_particle) == kParticle, "a particle emitter is 0xC0 bytes, as in the ROM");

struct Plan {
    u32 transforms, transformCount, counts[3], lists[3], instructions, instructionCount, particles, particleCount;
    std::vector<u32> tiers, links;   // each transform's link count and links offset
    size_t pcTransforms, pcLinks, pcLists[3], pcInstructions, pcParticles, pcSize;
};

bool Fits(u64 at, u64 bytes, size_t size) {
    return at >= kN64Header && at + bytes <= size;
}

bool Read(const u8* n64, size_t size, Plan* p, char* why, size_t whyLen) {
    if (size < kN64Header) {
        snprintf(why, whyLen, "%zu bytes (shorter than the 0x44-byte header)", size);
        return false;
    }
    s32 tc = (s32)Port_ReadBe32(n64), b4 = (s32)Port_ReadBe32(n64 + 4), b2 = (s32)Port_ReadBe32(n64 + 8);
    u32 b1 = Port_ReadBe32(n64 + 12);
    s32 at = (s32)Port_ReadBe32(n64 + 16);
    u32 ic = Port_ReadBe32(n64 + 20);
    p->transforms = Port_ReadBe32(n64 + 0x18);
    u32 unused1c = Port_ReadBe32(n64 + 0x1C), unused20 = Port_ReadBe32(n64 + 0x20);
    p->lists[0] = Port_ReadBe32(n64 + 0x28);   // lights
    p->lists[1] = Port_ReadBe32(n64 + 0x2C);   // geometry
    p->lists[2] = Port_ReadBe32(n64 + 0x30);   // textures
    p->instructions = Port_ReadBe32(n64 + 0x38);
    p->particles = Port_ReadBe32(n64 + 0x3C);
    p->particleCount = Port_ReadBe32(n64 + 0x40);
    if (tc < 0 || b4 < 0 || b2 < 0 || tc > 4096 || b4 > 4096 || b2 > 4096 || b1 > 4096 || ic > 1u << 20 ||
        p->particleCount > 4096) {
        snprintf(why, whyLen, "its counts (%d transforms, %d lights, %d geometry, %u textures, %u instructions)", tc, b4,
                 b2, b1, ic);
        return false;
    }
    if (unused1c || unused20 || at) {
        snprintf(why, whyLen, "unused1c, unused20 or animated textures are set (0 in every model in the ROM)");
        return false;
    }
    p->transformCount = (u32)tc;
    p->counts[0] = (u32)b4;
    p->counts[1] = (u32)b2;
    p->counts[2] = b1;
    p->instructionCount = ic;
    if (tc && !Fits(p->transforms, (u64)tc * kN64Transform, size)) {
        snprintf(why, whyLen, "its %d transforms at 0x%X don't fit", tc, p->transforms);
        return false;
    }
    size_t links = 0;
    for (u32 i = 0; i < p->transformCount; i++) {
        const u8* t = n64 + p->transforms + i * kN64Transform;
        u32 tier = t[3], lk = Port_ReadBe32(t + 4);
        if (tier && !Fits(lk, 4ull * tier, size)) {
            snprintf(why, whyLen, "transform %u's %u links at 0x%X don't fit", i, tier, lk);
            return false;
        }
        for (u32 j = 0; j < tier; j++)
            if (Port_ReadBe32(n64 + lk + 4 * j) >= p->transformCount) {
                snprintf(why, whyLen, "transform %u links to transform %u of %u", i, Port_ReadBe32(n64 + lk + 4 * j),
                         p->transformCount);
                return false;
            }
        p->tiers.push_back(tier);
        p->links.push_back(lk);
        links += tier;
    }
    static const char* const kList[3] = { "light", "geometry", "texture" };
    for (int l = 0; l < 3; l++)
        if (p->counts[l] && (!p->lists[l] || !Fits(p->lists[l], 4ull * p->counts[l], size))) {
            snprintf(why, whyLen, "its %u %s numbers at 0x%X don't fit", p->counts[l], kList[l], p->lists[l]);
            return false;
        }
    if (!Fits(p->instructions, 2ull * ic, size)) {
        snprintf(why, whyLen, "its %u instructions at 0x%X don't fit", ic, p->instructions);
        return false;
    }
    if (p->particleCount && !Fits(p->particles, (u64)p->particleCount * kParticle, size)) {
        snprintf(why, whyLen, "its %u particle emitters at 0x%X don't fit", p->particleCount, p->particles);
        return false;
    }
    p->pcTransforms = sizeof(Borg5Data);
    p->pcLinks = p->pcTransforms + (size_t)p->transformCount * sizeof(Borg5Transform);
    size_t at8 = p->pcLinks + links * sizeof(void*);
    for (int l = 0; l < 3; l++) {
        p->pcLists[l] = at8;
        at8 += (size_t)p->counts[l] * sizeof(void*);
    }
    p->pcInstructions = at8;
    p->pcParticles = (p->pcInstructions + 2 * (size_t)ic + 7) & ~(size_t)7;
    p->pcSize = p->pcParticles + (size_t)p->particleCount * kParticle;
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

// A particle emitter: the same 0xC0 bytes, each field in the PC's byte order.
void ConvertParticle(u8* out, const u8* in) {
    for (int i = 0; i < 8; i++) {   // locator0 .. flagE: eight 16-bit fields
        u16 v = Port_ReadBe16(in + 2 * i);
        memcpy(out + 2 * i, &v, 2);
    }
    u32 w = Port_ReadBe32(in + 16);   // emmiSpeed
    memcpy(out + 16, &w, 4);
    for (int i = 0; i < 4; i++) {   // spawnEvery, unk16, texture, count
        u16 v = Port_ReadBe16(in + 20 + 2 * i);
        memcpy(out + 20 + 2 * i, &v, 2);
    }
    for (int i = 0; i < 33; i++) {   // pos .. scaleValC: floats, and unk40 (u32)
        w = Port_ReadBe32(in + 28 + 4 * i);
        memcpy(out + 28 + 4 * i, &w, 4);
    }
    memcpy(out + 160, in + 160, 32);   // colRandLo, colRandHi, colBlend (bytes), unkAc
}

bool Convert(u8* out, size_t outSize, const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    Plan p;
    if (!Read(n64, n64Size, &p, why, whyLen) || p.pcSize != outSize) return false;
    static_assert(offsetof(Borg5_particle, emmiSpeed) == 16 && offsetof(Borg5_particle, spawnEvery) == 20 &&
                      offsetof(Borg5_particle, pos) == 28 && offsetof(Borg5_particle, colRandLo) == 160,
                  "the particle fields are where ConvertParticle swaps them");
    Borg5Data* d = (Borg5Data*)out;
    d->transformCount = (s32)p.transformCount;
    d->borg4Count = (s32)p.counts[0];
    d->borg2Count = (int)p.counts[1];
    d->borg1Count = p.counts[2];
    d->aniTextureCount = 0;
    d->instructionCount = p.instructionCount;
    // offsets from the data (borg5_func_a adds its address to the ones that are set)
    d->transforms = p.transformCount ? (Borg5Transform*)(uintptr_t)p.pcTransforms : nullptr;
    d->unused1c = 0;
    d->unused20 = nullptr;
    d->borg3i = (s32)Port_ReadBe32(n64 + 0x24);   // the camera's file number (-1: none)
    d->borg4i = p.counts[0] ? (s32*)(uintptr_t)p.pcLists[0] : nullptr;
    d->borg2i = p.counts[1] ? (s32*)(uintptr_t)p.pcLists[1] : nullptr;
    d->borg1i = p.counts[2] ? (s32*)(uintptr_t)p.pcLists[2] : nullptr;
    d->aniTextures = nullptr;
    d->instructions = (u16*)(uintptr_t)p.pcInstructions;
    d->ParticleDat = (Borg5_particle*)(uintptr_t)p.pcParticles;
    d->ParticleCount = p.particleCount;

    Borg5Transform* transforms = (Borg5Transform*)(out + p.pcTransforms);
    uintptr_t* link = (uintptr_t*)(out + p.pcLinks);
    for (u32 i = 0; i < p.transformCount; i++) {
        const u8* t = n64 + p.transforms + i * kN64Transform;
        Borg5Transform& T = transforms[i];
        T.flag = Port_ReadBe16(t);
        T.mtxOp = t[2];
        T.tier = t[3];
        T.links = (Borg5Transform**)(uintptr_t)((u8*)link - out);   // an offset, like the others
        T.unk0x8 = Port_ReadBe32(t + 8);
        T.matrices = nullptr;   // 0 in the file: InitBorgScene sets it
        T.rot = { ReadBeF32(t + 16), ReadBeF32(t + 20), ReadBeF32(t + 24) };
        T.pos = { ReadBeF32(t + 28), ReadBeF32(t + 32), ReadBeF32(t + 36) };
        T.scale = { ReadBeF32(t + 40), ReadBeF32(t + 44), ReadBeF32(t + 48) };
        T.pivot = { ReadBeF32(t + 52), ReadBeF32(t + 56), ReadBeF32(t + 60) };
        for (u32 j = 0; j < p.tiers[i]; j++) *link++ = Port_ReadBe32(n64 + p.links[i] + 4 * j);   // transform numbers
    }
    for (int l = 0; l < 3; l++) {
        uintptr_t* slot = (uintptr_t*)(out + p.pcLists[l]);
        for (u32 k = 0; k < p.counts[l]; k++) slot[k] = Port_ReadBe32(n64 + p.lists[l] + 4 * k);   // file numbers
    }
    u16* inst = (u16*)(out + p.pcInstructions);
    for (u32 k = 0; k < p.instructionCount; k++) inst[k] = Port_ReadBe16(n64 + p.instructions + 2 * k);
    for (u32 k = 0; k < p.particleCount; k++)
        ConvertParticle(out + p.pcParticles + k * kParticle, n64 + p.particles + k * kParticle);
    return true;
}

} // namespace

const PortBorgConverter kBorg5Converter = { "models", PcSize, Convert };
