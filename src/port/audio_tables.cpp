// PORT (A6 S1): the synthesizer's tables, read from the ROM. See include/port/audio_tables.h.

#include "port/audio_tables.h"
#include "port/rom.h"
#include "port/port_log.h"

#include <cstring>

namespace {
int16_t sResample[64 * 4];
int16_t sPan[128];
bool sLoaded = false;

// Read n big-endian s16 values at a ROM offset; false if out of range or the bytes' SHA-1 is not `sha`.
bool ReadTable(int16_t* out, int n, uint32_t rom, const char* sha, const char* what) {
    uint8_t raw[512];
    if ((size_t)n * 2 > sizeof raw || !Rom::Read(raw, rom, (size_t)n * 2)) {
        Port_Log("audio: the %s isn't in the ROM (0x%X)", what, rom);
        return false;
    }
    std::string got = Rom::Sha1Of(raw, (size_t)n * 2);
    if (got != sha) {
        Port_Log("audio: the %s at ROM 0x%X has SHA-1 %s, expected %s", what, rom, got.c_str(), sha);
        return false;
    }
    for (int i = 0; i < n; i++) out[i] = (int16_t)((raw[2 * i] << 8) | raw[2 * i + 1]);
    return true;
}
} // namespace

bool Port_AudioLoadTables() {
    if (sLoaded) return true;
    if (!Rom::IsLoaded()) return false;
    bool ok = ReadTable(sResample, 64 * 4, kAudioResampleTableRom, kAudioResampleTableSha1, "resampler table") &&
              ReadTable(sPan, 128, kAudioPanTableRom, kAudioPanTableSha1, "pan table");
    if (!ok) {
        memset(sResample, 0, sizeof sResample);
        memset(sPan, 0, sizeof sPan);
        return false;
    }
    sLoaded = true;
    return true;
}

bool Port_AudioTablesLoaded() {
    return sLoaded;
}

const int16_t* Port_AudioResampleRow(int phase) {
    return &sResample[(phase & 63) * 4];
}

int16_t Port_AudioPan(int i) {
    return sPan[i < 0 ? 0 : i > 127 ? 127 : i];
}
