// PORT (2026-12-14): MUSIC: NEW or ORIGINAL. See include/port/music_new.h.

#include "port/music_new.h"
#include "port/port_log.h"
#include "port/script.h"
#include "port/rom.h"
#include "port/rom_offsets.h"
#include "lib/decompress.h"

#include "globals.h"
#include "audio/SFX.h"
#include "borg/borg12.h"
#include "port/rom_records.h"   // Port_ReadBe32

#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_HEADER_ONLY
#include "../lib/stb_vorbis.c"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace {
constexpr int kRate = 44100;
constexpr int kStreams = 4;          // songs that may play an OGG at the same time (the zone's, music objects')
constexpr float kLevel = 0.8f;       // the OGGs are made at -16 LUFS; this sits them near the game's own music

bool sOn = true;
bool sApplied = true;   // what the songs playing now were set to (a flip is applied in the next mix)
void (*sSaver)(bool) = nullptr;

std::map<u32, std::filesystem::path> sFiles;                       // song number -> its OGG
std::map<u32, std::shared_ptr<std::vector<uint8_t>>> sData;        // read once, kept
std::unordered_map<const Borg12Sub*, u32> sSongOf;                 // loadBorg12's songs
std::unordered_map<const Borg12Sub*, std::vector<u32>> sSamplesOf; // their samples (Borg11 numbers), by instrument

// The game's music songs (zones, battles, title, credits: the audio plan's index); every sample they play is music.
constexpr u32 kMusicSongs[] = { 1445, 1451, 1460, 1465, 1475, 1481, 1483, 1486, 1490, 1493, 1495, 1497, 1503, 1509,
                                1514, 1525, 1526, 1527, 1533, 1563, 1564, 1577, 1579, 1580, 1586, 1935, 1936 };
std::set<u32> sMusicSamples;
bool sMusicSamplesRead = false;

// A Borg 12 file's sample numbers, read from the ROM (not the game's memory; a mod's copy isn't looked at).
std::vector<u32> RomSongSamples(u32 index) {
    std::vector<u32> out;
    const u8* rom = Rom::Data();
    if (!rom) return out;
    size_t entry = borg_listings_OFFSET + 8 + (size_t)index * 16;
    if (index >= Port_ReadBe32(rom + borg_listings_OFFSET) || entry + 16 > Rom::Size()) return out;
    int16_t type = (int16_t)((rom[entry] << 8) | rom[entry + 1]);
    int16_t comp = (int16_t)((rom[entry + 2] << 8) | rom[entry + 3]);
    u32 packed = Port_ReadBe32(rom + entry + 4), size = Port_ReadBe32(rom + entry + 8);
    size_t at = borg_files_OFFSET + Port_ReadBe32(rom + entry + 12);
    if (type != 12 || at + packed > Rom::Size() || size > 0x100000) return out;
    std::vector<u8> in(rom + at, rom + at + packed), file(size + 64);
    u32 got = size;
    if (comp == 0) file.assign(in.begin(), in.end());
    else if (comp == 1) decompress_LZ01(in.data(), packed, file.data(), &got);
    else decompress_LZB(in.data(), packed, file.data(), &got);
    if (comp != 0) file.resize(got);
    if (file.size() < 32) return out;
    u32 list = Port_ReadBe32(file.data()), count = Port_ReadBe32(file.data() + 0x0C);
    if (count > 256 || (size_t)list + 4ull * count > file.size()) return out;
    for (u32 i = 0; i < count; i++) out.push_back(Port_ReadBe32(file.data() + list + 4 * i));
    return out;
}

void ReadMusicSamples() {
    if (sMusicSamplesRead) return;
    sMusicSamplesRead = true;
    for (u32 song : kMusicSongs)
        for (u32 sample : RomSongSamples(song)) sMusicSamples.insert(sample);
    Port_Log("music: the music songs play %zu samples; a replaced song's other notes (sound effects) still play",
             sMusicSamples.size());
}

struct Stream {
    bool used = false;
    u8 slot = 0;
    u32 id = 0;
    u32 number = 0;
    bool loop = false;
    std::shared_ptr<std::vector<uint8_t>> data;
    stb_vorbis* v = nullptr;
    int channels = 0;
    uint32_t loopStart = 0, loopEnd = 0;   // loopEnd 0: the file's end
    uint32_t pos = 0;
    bool ended = false;
    float gain = 0.0f;
};
Stream sStreams[kStreams];

bool Active() {
    return sOn && !Port_ScriptActive();
}

void Close(Stream& s) {
    if (s.v) stb_vorbis_close(s.v);
    s = Stream();
}

uint32_t CommentNumber(stb_vorbis* v, const char* key) {
    stb_vorbis_comment c = stb_vorbis_get_comment(v);
    size_t n = strlen(key);
    for (int i = 0; i < c.comment_list_length; i++) {
        const char* line = c.comment_list[i];
        bool same = true;
        for (size_t k = 0; k < n && same; k++)
            same = line[k] && std::toupper((unsigned char)line[k]) == key[k];
        if (same && line[n] == '=') return (uint32_t)std::strtoul(line + n + 1, nullptr, 10);
    }
    return 0;
}

