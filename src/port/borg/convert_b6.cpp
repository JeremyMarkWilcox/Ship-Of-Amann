// PORT (A3 D13): Borg type 6, animations (docs/formats/borg-animation.md).
//
// N64 file (offsets from the start of the data): a 16-byte Borg6Data (u32 borg5, struct1Count, struct1 offset,
// aniLength); tracks (Borg6Struct1, 0x18 bytes: u32 borgInd, type, target, channelMask, struct2Count, struct2
// offset); each track's channels (Borg6Struct2, 0x10 bytes: s16 lastFrame, unk2; u32 struct3 offset; s32 loopType;
// u32 unkc); each channel's key frames (Borg6Struct3, 8 bytes: u16 frame, s16 mask, u32 values offset), up to the
// key whose frame is the channel's lastFrame; the values (floats, one per bit of the key's mask's low 4 bits).
//
// Every struct holds a pointer, so all of them grow on PC (24, 40, 24 and 16 bytes). The converter lays the PC data
// out as: Borg6Data, the tracks, every track's channels, every channel's keys (each array contiguous, as the game
// walks them with ++), then a copy of the whole file, where each key's values are swapped to floats in place. The
// offsets point at the PC parts; the values offsets into the copy. borg6_func_a / borg6_func_b are unchanged.
//
// A track's target is a number for track types 1 and 2 (a model part, a material), kept in the pointer slot as the
// game expects. Type 0 would be an offset into another file's N64 data, which would need remapping: no track in the
// ROM has type 0 or 3 (all 29,473 are type 1), so the converter rejects them.

#include <cstdio>
#include <cstring>
#include <vector>
#include "borg/borg6.h"
#include "port/borg/converters.h"
#include "port/rom_records.h"

