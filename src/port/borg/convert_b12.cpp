// PORT (A3 D10): Borg type 12, music (docs/formats/borg-audio.md).
//
// N64 file (offsets from the start of the data):
//   0x00 Borg12Data (32 bytes): u32 instruments (offset), u32 unk4 (0), then Borg12Sub: u32 channelCount,
//        instrument_count, dataSize, byteIndex; u32 ptr0x18 (offset), u32 channelDat (offset)
//   0x20 instrument_count x dcmStruct2 (16 bytes: u32 instrumentDat (0, set at load), sampleStart, sampleEnd,
//        u8 loops[4])
//   then the channel data (dataSize bytes; the music player reads it byte by byte, so it is copied as is),
//   then the instrument list (instrument_count x u32 Borg 11 file numbers), aligned to 4, padded to 8.
// PC data: the 48-byte Borg12Data, the 24-byte dcmStruct2s, the channel data, then the instrument list as 8-byte
// slots (each holds its file number until borg12_func_a replaces it with the loaded instrument's header: on the
// N64 the 4-byte numbers and 4-byte pointers shared one u32 array). The three offsets point at the PC parts.

#include <cstdio>
#include <cstring>
#include "audio/SFX.h"
#include "borg/borg12.h"
#include "port/borg/converters.h"
#include "port/rom_records.h"

namespace {

constexpr size_t kN64Header = 32;
constexpr size_t kN64Entry = 16;

constexpr size_t Align8(size_t n) {
    return (n + 7) & ~(size_t)7;
}

struct Layout {
    u32 count, dataSize, entries, channels, instruments;   // the N64 file's
    size_t pcEntries, pcChannels, pcInstruments, pcSize;    // the PC data's
};

bool Read(const u8* n64, size_t n64Size, Layout* l, char* why, size_t whyLen) {
    if (n64Size < kN64Header) {
        snprintf(why, whyLen, "%zu bytes (shorter than the 32-byte header)", n64Size);
        return false;
    }
    l->instruments = Port_ReadBe32(n64);
    l->count = Port_ReadBe32(n64 + 0x0C);
    l->dataSize = Port_ReadBe32(n64 + 0x10);
    l->entries = Port_ReadBe32(n64 + 0x18);
    l->channels = Port_ReadBe32(n64 + 0x1C);
    if (l->count == 0 || l->count > 256) {
        snprintf(why, whyLen, "%u instruments", l->count);
        return false;
    }
    if (l->entries < kN64Header || (u64)l->entries + (u64)l->count * kN64Entry > n64Size) {
        snprintf(why, whyLen, "its instrument entries at 0x%X don't fit", l->entries);
        return false;
    }
    if (l->channels < kN64Header || (u64)l->channels + l->dataSize > n64Size) {
        snprintf(why, whyLen, "its %u bytes of channel data at 0x%X don't fit", l->dataSize, l->channels);
        return false;
    }
    if (l->instruments < kN64Header || (u64)l->instruments + 4ull * l->count > n64Size || (l->instruments & 3)) {
        snprintf(why, whyLen, "its instrument list at 0x%X doesn't fit", l->instruments);
        return false;
    }
    l->pcEntries = sizeof(Borg12Data);
    l->pcChannels = l->pcEntries + (size_t)l->count * sizeof(dcmStruct2);
    l->pcInstruments = Align8(l->pcChannels + l->dataSize);
    l->pcSize = l->pcInstruments + (size_t)l->count * sizeof(void*);
    return true;
}

size_t PcSize(const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    Layout l;
    return Read(n64, n64Size, &l, why, whyLen) ? l.pcSize : 0;
}

bool Convert(u8* out, size_t outSize, const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    Layout l;
    if (!Read(n64, n64Size, &l, why, whyLen) || l.pcSize != outSize) return false;
    Borg12Data* d = (Borg12Data*)out;
    // offsets from the start of the data (borg12_func_a adds the data's address)
    d->instrumentsI = (u32*)(uintptr_t)l.pcInstruments;
    d->unk4 = Port_ReadBe32(n64 + 0x04);
    d->sub.channelCount = Port_ReadBe32(n64 + 0x08);
    d->sub.instrument_count = (int)l.count;
    d->sub.dataSize = l.dataSize;
    d->sub.byteIndex = Port_ReadBe32(n64 + 0x14);
    d->sub.ptr0x18 = (dcmStruct2*)(uintptr_t)l.pcEntries;
    d->sub.channelDat = (u8*)(uintptr_t)l.pcChannels;
    dcmStruct2* entries = (dcmStruct2*)(out + l.pcEntries);
    for (u32 i = 0; i < l.count; i++) {
        const u8* e = n64 + l.entries + i * kN64Entry;
        entries[i].instrumentDat = nullptr;   // 0 in the file: set at load
        entries[i].sampleStart = Port_ReadBe32(e + 4);
        entries[i].sampleEnd = Port_ReadBe32(e + 8);
        memcpy(entries[i].loops, e + 12, 4);
    }
    memcpy(out + l.pcChannels, n64 + l.channels, l.dataSize);
    uintptr_t* slots = (uintptr_t*)(out + l.pcInstruments);
    for (u32 i = 0; i < l.count; i++) slots[i] = Port_ReadBe32(n64 + l.instruments + 4 * i);
    return true;
}

} // namespace

const PortBorgConverter kBorg12Converter = { "music", PcSize, Convert };