std::shared_ptr<std::vector<uint8_t>> Load(u32 number) {
    auto have = sData.find(number);
    if (have != sData.end()) return have->second;
    auto file = sFiles.find(number);
    if (file == sFiles.end()) return nullptr;
    std::ifstream in(file->second, std::ios::binary);
    auto data = std::make_shared<std::vector<uint8_t>>((std::istreambuf_iterator<char>(in)),
                                                       std::istreambuf_iterator<char>());
    if (data->empty()) {
        Port_Log("music: %s can't be read; the song plays as shipped", file->second.string().c_str());
        sFiles.erase(file);
        return nullptr;
    }
    sData[number] = data;
    return data;
}

// Start an OGG for a playing song; false: none (the song plays its own notes).
bool Start(u8 slot, u32 id, u32 number, bool loop) {
    Stream* free = nullptr;
    for (Stream& s : sStreams)
        if (!s.used) { free = &s; break; }
    if (!free) return false;
    auto data = Load(number);
    if (!data) return false;
    int err = 0;
    stb_vorbis* v = stb_vorbis_open_memory(data->data(), (int)data->size(), &err, nullptr);
    if (!v) {
        Port_Log("music: %05u: not an OGG Vorbis file (error %d); the song plays as shipped", number, err);
        sFiles.erase(number);
        sData.erase(number);
        return false;
    }
    stb_vorbis_info info = stb_vorbis_get_info(v);
    if (info.sample_rate != kRate || info.channels < 1 || info.channels > 2) {
        Port_Log("music: %05u: %u Hz, %d channels (only 44100 Hz mono or stereo); the song plays as shipped", number,
                 info.sample_rate, info.channels);
        stb_vorbis_close(v);
        sFiles.erase(number);
        sData.erase(number);
        return false;
    }
    Stream& s = *free;
    s.used = true;
    s.slot = slot;
    s.id = id;
    s.number = number;
    s.loop = loop != 0;
    s.data = data;
    s.v = v;
    s.channels = info.channels;
    s.loopStart = CommentNumber(v, "LOOPSTART");
    uint32_t length = CommentNumber(v, "LOOPLENGTH");
    s.loopEnd = length ? s.loopStart + length : 0;
    s.pos = 0;
    s.gain = -1.0f;   // set from the song's volume at the first mix (no fade in from 0)
    return true;
}

// The song's music notes playing now stop (its sound effects go on); its slot keeps running.
void SilenceSong(u8 slot, u32 id) {
    DCM_struct* entry = gDCMManager.DCMStructPointer + slot;
    if (entry->active != 2 || entry->id != id) return;
    for (u32 i = 0; i < entry->borg12->channelCount; i++) {
        DCM_sub* chan = &entry->ptr0[i];
        if (Port_MusicMutesNote(slot, id, chan->chanInd)) DCM::StopVoice(chan->index, chan->id);
    }
}

// A flip of the line: applied to the songs playing now.
void Apply() {
    sApplied = Active();
    if (!sApplied) {
        int stopped = 0;
        for (Stream& s : sStreams)
            if (s.used) { Close(s); stopped++; }
        if (stopped) Port_Log("music: ORIGINAL: %d new song(s) stopped; the game's own play from their next notes", stopped);
        return;
    }
    if (!gDCMManager.DCMStructPointer) return;
    for (u8 slot = 0; slot < DCMMax; slot++) {
        DCM_struct* entry = gDCMManager.DCMStructPointer + slot;
        if (entry->active != 2 || !entry->borg12) continue;
        auto song = sSongOf.find(entry->borg12);
        if (song == sSongOf.end() || !sFiles.count(song->second)) continue;
        if (Port_MusicMutes(slot, entry->id)) continue;
        if (Start(slot, entry->id, song->second, entry->loop)) {
            SilenceSong(slot, entry->id);
            Port_Log("music: NEW: %05u now plays its OGG", song->second);
        }
    }
}
} // namespace

void Port_MusicInit(const char* exeDir) {
    sFiles.clear();
    std::error_code ec;
    std::filesystem::path folder = std::filesystem::path(exeDir) / "music";
    if (!std::filesystem::is_directory(folder, ec)) {
        Port_Log("music: no music folder (%s); NEW plays the game's own songs", folder.string().c_str());
        return;
    }
    for (auto it = std::filesystem::recursive_directory_iterator(folder, ec);
         !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        std::string ext = it->path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
        if (ext != ".ogg") continue;
        std::string name = it->path().filename().string();
        size_t digits = 0;
        while (digits < name.size() && std::isdigit((unsigned char)name[digits])) digits++;
        if (digits == 0 || digits > 6) continue;
        u32 number = (u32)std::strtoul(name.substr(0, digits).c_str(), nullptr, 10);
        if (sFiles.count(number))
            Port_Log("music: %s and %s are both song %05u; the first is used", sFiles[number].string().c_str(),
                     it->path().string().c_str(), number);
        else sFiles[number] = it->path();
    }
    Port_Log("music: %zu new song(s) in %s", sFiles.size(), folder.string().c_str());
}

