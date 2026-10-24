// PORT (A3 D14): Borg type 7, animated objects (docs/formats/borg-animation.md).
//
// N64 file (the data follows the header; offsets from the start of the data): a 12-byte Borg7Data (u32
// transformIndex; s32 subCount, firstSet), then subCount animation sets (Borg7Struct1, 12 bytes: u32 borg6, the
// animation's file number; u16 flag; s16 subSubCount; u32 p, the offset of its subSubCount branches), then the
// branches (Borg7Struct2, 4 bytes each, bytes only). In the ROM the branches follow the sets in order.
// PC data: the 16-byte Borg7Data (sub[] at 16), 16-byte sets (p is 8 bytes), then the branch bytes as they are;
// each p moves to its branches' PC place. borg7_func_a walks the sets as entry[1] from the start of the data,
// which still works on PC because a set is as big as the header (16 bytes: checked below).

#include <cstddef>
#include <cstdio>
#include <cstring>
#include "borg/borg7.h"
#include "port/borg/converters.h"
#include "port/rom_records.h"

namespace {

constexpr size_t kN64Header = 12, kN64Set = 12, kBranch = 4;
static_assert(sizeof(Borg7Struct1) == offsetof(Borg7Data, sub),
              "borg7_func_a walks the sets as entry[1] from the data: a set must be as big as the data header");
static_assert(sizeof(Borg7Struct2) == kBranch, "a branch is 4 bytes, as in the ROM");

struct Plan {
    u32 count, n64Branches;
    size_t pcBranches, pcSize;
};

bool Read(const u8* n64, size_t n64Size, Plan* p, char* why, size_t whyLen) {
    if (n64Size < kN64Header) {
        snprintf(why, whyLen, "%zu bytes (shorter than the 12-byte header)", n64Size);
        return false;
    }
    s32 count = (s32)Port_ReadBe32(n64 + 4), first = (s32)Port_ReadBe32(n64 + 8);
    if (count <= 0 || count > 1024 || kN64Header + (u64)count * kN64Set > n64Size) {
        snprintf(why, whyLen, "%d animation sets", count);
        return false;
    }
    if (first < 0 || first >= count) {
        snprintf(why, whyLen, "it starts with set %d of %d", first, count);
        return false;
    }
    p->count = (u32)count;
    p->n64Branches = kN64Header + p->count * kN64Set;
    for (u32 i = 0; i < p->count; i++) {
        const u8* s = n64 + kN64Header + i * kN64Set;
        s16 n = (s16)Port_ReadBe16(s + 6);
        u32 at = Port_ReadBe32(s + 8);
        if (n < 0 || at < p->n64Branches || (u64)at + (u64)n * kBranch > n64Size) {
            snprintf(why, whyLen, "set %u's %d branches at 0x%X are not after the sets inside the file", i, n, at);
            return false;
        }
    }
    p->pcBranches = offsetof(Borg7Data, sub) + p->count * sizeof(Borg7Struct1);
    p->pcSize = p->pcBranches + (n64Size - p->n64Branches);
    return true;
}

size_t PcSize(const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    Plan p;
    return Read(n64, n64Size, &p, why, whyLen) ? p.pcSize : 0;
}

bool Convert(u8* out, size_t outSize, const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    Plan p;
    if (!Read(n64, n64Size, &p, why, whyLen) || p.pcSize != outSize) return false;
    Borg7Data* d = (Borg7Data*)out;
    d->transformIndex = Port_ReadBe32(n64);
    d->subCount = (int)p.count;
    d->firstSet = (int)Port_ReadBe32(n64 + 8);
    for (u32 i = 0; i < p.count; i++) {
        const u8* s = n64 + kN64Header + i * kN64Set;
        Borg7Struct1& set = d->sub[i];
        set.borg6 = Port_ReadBe32(s);
        set.flag = Port_ReadBe16(s + 4);
        set.subSubCount = (s16)Port_ReadBe16(s + 6);
        // an offset from the data (borg7_func_a adds its address), moved to the branches' PC place
        set.p = (Borg7Struct2*)(uintptr_t)(Port_ReadBe32(s + 8) - p.n64Branches + p.pcBranches);
    }
    memcpy(out + p.pcBranches, n64 + p.n64Branches, n64Size - p.n64Branches);
    return true;
}

} // namespace

const PortBorgConverter kBorg7Converter = { "animated objects", PcSize, Convert };
