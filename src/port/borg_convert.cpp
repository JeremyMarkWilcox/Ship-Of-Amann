// PORT (A3 D6): the asset pipeline (see port/borg_convert.h).

#include "port/borg_convert.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "borg/borgHead.h"
#include "borg/n64Borg.h"
#include "engine/crash.h"
#include "engine/heapN64.h"
#include "port/borg/converters.h"
#include "port/rom_records.h"
#include "lib/stringN64.h"   // bzero
#include "port/mods.h"      // (E4)
#include "port/port_log.h"

#define FILENAME "./src/n64borg.cpp"   // the heap's records name the game's loader, as before

namespace {

const PortBorgConverter* const kConverters[kBorgTypes] = {
    nullptr,             // 0  no files
    &kBorg1Converter,    // 1  textures (D8)
    &kBorg2Converter,    // 2  geometry and display lists (D15)
    &kBorg3Converter,    // 3  cameras (D12)
    &kBorg4Converter,    // 4  lights (D6: the reference converter)
    &kBorg5Converter,    // 5  models (D16)
    &kBorg6Converter,    // 6  animations (D13)
    &kBorg7Converter,    // 7  animated objects (D14)
    &kBorg8Converter,    // 8  pictures (D7)
    &kBorg9Converter,    // 9  maps (D17)
    nullptr,             // 10 no files
    &kBorg11Converter,   // 11 samples (D9)
    &kBorg12Converter,   // 12 music (D10)
    &kBorg13Converter,   // 13 dialogue (D11)
    nullptr,             // 14 no files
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

// Unpack file `index` into a scratch allocation (freed by the caller); *n64Size: its size. A mod's version of the
// file (port/mods.h) is used instead of the ROM's when one is installed.
// `fromMod`: set to whether a mod's file was used; `useMods` false: the ROM's own, always.
static u8* Unpack(s32 index, const BorgListing* listing, u32 line, size_t* n64Size, bool* fromMod = nullptr,
                  bool useMods = true) {
    std::vector<u8> mod;
    if (fromMod) *fromMod = false;
    if (useMods && Port_ModBorgFile(index, listing->Type, &mod)) {
        if (fromMod) *fromMod = true;
        u8* n64 = (u8*)HALLOC(mod.size(), line);
        memcpy(n64, mod.data(), mod.size());
        *n64Size = mod.size();
        return n64;
    }
    u8* n64 = (u8*)HALLOC(listing->uncompressed, line);
    decompressBorg((u8*)borgFilesPointer + listing->Offset, listing->compressed, n64, listing->uncompressed,
                   listing->Compression);
    *n64Size = (size_t)listing->uncompressed;
    return n64;
}

// PORT (Jeremy's crash 2026-12-14-182047: a mod rebuilt while the game ran, the archive's index stale): a mod's
// file the converter can't take is logged once and the game's own is used, rather than stopping the game. A
// picture only a mod has (PORT_PICTURE_FIRST and up: no ROM file behind it) still stops it.
static bool RomFallback(s32 index, bool fromMod, const char* why) {
    if (!fromMod || index >= PORT_PICTURE_FIRST) return false;
    static std::vector<s32> logged;
    bool seen = false;
    for (s32 i : logged) seen = seen || i == index;
    if (!seen) {
        logged.push_back(index);
        Port_Log("mods: Borg file %d from a mod can't be used (%s): the game's own instead", index, why);
    }
    return true;
}

size_t Port_BorgDataSize(s32 index, const BorgListing* listing) {
    const PortBorgConverter* conv = ConverterFor(listing);
    if (!conv) Reject(index, listing->Type, "no converter", "a Borg type without a converter");
    size_t n64Size;
    bool fromMod;
    u8* n64 = Unpack(index, listing, __LINE__, &n64Size, &fromMod);
    char why[160] = "";
    size_t size = conv->pcSize(n64, n64Size, why, sizeof why);
    HFREE(n64, __LINE__);
    if (size == 0 && RomFallback(index, fromMod, why)) {
        n64 = Unpack(index, listing, __LINE__, &n64Size, nullptr, false);
        size = conv->pcSize(n64, n64Size, why, sizeof why);
        HFREE(n64, __LINE__);
    }
    if (size == 0) Reject(index, listing->Type, conv->name, why);
    return size;
}

u8* Port_LoadBorgFile(s32 index, const BorgListing* listing, size_t headerBytes, u32 line) {
    const PortBorgConverter* conv = ConverterFor(listing);
    if (!conv) {
        // (A3 D18) every type with files has a converter; the others (0, 10, 14) have no files in the ROM. Loading
        // one would put N64-layout data in front of the game's func_a, so it stops here instead.
        Reject(index, listing->Type, "no converter", "a Borg type without a converter (types 0, 10 and 14 have no files)");
    }
    size_t n64Size;
    bool fromMod;
    u8* n64 = Unpack(index, listing, line, &n64Size, &fromMod);
    char why[160] = "";
    size_t dataSize = conv->pcSize(n64, n64Size, why, sizeof why);
    if (dataSize == 0 && RomFallback(index, fromMod, why)) {   // PORT: the game's own picture instead
        HFREE(n64, line);
        n64 = Unpack(index, listing, line, &n64Size, nullptr, false);
        dataSize = conv->pcSize(n64, n64Size, why, sizeof why);
    }
    if (dataSize == 0) {
        HFREE(n64, line);
        Reject(index, listing->Type, conv->name, why);
    }
    size_t size = headerBytes + dataSize;
    u8* block = (u8*)HALLOC(size, line);
    bzero(block, size);
    bool ok = conv->convert(block + headerBytes, dataSize, n64, n64Size, why, sizeof why);
    HFREE(n64, line);
    if (!ok) {
        HFREE(block, line);
        Reject(index, listing->Type, conv->name, why);
    }
    return block;
}