namespace {

constexpr size_t kHeader = 16, kTrack = 0x18, kChannel = 0x10, kKey = 8;
constexpr u32 kMaxKeys = 1u << 20;

struct Plan {
    struct Channel { u32 keysAt, keyCount; };
    struct Track { u32 channelsAt, channelCount; };
    u32 tracksAt = 0, trackCount = 0;
    std::vector<Track> tracks;
    std::vector<Channel> channels;   // all channels, track by track
    size_t pcTracks = 0, pcChannels = 0, pcKeys = 0, pcCopy = 0, pcSize = 0;
};

// How many values a key has: one per set bit of its mask's low 4 bits (as borg6_func_b copies them).
u32 ValueCount(u16 mask) {
    return (mask & 1) + ((mask >> 1) & 1) + ((mask >> 2) & 1) + ((mask >> 3) & 1);
}

bool Fits(u64 at, u64 bytes, size_t size) {
    return at >= kHeader && at + bytes <= size;
}

bool Read(const u8* n64, size_t n64Size, Plan* p, char* why, size_t whyLen) {
    if (n64Size < kHeader) {
        snprintf(why, whyLen, "%zu bytes (shorter than the 16-byte header)", n64Size);
        return false;
    }
    p->trackCount = Port_ReadBe32(n64 + 4);
    p->tracksAt = Port_ReadBe32(n64 + 8);
    if (!Fits(p->tracksAt, (u64)p->trackCount * kTrack, n64Size)) {
        snprintf(why, whyLen, "its %u tracks at 0x%X don't fit", p->trackCount, p->tracksAt);
        return false;
    }
    size_t keys = 0;
    for (u32 i = 0; i < p->trackCount; i++) {
        const u8* t = n64 + p->tracksAt + i * kTrack;
        u32 type = Port_ReadBe32(t + 4), count = Port_ReadBe32(t + 0x10), at = Port_ReadBe32(t + 0x14);
        if (type != 1 && type != 2) {
            snprintf(why, whyLen, "track %u has type %u (only 1 and 2 are converted; the ROM has only 1)", i, type);
            return false;
        }
        if (!Fits(at, (u64)count * kChannel, n64Size)) {
            snprintf(why, whyLen, "track %u's %u channels at 0x%X don't fit", i, count, at);
            return false;
        }
        p->tracks.push_back({ at, count });
        for (u32 j = 0; j < count; j++) {
            const u8* c = n64 + at + j * kChannel;
            s16 last = (s16)Port_ReadBe16(c);
            u32 keysAt = Port_ReadBe32(c + 4), n = 0;
            for (;; n++) {   // the keys up to the one with the channel's last frame (as borg6_func_a walks them)
                if (n >= kMaxKeys || !Fits(keysAt + (u64)n * kKey, kKey, n64Size)) {
                    snprintf(why, whyLen, "track %u channel %u's keys at 0x%X don't end at frame %d inside the file", i, j,
                             keysAt, last);
                    return false;
                }
                const u8* k = n64 + keysAt + n * kKey;
                u32 values = Port_ReadBe32(k + 4);
                u32 floats = ValueCount(Port_ReadBe16(k + 2));
                if (floats && (!Fits(values, 4ull * floats, n64Size) || (values & 3))) {
                    snprintf(why, whyLen, "a key's values at 0x%X don't fit", values);
                    return false;
                }
                if ((s16)Port_ReadBe16(k) == last) break;
            }
            p->channels.push_back({ keysAt, n + 1 });
            keys += n + 1;
        }
    }
    p->pcTracks = sizeof(Borg6Data);
    p->pcChannels = p->pcTracks + (size_t)p->trackCount * sizeof(Borg6Struct1);
    p->pcKeys = p->pcChannels + p->channels.size() * sizeof(Borg6Struct2);
    p->pcCopy = p->pcKeys + keys * sizeof(Borg6Struct3);
    p->pcSize = p->pcCopy + ((n64Size + 7) & ~(size_t)7);
    return true;
}

size_t PcSize(const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    Plan p;
    return Read(n64, n64Size, &p, why, whyLen) ? p.pcSize : 0;
}

bool Convert(u8* out, size_t outSize, const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    Plan p;
    if (!Read(n64, n64Size, &p, why, whyLen) || p.pcSize != outSize) return false;
    Borg6Data* d = (Borg6Data*)out;
    d->borg5 = Port_ReadBe32(n64);
    d->struct1Count = (s32)p.trackCount;
    d->struct1 = (Borg6Struct1*)(uintptr_t)p.pcTracks;   // offsets from the data: borg6_func_a adds its address
    d->aniLength = (s32)Port_ReadBe32(n64 + 12);

    u8* copy = out + p.pcCopy;
    memcpy(copy, n64, n64Size);
    std::vector<bool> swapped(n64Size / 4 + 1, false);   // each value word is swapped once, even if shared

    Borg6Struct1* tracks = (Borg6Struct1*)(out + p.pcTracks);
    Borg6Struct2* channels = (Borg6Struct2*)(out + p.pcChannels);
    Borg6Struct3* keys = (Borg6Struct3*)(out + p.pcKeys);
    size_t ch = 0, key = 0;
    for (u32 i = 0; i < p.trackCount; i++) {
        const u8* t = n64 + p.tracksAt + i * kTrack;
        Borg6Struct1& T = tracks[i];
        T.borgInd = Port_ReadBe32(t);
        T.fileIndex = (u32)T.borgInd;   // kept: borgInd is overwritten when the track is connected
        T.type = Port_ReadBe32(t + 4);
        T.target = (void*)(uintptr_t)Port_ReadBe32(t + 8);   // a model part or material number (types 1, 2)
        T.channelMask = Port_ReadBe32(t + 0x0C);
        T.struct2Count = Port_ReadBe32(t + 0x10);
        T.struct2 = (Borg6Struct2*)(uintptr_t)(p.pcChannels + ch * sizeof(Borg6Struct2));
        for (u32 j = 0; j < p.tracks[i].channelCount; j++, ch++) {
            const u8* c = n64 + p.tracks[i].channelsAt + j * kChannel;
            Borg6Struct2& C = channels[ch];
            C.lastFrame = (s16)Port_ReadBe16(c);
            C.unk2 = (s16)Port_ReadBe16(c + 2);
            C.struct3 = (Borg6Struct3*)(uintptr_t)(p.pcKeys + key * sizeof(Borg6Struct3));
            C.loopType = (s32)Port_ReadBe32(c + 8);
            C.unkc = Port_ReadBe32(c + 0x0C);
            for (u32 k = 0; k < p.channels[ch].keyCount; k++, key++) {
                const u8* e = n64 + p.channels[ch].keysAt + k * kKey;
                Borg6Struct3& K = keys[key];
                K.frame = Port_ReadBe16(e);
                K.mask = (s16)Port_ReadBe16(e + 2);
                u32 values = Port_ReadBe32(e + 4);
                K.values = (float*)(uintptr_t)(p.pcCopy + values);
                u32 floats = ValueCount((u16)K.mask);
                for (u32 f = 0; f < floats; f++) {
                    u32 at = values + 4 * f;
                    if (swapped[at / 4]) continue;
                    u32 v = Port_ReadBe32(n64 + at);
                    memcpy(copy + at, &v, 4);
                    swapped[at / 4] = true;
                }
            }
        }
    }
    return true;
}

} // namespace

const PortBorgConverter kBorg6Converter = { "animations", PcSize, Convert };
