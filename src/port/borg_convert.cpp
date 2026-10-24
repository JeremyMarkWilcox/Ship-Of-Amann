// PORT (A3 D6): the asset pipeline (see port/borg_convert.h).

#include "port/borg_convert.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "borg/borgHead.h"
#include "borg/n64Borg.h"
#include "engine/crash.h"
#include "engine/heapN64.h"
#include "port/borg/converters.h"
#include "port/rom_records.h"
#include "lib/stringN64.h"   // bzero

#define FILENAME "./src/n64borg.cpp"   // the heap's records name the game's loader, as before

namespace {

const PortBorgConverter* const kConverters[kBorgTypes] = {
    nullptr,             // 0  unused (no files)
    &kBorg1Converter,    // 1  textures (D8)
    nullptr,             // 2  geometry and display lists (D16)
    &kBorg3Converter,    // 3  cameras (D12)
    &kBorg4Converter,    // 4  lights (D6: the reference converter)
    nullptr,             // 5  models (D15)
    &kBorg6Converter,    // 6  animations (D13)
    &kBorg7Converter,    // 7  animated objects (D14)
    &kBorg8Converter,    // 8  pictures (D7)
    nullptr,             // 9  maps (D17)
    nullptr,             // 10 unused (no files)
    &kBorg11Converter,   // 11 samples (D9)
    &kBorg12Converter,   // 12 music (D10)
    &kBorg13Converter,   // 13 dialogue (D11)
    nullptr,             // 14 unused (no files)
};

[[noreturn]] void Reject(s32 index, s32 type, const char* name, const char* why) {
    char cause[256];
    snprintf(cause, sizeof cause, "Borg file %d (type %d, %s) has an unexpected shape: %s", index, type, name, why);
    CRASH("port/borg_convert.cpp", cause);
    abort();   // CRASH does not return
}

const PortBorgConverter* ConverterFor(const BorgListing* listing) {
    return (listing->Type >= 0 && listing->Type < kBorgTypes) ? kConverters[listing->Type] : nullptr;
}

} // namespace

const PortBorgConverter* Port_BorgConverter(int type) {
    return (type >= 0 && type < kBorgTypes) ? kConverters[type] : nullptr;
}

void Port_SwapBorgListing(BorgListing* l) {
    l->Type = (s16)Port_Swap16((u16)l->Type);
    l->Compression = (s16)Port_Swap16((u16)l->Compression);
    l->compressed = (s32)Port_Swap32((u32)l->compressed);
    l->uncompressed = (s32)Port_Swap32((u32)l->uncompressed);
    l->Offset = (s32)Port_Swap32((u32)l->Offset);
}

// Unpack file `index` into a scratch allocation (freed by the caller).
static u8* Unpack(const BorgListing* listing, u32 line) {
    u8* n64 = (u8*)HALLOC(listing->uncompressed, line);
    decompressBorg((u8*)borgFilesPointer + listing->Offset, listing->compressed, n64, listing->uncompressed,
                   listing->Compression);
    return n64;
}

size_t Port_BorgDataSize(s32 index, const BorgListing* listing) {
    const PortBorgConverter* conv = ConverterFor(listing);
    if (!conv) return (size_t)listing->uncompressed;
    u8* n64 = Unpack(listing, __LINE__);
    char why[160] = "";
    size_t size = conv->pcSize(n64, listing->uncompressed, why, sizeof why);
    HFREE(n64, __LINE__);
    if (size == 0) Reject(index, listing->Type, conv->name, why);
    return size;
}

u8* Port_LoadBorgFile(s32 index, const BorgListing* listing, size_t headerBytes, u32 line) {
    const PortBorgConverter* conv = ConverterFor(listing);
    if (!conv) {
        // not converted yet: the N64 layout, unpacked straight into place (as before D6)
        size_t size = headerBytes + listing->uncompressed;
        u8* block = (u8*)HALLOC(size, line);
        bzero(block, size);
        decompressBorg((u8*)borgFilesPointer + listing->Offset, listing->compressed, block + headerBytes,
                       listing->uncompressed, listing->Compression);
        return block;
    }
    u8* n64 = Unpack(listing, line);
    char why[160] = "";
    size_t dataSize = conv->pcSize(n64, listing->uncompressed, why, sizeof why);
    if (dataSize == 0) {
        HFREE(n64, line);
        Reject(index, listing->Type, conv->name, why);
    }
    size_t size = headerBytes + dataSize;
    u8* block = (u8*)HALLOC(size, line);
    bzero(block, size);
    bool ok = conv->convert(block + headerBytes, dataSize, n64, listing->uncompressed, why, sizeof why);
    HFREE(n64, line);
    if (!ok) {
        HFREE(block, line);
        Reject(index, listing->Type, conv->name, why);
    }
    return block;
}
