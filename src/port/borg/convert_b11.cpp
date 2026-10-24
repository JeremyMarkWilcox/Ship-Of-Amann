// PORT (A3 D9): Borg type 11, sound samples (docs/formats/borg-audio.md).
//
// N64 file: a 16-byte Borg11Data (u32 flag, len, samples; u32 wav, an offset from the start of the data), then the
// wave data (PCM, mono; 8-bit, or 16-bit big-endian), padded to 8 bytes. In the ROM wav is always 16.
// PC data: the 24-byte Borg11Data (an 8-byte pointer, after 4 bytes of padding), then the rest of the file. The
// offset moves by 8.
//
// The wave data keeps its N64 byte order (BORG11_16BE stays true): the game never reads it, it only gives the
// pointer to libaudio's synthesizer as an AL_RAW16_WAVE or AL_RAW8_WAVE (src/audio/Audio.cpp). The PC synthesizer
// (stage A6) must read 16-bit samples as big-endian.

#include <cstdio>
#include <cstring>
#include "borg/borg11.h"
#include "port/borg/converters.h"
#include "port/rom_records.h"

namespace {

constexpr size_t kN64Header = 16;
constexpr size_t kMove = sizeof(Borg11Data) - kN64Header;   // 8 on PC

size_t PcSize(const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    if (n64Size < kN64Header) {
        snprintf(why, whyLen, "%zu bytes (shorter than the 16-byte header)", n64Size);
        return 0;
    }
    u32 flag = Port_ReadBe32(n64), len = Port_ReadBe32(n64 + 4), samples = Port_ReadBe32(n64 + 8);
    u32 wav = Port_ReadBe32(n64 + 12);
    u32 bytesPerSample = (flag & BORG11_8bit) ? 1 : (flag & BORG11_16BE) ? 2 : 0;
    if (!(flag & BORG11_Set) || bytesPerSample == 0 || ((flag & BORG11_8bit) && (flag & BORG11_16BE))) {
        snprintf(why, whyLen, "flag 0x%X (expected 0x10 with one of 8-bit or 16-bit)", flag);
        return 0;
    }
    if ((u64)samples * bytesPerSample != len) {
        snprintf(why, whyLen, "%u samples of %u bytes but %u bytes of wave data", samples, bytesPerSample, len);
        return 0;
    }
    if (wav < kN64Header || (u64)wav + len > n64Size) {
        snprintf(why, whyLen, "its %u bytes of wave data at 0x%X don't fit in the file's %zu bytes", len, wav, n64Size);
        return 0;
    }
    return sizeof(Borg11Data) + (n64Size - kN64Header);
}

bool Convert(u8* out, size_t outSize, const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    if (PcSize(n64, n64Size, why, whyLen) != outSize) return false;
    Borg11Data* d = (Borg11Data*)out;
    d->flag = Port_ReadBe32(n64);
    d->len = Port_ReadBe32(n64 + 4);
    d->samples = Port_ReadBe32(n64 + 8);
    d->wav = (u8*)(uintptr_t)(Port_ReadBe32(n64 + 12) + kMove);   // an offset: borg11_func_a adds the data's address
    memcpy(out + sizeof(Borg11Data), n64 + kN64Header, n64Size - kN64Header);
    return true;
}

} // namespace

const PortBorgConverter kBorg11Converter = { "samples", PcSize, Convert };