void Port_MusicSet(bool on) {
    sOn = on;
}
bool Port_MusicOn() {
    return sOn;
}
const char* Port_MusicOptionText() {
    return sOn ? "MUSIC: NEW" : "MUSIC: ORIGINAL";
}
void Port_MusicOptionFlip() {
    sOn = !sOn;
    if (sSaver) sSaver(sOn);
    Port_Log("options: music %s", sOn ? "new" : "original");
}
void Port_MusicSetSaver(void (*saver)(bool)) {
    sSaver = saver;
}

void Port_MusicNoteBorg12(Borg12Header* header, u32 index) {
    if (header && header->dat) sSongOf[&header->dat->sub] = index;
}

void Port_MusicNoteInstrument(Borg12Sub* song, u32 slot, u32 borg11) {
    std::vector<u32>& v = sSamplesOf[song];
    if (v.size() <= slot) v.resize(slot + 1, 0);
    v[slot] = borg11;
}

void Port_MusicSongAdded(u8 slot, u32 id, Borg12Sub* song, u8 loop) {
    for (Stream& s : sStreams)   // (a slot taken again: whatever played there is over)
        if (s.used && s.slot == slot) Close(s);
    auto found = sSongOf.find(song);
    if (found == sSongOf.end()) return;
    if (!Active() || !sFiles.count(found->second)) {
        // (once each: which looping songs, and the loops among the sounds, play here with no OGG, so the next songs
        // to make are known from a play session's log)
        static std::set<u32> sSaid;
        if (loop && sSaid.insert(found->second).second)
            Port_Log("music: %05u (looping) plays as shipped%s", found->second, Active() ? ": no OGG for it" : "");
        return;
    }
    if (Start(slot, id, found->second, loop)) {
        ReadMusicSamples();   // (once, before its first note)
        Port_Log("music: %05u plays its OGG", found->second);
    }
}

void Port_MusicSongRemoved(u8 slot, u32 id) {
    for (Stream& s : sStreams)
        if (s.used && s.slot == slot && s.id == id) Close(s);
}

bool Port_MusicMutes(u8 slot, u32 id) {
    for (const Stream& s : sStreams)
        if (s.used && s.slot == slot && s.id == id) return true;
    return false;
}

bool Port_MusicMutesNote(u8 slot, u32 id, u8 instrument) {
    if (!Port_MusicMutes(slot, id)) return false;
    ReadMusicSamples();
    const Borg12Sub* song = gDCMManager.DCMStructPointer[slot].borg12;
    auto samples = sSamplesOf.find(song);
    if (samples == sSamplesOf.end() || instrument >= samples->second.size() || sMusicSamples.empty())
        return true;   // (not known: all of it is replaced)
    return sMusicSamples.count(samples->second[instrument]) != 0;
}

void Port_MusicMix(int16_t* buf, int32_t frames) {
    if (Active() != sApplied) Apply();
    if (!gDCMManager.DCMStructPointer) return;
    static std::vector<short> sDecoded;
    for (Stream& s : sStreams) {
        if (!s.used) continue;
        DCM_struct* entry = gDCMManager.DCMStructPointer + s.slot;
        if (entry->active != 2 || entry->id != s.id) {   // (removed some other way)
            Close(s);
            continue;
        }
        float target = entry->vol / 255.0f * kLevel;
        float gain = s.gain < 0.0f ? target : s.gain;
        float step = (target - gain) / (float)(frames > 0 ? frames : 1);
        int32_t done = 0;
        int guard = 0;
        while (done < frames && !s.ended && guard++ < 8) {
            int32_t want = frames - done;
            if (s.loopEnd && s.pos + (uint32_t)want > s.loopEnd)
                want = s.loopEnd > s.pos ? (int32_t)(s.loopEnd - s.pos) : 0;
            int got = 0;
            if (want > 0) {
                sDecoded.resize((size_t)want * s.channels);
                got = stb_vorbis_get_samples_short_interleaved(s.v, s.channels, sDecoded.data(), want * s.channels);
            }
            for (int i = 0; i < got; i++) {
                int32_t l = sDecoded[(size_t)i * s.channels];
                int32_t r = s.channels == 2 ? sDecoded[(size_t)i * 2 + 1] : l;
                int16_t* out = buf + (size_t)(done + i) * 2;
                int32_t a = out[0] + (int32_t)(l * gain);
                int32_t b = out[1] + (int32_t)(r * gain);
                out[0] = (int16_t)(a > 32767 ? 32767 : a < -32768 ? -32768 : a);
                out[1] = (int16_t)(b > 32767 ? 32767 : b < -32768 ? -32768 : b);
                gain += step;
            }
            done += got;
            s.pos += (uint32_t)got;
            if (got < want || want == 0) {   // the file's end, or the loop's
                if (s.loop) {
                    stb_vorbis_seek(s.v, s.loopStart);
                    s.pos = s.loopStart;
                } else {
                    s.ended = true;   // (the game's song goes on silently until it ends)
                }
            }
        }
        s.gain = target;
    }
}
