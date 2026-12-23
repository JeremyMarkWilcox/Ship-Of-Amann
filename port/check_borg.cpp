// The data check's Borg sections (see check_borg.h).

#include "check_borg.h"
#include "check_report.h"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <map>
#include <algorithm>
#include <cctype>
#include <set>
#include <string>
#include <vector>

#include "typedefs.h"
#include "borg/borgHead.h"
#include "borg/n64Borg.h"
#include "borg/borg1.h"
#include "borg/borg2.h"
#include "borg/borg3.h"
#include "borg/borg5.h"
#include "borg/borg4.h"
#include "borg/borg5.h"
#include "borg/borg7.h"
#include "borg/borg8.h"
#include "borg/borg9.h"
#include "borg/borg9/b9phys.h"
#include "borg/borg9/b9voxel.h"
#include "borg/borg11.h"
#include "borg/borg12.h"
#include "borg/borg13.h"
#include "game/eventFlag.h"
#include "port/dialogue_patch.h"
#include "port/map_patch.h"
#include "port/cart_travel.h"   // U33 (Q36)
#include "port/battle_text.h"   // U36 (Q38)
#include "port/aim_info.h"   // U48 (Q56)
#include "ui/widgets/optionsMenu.h"   // B92: the options pages' help lines
#include "ui/widgets/WidgetCombatTextbox.h"   // Q49: the battle box's column in wide
#include "ui/font.h"
#include "unkStructs.h"   // the font sheet cells (the L and R icons)
#include "gameclasses/CharSkills.h"
#include "port/enhance.h"
#include "port/battle_grid.h"   // the battle tour (BT-01)
#include "port/guide.h"
#include "borg/borg6.h"
#include "borg/borg7.h"
#include "dialogue/dialoug.h"
#include "audio/SFX.h"
#include "engine/crash.h"
#include "engine/heapN64.h"
#include "lib/decompress.h"
#include "port/borg_convert.h"
#include "port/borg/converters.h"
#include "port/rom.h"
#include "port/rom_offsets.h"
#include "port/rom_records.h"
#include "ui/font.h"
#include "world/borgMaps.h"

#define FILENAME "port/check_borg.cpp"

using namespace CheckReport;

extern std::vector<std::string> gBattleTextNames;   // U36 (Q38): check_data.cpp

namespace {

constexpr u32 kFilesRom = 0xE7260;                 // borg_files_OFFSET
constexpr u32 kListingRom = 0x1F89C50;             // borg_listings_OFFSET
constexpr u32 kN64HeaderSizesRom = 0xE550C;        // gBorgHeaderSizes on the N64 (0x800E490C)
constexpr s32 kFiles = 14585;

const char* const kTypeNames[kBorgTypes] = { "unused", "textures", "geometry", "cameras", "lights", "models",
                                             "animations", "animated objects", "pictures", "maps", "unused",
                                             "samples", "music", "dialogue", "unused" };

// The listing entry straight from the ROM (big-endian), for comparison.
BorgListing RomListing(s32 i) {
    const u8* e = Rom::Data() + kListingRom + 8 + 16 * i;
    BorgListing l;
    l.Type = (s16)Port_ReadBe16(e);
    l.Compression = (s16)Port_ReadBe16(e + 2);
    l.compressed = (s32)Port_ReadBe32(e + 4);
    l.uncompressed = (s32)Port_ReadBe32(e + 8);
    l.Offset = (s32)Port_ReadBe32(e + 12);
    return l;
}

// ---- the listing ----

void CheckListing() {
    Section("D6 Borg listing");
    static_assert(sizeof(BorgListing) == 16, "a listing entry is 16 bytes, as in the ROM");
    SetBorgListing(ROM_PTR(u8, borg_listings_OFFSET), ROM_PTR(u8, borg_files_OFFSET));
    Check(borgTotal == (u32)kFiles, "SetBorgListing: %u files (%d expected)", borgTotal, kFiles);

    u32 count[kBorgTypes] = {}, bytes[kBorgTypes] = {}, packed[kBorgTypes] = {};
    bool same = true, sane = true;
    for (s32 i = 0; i < kFiles; i++) {
        alignas(8) BorgListing l;
        s16 type = GetBorgItemInfo(&l, i);
        BorgListing r = RomListing(i);
        if (type != r.Type || l.Type != r.Type || l.Compression != r.Compression || l.compressed != r.compressed ||
            l.uncompressed != r.uncompressed || l.Offset != r.Offset || get_borg_listing_type(i) != r.Type)
            same = false;
        bool ok = l.Type >= 1 && l.Type <= 13 && l.uncompressed > 0 && l.compressed > 0 && l.Offset >= 0 &&
                  kFilesRom + (u64)l.Offset + l.compressed <= kListingRom &&
                  (l.Compression == Compress_LZB || (l.Compression == Compress_None && l.compressed == l.uncompressed));
        if (!ok) {
            if (sane) Line("    file %d: type %d, compression %d, %d -> %d bytes at +0x%X", i, l.Type, l.Compression,
                           l.compressed, l.uncompressed, l.Offset);
            sane = false;
            continue;
        }
        count[l.Type]++;
        bytes[l.Type] += l.uncompressed;
        if (l.Compression == Compress_LZB) packed[l.Type]++;
    }
    Check(same, "every entry read through GetBorgItemInfo and get_borg_listing_type matches the ROM");
    Check(sane, "every entry: a used type (1-13), plain or LZB, inside the file area");
    alignas(8) BorgListing l;
    Check(GetBorgItemInfo(&l, -1) == -1 && GetBorgItemInfo(&l, kFiles) == -1 && get_borg_listing_type(kFiles) == -1,
          "an index outside the listing gives -1");
    for (int t = 0; t < kBorgTypes; t++)
        if (count[t])
            Line("    type %2d %-17s %5u files, %4u packed, %9u bytes unpacked%s", t, kTypeNames[t], count[t], packed[t],
                 bytes[t], Port_BorgConverter(t) ? "  (converted)" : "");

    // header sizes: where each type's data goes; for the types whose data follows the header, that is the
    // header struct's dat member
    bool where = gBorgHeaderSizes[3] == (s32)offsetof(Borg3Header, dat) &&
                 gBorgHeaderSizes[4] == (s32)offsetof(Borg4Header, dat) &&
                 gBorgHeaderSizes[5] == (s32)offsetof(Borg5Header, dat) &&
                 gBorgHeaderSizes[7] == (s32)offsetof(Borg7Header, dat) &&
                 gBorgHeaderSizes[8] == (s32)offsetof(Borg8Header, dat) &&
                 gBorgHeaderSizes[9] == (s32)offsetof(Borg9Header, dat);
    bool notSmaller = true;
    char row[160] = "";
    for (int t = 0; t < kBorgTypes; t++) {
        s32 n64 = (s32)Rom::Be32(kN64HeaderSizesRom + 4 * t);
        if (gBorgHeaderSizes[t] < n64) notSmaller = false;
        snprintf(row + strlen(row), sizeof row - strlen(row), " %d:%d/%d", t, gBorgHeaderSizes[t], n64);
    }
    Line("    header sizes (type:PC/N64):%s", row);
    Check(where, "header sizes: the data of types 3, 4, 5, 7, 8 and 9 goes exactly where their header's dat is");
    Check(notSmaller, "header sizes: none smaller than the N64's (the ROM's table)");
}

// ---- every file unpacked ----

void CheckUnpack() {
    Section("D6 Borg files unpacked");
    constexpr size_t kGuard = 16;
    std::vector<u8> out, direct;
    u32 files = 0, packedOk = 0, packedFiles = 0, guardOk = 0;
    u64 total = 0;
    s32 firstBad = -1;
    for (s32 i = 0; i < kFiles; i++) {
        alignas(8) BorgListing l;
        GetBorgItemInfo(&l, i);
        // through the game's decompressBorg, with guard bytes after the room it is given
        out.assign(l.uncompressed + kGuard, 0xA5);
        decompressBorg((u8*)borgFilesPointer + l.Offset, l.compressed, out.data(), l.uncompressed, l.Compression);
        bool guard = true;
        for (size_t k = 0; k < kGuard; k++)
            if (out[l.uncompressed + k] != 0xA5) guard = false;
        if (guard) guardOk++;
        bool ok = guard;
        if (l.Compression == Compress_LZB) {
            // and directly, for the unpacked size and how much input it used: the listed packed size is rounded up to
            // 8 bytes with zeros (the game ignores the unpacker's result), so find the exact length (result 0)
            packedFiles++;
            const u8* src = Rom::Data() + kFilesRom + l.Offset;
            s32 used = -1, ret = 0;
            u32 olen = 0;
            for (s32 k = 0; k < 8 && k < l.compressed && used < 0; k++) {
                direct.assign(l.uncompressed + kGuard, 0);
                olen = 0;
                ret = decompress_LZB((u8*)src, l.compressed - k, direct.data(), &olen);
                if (ret == 0) used = l.compressed - k;
            }
            bool zeros = used >= 0;
            for (s32 k = used; zeros && k < l.compressed; k++)
                if (src[k] != 0) zeros = false;
            bool exact = used >= 0 && zeros && olen == (u32)l.uncompressed && (l.compressed % 8) == 0 &&
                         memcmp(direct.data(), out.data(), l.uncompressed) == 0;
            if (exact) packedOk++;
            ok = ok && exact;
            if (!exact && firstBad < 0)
                Line("    file %d: LZB result %d, %u bytes (listed %d), input used %d of %d", i, ret, olen, l.uncompressed,
                     used, l.compressed);
        } else if (memcmp(out.data(), Rom::Data() + kFilesRom + l.Offset, l.uncompressed) != 0) {
            ok = false;
        }
        if (!ok && firstBad < 0) firstBad = i;
        files++;
        total += l.uncompressed;
    }
    Check(guardOk == files, "all %u files unpacked through decompressBorg; none wrote past its room (%u ok)", files, guardOk);
    Check(packedOk == packedFiles,
          "all %u LZB files unpack to exactly their listed size; each uses all its input but 0-7 zero bytes of padding "
          "(the packed sizes are rounded up to 8) (%u ok)%s", packedFiles,
          packedOk, firstBad >= 0 ? "; see the first bad file above" : "");
    Check(firstBad < 0, "%llu bytes unpacked in all; plain files copied as they are", (unsigned long long)total);
}

// ---- the asset pipeline ----

typedef void (*FreeFn)(void*);

// Each type's sanity check of one loaded file (on the data in its PC layout), and its free function.
struct TypeSweep {
    int type;
    FreeFn free;
    // `n64` is the file unpacked as in the ROM (big-endian), to compare the converted data with
    bool (*sane)(borgHeader* header, const std::vector<u8>& n64, char* why, size_t whyLen);
    // The game only loads this type as private copies (setBorgFlag first), and its free function relies on that:
    // the sweep then loads two private copies instead of a shared pair.
    bool privateOnly = false;
};

// True during the first sanity check of each file in a sweep (for counting things once per file).
bool gSweepFirstOfFile;

// The file unpacked through the game's decompressBorg, in its N64 layout.
std::vector<u8> UnpackN64(s32 index) {
    alignas(8) BorgListing l;
    GetBorgItemInfo(&l, index);
    std::vector<u8> out(l.uncompressed);
    decompressBorg((u8*)borgFilesPointer + l.Offset, l.compressed, out.data(), l.uncompressed, l.Compression);
    return out;
}

float BeF32(const u8* p) {
    u32 bits = Port_ReadBe32(p);
    float f;
    memcpy(&f, &bits, 4);
    return f;
}

bool LightSane(borgHeader* header, const std::vector<u8>& n64, char* why, size_t whyLen) {
    const Borg4Data& d = ((Borg4Header*)header)->dat;
    if (d.unk0 != BeF32(&n64[0]) || d.red != BeF32(&n64[4]) || d.green != BeF32(&n64[8]) || d.blue != BeF32(&n64[12]) ||
        memcmp(d.unk14, &n64[20], 4) != 0) {
        snprintf(why, whyLen, "its values differ from the file's");
        return false;
    }
    const float v[4] = { d.unk0, d.red, d.green, d.blue };
    for (float f : v)
        if (!std::isfinite(f) || f < 0.0f || f > 16.0f) {
            snprintf(why, whyLen, "a value of %g (not a colour)", f);
            return false;
        }
    if (d.l != nullptr) {
        snprintf(why, whyLen, "its Light pointer is set before any scene uses it");
        return false;
    }
    return true;
}

// Pictures: the header equals the file's, both pointers point into the loaded block where the file had them,
// and the palette and pixels are the file's bytes, unchanged.
u32 gPictureFormats[10];
bool PictureSane(borgHeader* header, const std::vector<u8>& n64, char* why, size_t whyLen) {
    const Borg8Data& d = ((Borg8Header*)header)->dat;
    const u8* base = (const u8*)&d;
    const size_t move = sizeof(Borg8Data) - 16;
    if (d.format != Port_ReadBe16(&n64[0]) || d.Width != Port_ReadBe16(&n64[2]) || d.Height != Port_ReadBe16(&n64[4]) ||
        d.unk06 != Port_ReadBe16(&n64[6])) {
        snprintf(why, whyLen, "its header differs from the file's");
        return false;
    }
    u32 bits = d.format == BORG8_RBGA32 ? 32 : d.format <= BORG8_IA16 ? 16 : d.format <= BORG8_I8 ? 8 : 4;
    size_t pixels = ((size_t)d.Width * d.Height * bits + 7) / 8;
    u32 off = Port_ReadBe32(&n64[12]);
    if ((const u8*)d.offset != base + off + move || memcmp(d.offset, &n64[off], pixels) != 0) {
        snprintf(why, whyLen, "its pixels are not the file's (%ux%u, format %u)", d.Width, d.Height, d.format);
        return false;
    }
    bool ci = d.format == BORG8_CI8 || d.format == BORG8_CI4;
    if (ci) {
        u32 pal = Port_ReadBe32(&n64[8]);
        size_t palBytes = d.format == BORG8_CI8 ? 512 : 32;
        if ((const u8*)d.palette != base + pal + move || memcmp(d.palette, &n64[pal], palBytes) != 0) {
            snprintf(why, whyLen, "its palette is not the file's");
            return false;
        }
    } else if (d.palette != nullptr) {
        snprintf(why, whyLen, "format %u has a palette pointer", d.format);
        return false;
    }
    if (d.format < 10) gPictureFormats[d.format]++;
    return true;
}

// Textures: the header equals the file's, the pointers point where the file had them, the palette is the file's,
// and the pixels are the file's once put back in TMEM order (the converter un-swaps the odd rows). Also measures
// whether plain row order is the smoother one (odd rows against their neighbours), per texture.
u32 gTexSmoother, gTexRougher, gTexFlat;

u64 RowDiff(const u8* a, const u8* b, u32 bytes, bool four) {
    u64 d = 0;
    for (u32 i = 0; i < bytes; i++) {
        if (four) d += (u64)abs((a[i] >> 4) - (b[i] >> 4)) + (u64)abs((a[i] & 15) - (b[i] & 15));
        else d += (u64)abs(a[i] - b[i]);
    }
    return d;
}

bool TextureSane(borgHeader* header, const std::vector<u8>& n64, char* why, size_t whyLen) {
    Borg1Header* h = (Borg1Header*)header;
    const Borg1Data& d = *h->dat;
    const u8* base = (const u8*)&d;
    const size_t move = sizeof(Borg1Data) - 24;
    if (d.type != Port_ReadBe16(&n64[0]) || (d.flag != Port_ReadBe16(&n64[2])) || d.Width != n64[4] ||
        d.Height != n64[5] || d.lods != n64[6] || d.move != n64[7] || d.dList != nullptr || d.unk14 != Port_ReadBe32(&n64[20])) {
        snprintf(why, whyLen, "its header differs from the file's");
        return false;
    }
    s32 depth = GetN64ImageDimension((s16)d.type);
    u32 bmp = Port_ReadBe32(&n64[12]), pal = Port_ReadBe32(&n64[16]);
    size_t pixels = 0;
    for (u32 w = d.Width, hh = d.Height, i = 0; (s32)i <= (s8)d.lods; i++, w = half(w), hh = half(hh))
        pixels += GetBitmapSize(w, hh, depth);
    const u8* shown = d.bmp;   // a procedural texture shows its own copy (bitmapA8 is the file's block)
    if ((const u8*)h->bitmapA != base + bmp + move) {
        snprintf(why, whyLen, "its bitmap is not where the file had it");
        return false;
    }
    std::vector<u8> tmem((const u8*)h->bitmapA, (const u8*)h->bitmapA + pixels);
    Port_TextureFromTmemOrder(tmem.data(), d.type, d.Width, d.Height, (s8)d.lods);
    if (memcmp(tmem.data(), &n64[bmp], pixels) != 0) {
        snprintf(why, whyLen, "its pixels, put back in TMEM order, are not the file's (%ux%u type %u)", d.Width, d.Height,
                 d.type);
        return false;
    }
    if (shown != h->bitmapA && shown != h->bitmapB) {
        snprintf(why, whyLen, "it shows neither of its bitmaps");
        return false;
    }
    if (pal) {
        size_t palBytes = d.type == B1_CI8 ? 512 : d.type == B1_CI4 ? 32 : 0;
        if ((const u8*)d.pallette != base + pal + move || (palBytes && memcmp(d.pallette, &n64[pal], palBytes) != 0)) {
            snprintf(why, whyLen, "its palette is not the file's");
            return false;
        }
    } else if (d.pallette != nullptr) {
        snprintf(why, whyLen, "it has a palette pointer the file didn't");
        return false;
    }
    // smoothness of the first level, once per file (shared load only: index != -1, or a private one)
    u32 row = GetBitmapSize(d.Width, 1, depth);
    if (header->index != -1 && d.Height >= 3 && row >= 8) {
        bool four = depth == -1;
        const u8* p = (const u8*)h->bitmapA;
        u64 plain = 0, file = 0;
        for (u32 y = 1; y + 1 < d.Height; y += 2) {
            plain += RowDiff(p + y * row, p + (y - 1) * row, row, four) + RowDiff(p + y * row, p + (y + 1) * row, row, four);
            const u8* t = tmem.data() + y * row;
            file += RowDiff(t, p + (y - 1) * row, row, four) + RowDiff(t, p + (y + 1) * row, row, four);
        }
        if (plain * 10 < file * 8) gTexSmoother++;
        else if (file * 10 < plain * 8) gTexRougher++;
        else gTexFlat++;
    }
    return true;
}

// Samples: the header equals the file's, the wave pointer is where the file had it, the wave data is the file's
// bytes. For 16-bit samples, also measures the byte order: read big-endian, neighbouring samples should differ far
// less than read little-endian (sound is smooth; a wrong byte order is noise).
u32 gSampleBe, gSampleLe, gSampleUnclear, gSample8;
bool SampleSane(borgHeader* header, const std::vector<u8>& n64, char* why, size_t whyLen) {
    const Borg11Data& d = *((Borg11Header*)header)->dat;
    const u8* base = (const u8*)&d;
    u32 wav = Port_ReadBe32(&n64[12]);
    if (d.flag != Port_ReadBe32(&n64[0]) || d.len != Port_ReadBe32(&n64[4]) || d.samples != Port_ReadBe32(&n64[8])) {
        snprintf(why, whyLen, "its header differs from the file's");
        return false;
    }
    if (d.wav != base + wav + (sizeof(Borg11Data) - 16) || memcmp(d.wav, &n64[wav], d.len) != 0) {
        snprintf(why, whyLen, "its wave data is not the file's");
        return false;
    }
    if (header->index != -1) {   // once per file
        if (d.flag & BORG11_16BE) {
            u64 be = 0, le = 0;
            for (u32 i = 1; i < d.samples; i++) {
                const u8* p = d.wav + 2 * i;
                be += (u64)abs((s16)(p[0] << 8 | p[1]) - (s16)(p[-2] << 8 | p[-1]));
                le += (u64)abs((s16)(p[1] << 8 | p[0]) - (s16)(p[-1] << 8 | p[-2]));
            }
            if (be * 2 < le) gSampleBe++;
            else if (le * 2 < be) gSampleLe++;
            else gSampleUnclear++;
        } else {
            gSample8++;
        }
    }
    return true;
}

// Music: the header and every instrument entry equal the file's, the channel data is the file's bytes, and each
// instrument is the loaded sample the file names, with its entry pointing at that sample's data.
u32 gMusicInstruments;
bool MusicSane(borgHeader* header, const std::vector<u8>& n64, char* why, size_t whyLen) {
    const Borg12Data& d = *((Borg12Header*)header)->dat;
    const Borg12Sub& s = d.sub;
    u32 count = Port_ReadBe32(&n64[0x0C]);
    if (d.unk4 != Port_ReadBe32(&n64[4]) || s.channelCount != Port_ReadBe32(&n64[8]) || (u32)s.instrument_count != count ||
        s.dataSize != Port_ReadBe32(&n64[0x10]) || s.byteIndex != Port_ReadBe32(&n64[0x14])) {
        snprintf(why, whyLen, "its header differs from the file's");
        return false;
    }
    u32 channels = Port_ReadBe32(&n64[0x1C]), entries = Port_ReadBe32(&n64[0x18]), list = Port_ReadBe32(&n64[0]);
    if (memcmp(s.channelDat, &n64[channels], s.dataSize) != 0) {
        snprintf(why, whyLen, "its channel data is not the file's");
        return false;
    }
    for (u32 i = 0; i < count; i++) {
        const u8* e = &n64[entries + 16 * i];
        const dcmStruct2& ent = s.ptr0x18[i];
        u32 number = Port_ReadBe32(&n64[list + 4 * i]);
        const Borg11Header* inst = d.intrumentsP[i];
        if (ent.sampleStart != Port_ReadBe32(e + 4) || ent.sampleEnd != Port_ReadBe32(e + 8) || memcmp(ent.loops, e + 12, 4)) {
            snprintf(why, whyLen, "instrument entry %u differs from the file's", i);
            return false;
        }
        if (!inst || inst->head.index != (s32)number || ent.instrumentDat != inst->dat) {
            snprintf(why, whyLen, "instrument %u is not the loaded sample %u", i, number);
            return false;
        }
    }
    if (header->index != -1) gMusicInstruments += count;
    return true;
}

// Dialogue: the header, every script line and every actor equal the file's (numbers read big-endian), the text is
// the file's bytes, every line's text and children point inside the script, and the actor table is made.
u32 gDialogueLines, gDialogueActors, gDialogueActorSlots;   // slots: actors whose player slot isn't 0 in the file
// K2 (B03): the battle commands of every dialogue (battlefield, approach, ambush byte, monsters), for the listing.
struct DialogueBattleOp { u16 file; u8 line, com; u16 val; };
// K11d: AMANN_FIND_FLAGS=<n>,<n>,... lists every dialogue line and map object that names one of those event flags
// (a finder for tracing a reported scene to its map cell and dialogue; report lines only).
std::vector<u16> gFindFlags;
bool FindFlag(u32 v) {
    for (u16 f : gFindFlags) if (f == v) return true;
    return false;
}
struct FlagRef { u16 file; s32 line; u16 kind; u32 a, b; vec3f pos; float size; u32 extra; u16 trig[3] = {0, 0, 0}; };
std::vector<FlagRef> gFlagRefs;
// K11e: AMANN_FIND_VALUES=<n>,... lists every dialogue line with a command whose value is one of them (any command:
// an entity ID for AddMember/CheckMemberInParty, an item for TakeItem, ...); AMANN_DUMP_DIALOGUE=<file>,... prints
// those dialogues whole (each line: text, commands, the value range, the lines that can follow).
std::vector<u16> gFindValues, gDumpDialogues, gListMaps;   // K11h: AMANN_LIST_MAP=<map file>,... lists its objects
std::vector<u16> gRecruits;   // K11f (B25): every character a dialogue adds to the party
struct ChestNote { u16 file, object, openFlag, explodeFlag; vec3f pos; };   // K11k (B26): every container, once per file
std::vector<ChestNote> gChests;
std::vector<std::pair<u16, u16>> gDialogueSetFlags;
std::vector<bool> gDataValues(65536);
u32 gFreeFlagCount;
std::string gFindText;   // K11m
struct Floater { u16 file, object; vec3f pos; float gap; u32 model; };   // K11o (B14)
std::vector<Floater> gFloaters;
std::map<u32, u32> gModelUses;   // K11o: scene objects per model
// Does `text` hold `word`, in any case? (portable: MSVC has no strcasestr)
bool ContainsNoCase(const char* text, const std::string& word) {
    if (word.empty()) return false;
    for (const char* t = text; *t; t++) {
        size_t k = 0;
        while (k < word.size() && t[k] && tolower((unsigned char)t[k]) == tolower((unsigned char)word[k])) k++;
        if (k == word.size()) return true;
    }
    return false;
}
struct Placement { u16 file, object, kind, dialogue; vec3f pos; float size; u16 bits, a, b, c; };   // K11m
std::vector<Placement> gPlacements;   // K11k: every 16-bit value the dialogues and map objects hold (a flag could be any)   // K11k: (flag, dialogue file) of every SetFlag command
bool InList(const std::vector<u16>& v, u32 x) {
    for (u16 f : v) if (f == x) return true;
    return false;
}
std::vector<DialogueBattleOp> gDialogueBattleOps;
u32 gDialogueBattleOpsBad;
bool DialogueSane(borgHeader* header, const std::vector<u8>& n64, char* why, size_t whyLen) {
    const Borg13Header* h = (const Borg13Header*)header;
    const Borg13Data& d = *h->dat;
    u32 commands = Port_ReadBe32(&n64[0]), actors = Port_ReadBe32(&n64[4]), text = Port_ReadBe32(&n64[8]);
    if (d.ID != Port_ReadBe16(&n64[0x0C]) || d.flag != Port_ReadBe16(&n64[0x0E]) || d.baseTextSize != Port_ReadBe16(&n64[0x10]) ||
        d.CmdCount != n64[0x12] || d.ActorCount != n64[0x13] || d.start_func != n64[0x14] || d.libraryType != n64[0x15]) {
        snprintf(why, whyLen, "its header differs from the file's");
        return false;
    }
    if (memcmp(d.text, &n64[text], d.baseTextSize) != 0) {
        snprintf(why, whyLen, "its text is not the file's");
        return false;
    }
    for (u32 i = 0; i < d.CmdCount; i++) {
        const borg13command& c = d.commands_pointer[i];
        const u8* r = &n64[commands + 0x38 * i];
        bool same = c.text_marker == (s16)Port_ReadBe16(r + 0x20) && c.minValue == Port_ReadBe16(r + 0x24) &&
                    c.maxValue == Port_ReadBe16(r + 0x26) && c.unk34 == Port_ReadBe32(r + 0x34) && c.unk0x22 == r[0x22] &&
                    c.unk0x23 == r[0x23] && !memcmp(c.children, r + 0x28, 8) && c.unk30 == r[0x30] &&
                    (c.bitmask & 0x7F) == (r[0x31] & 0x7F) && c.unk0x32 == r[0x32] && c.unk0x33 == r[0x33];
        for (int o = 0; o < 4; o++) {
            const u8* e = r + 8 * o;
            same = same && c.ops[o].val == Port_ReadBe16(e) && c.ops[o].com == e[2] && c.ops[o].unk2 == e[3] &&
                   c.ops[o].unk4 == Port_ReadBe32(e + 4);
        }
        if (!same) {
            snprintf(why, whyLen, "script line %u differs from the file's", i);
            return false;
        }
        // the line's text through the game's own get_borg_13_text: readable, and ending inside the text
        const char* t = get_borg_13_text((Borg13Data*)&d, (u8)i);
        size_t room = (size_t)(d.text + d.baseTextSize - t), len = strnlen(t, room);
        bool readable = len < room;
        for (size_t k = 0; k < len && readable; k++)
            if ((u8)t[k] < 0x20 && t[k] != '\n') readable = false;
        if (!readable) {
            snprintf(why, whyLen, "script line %u's text isn't readable text ending inside the file's text", i);
            return false;
        }
        for (u8 child : c.children)
            if (child != 0xFF && child >= d.CmdCount) {
                snprintf(why, whyLen, "script line %u leads to line %u of %u", i, child, d.CmdCount);
                return false;
            }
        if (gSweepFirstOfFile && header->index >= 0 && !gFindValues.empty())   // K11e: the value finder
            for (int o = 0; o < 4; o++)
                if (c.ops[o].com && InList(gFindValues, c.ops[o].val))
                    Line("    value %u (0x%04X): dialogue %u line %u, command %u", c.ops[o].val, c.ops[o].val, header->index, i, c.ops[o].com);
        if (gSweepFirstOfFile && header->index >= 0 && !gFindText.empty()) {   // K11m: AMANN_FIND_TEXT=<words>
            const char* txt = get_borg_13_text((Borg13Data*)&d, (u8)i);
            if (ContainsNoCase(txt, gFindText)) Line("    text: dialogue %u line %u: %.120s", header->index, i, txt);
        }
        if (gSweepFirstOfFile && header->index >= 0 && InList(gDumpDialogues, (u32)header->index)) {   // K11e: the dump
            char ops[200] = "", kids[64] = "";
            if (i == 0) Line("    dialogue %u has data ID %u, kind %u", header->index, d.ID, d.start_func);   // (the game's "dialogue <ID> line" log lines name this ID; kind: 0 map talk, 1 map scene, 2 background scene, 3 one-liner, 4 full-screen)
            for (int o = 0; o < 4; o++)
                if (c.ops[o].com) snprintf(ops + strlen(ops), sizeof ops - strlen(ops), " [%u %u]", c.ops[o].com, c.ops[o].val);
            for (u8 k : c.children)
                if (k != 0xFF) snprintf(kids + strlen(kids), sizeof kids - strlen(kids), " %u", k);
            const char* txt = get_borg_13_text((Borg13Data*)&d, (u8)i);
            Line("    dialogue %u line %3u type %u range %u-%u ops%s next%s: %.90s", header->index, i, c.bitmask & 7, c.minValue,
                 c.maxValue, ops, kids, txt);
        }
        if (gSweepFirstOfFile && header->index >= 0 && i == 0 && !gFindFlags.empty() && FindFlag(d.flag))   // K11m: a scene's end flag
            gFlagRefs.push_back({(u16)header->index, -1, 0xFFFF, B13Com_SetFlag, d.flag});
        if (gSweepFirstOfFile && header->index >= 0) {   // K11k: every value a command holds
            for (int o = 0; o < 4; o++) gDataValues[c.ops[o].val] = true;
            gDataValues[d.flag] = true;
        }
        if (gSweepFirstOfFile && header->index >= 0)   // K11k: the flags dialogues set
            for (int o = 0; o < 4; o++)
                if (c.ops[o].com == B13Com_SetFlag) gDialogueSetFlags.push_back({c.ops[o].val, (u16)header->index});
        if (gSweepFirstOfFile && header->index >= 0)   // K11f: who dialogues recruit
            for (int o = 0; o < 4; o++)
                if (c.ops[o].com == B13Com_AddMember && !InList(gRecruits, c.ops[o].val)) gRecruits.push_back(c.ops[o].val);
        if (gSweepFirstOfFile && header->index >= 0 && !gFindFlags.empty())   // K11d: the flag finder
            for (int o = 0; o < 4; o++)
                if (FindFlag(c.ops[o].val) && (c.ops[o].com == B13Com_CheckEventFlag || c.ops[o].com == B13Com_SetFlag || c.ops[o].com == B13Com_UnsetFlag)) gFlagRefs.push_back({(u16)header->index, (s32)i, 0xFFFF, c.ops[o].com, c.ops[o].val});
        // K2 (B03): a dialogue's battle commands (the values the game applies without a check)
        if (gSweepFirstOfFile && header->index >= 0)
            for (int o = 0; o < 4; o++) {
                u8 com = c.ops[o].com;
                u16 v = c.ops[o].val;
                if (com == B13Com_SetBattlefield || com == B13Com_setAniByte || com == B13Com_SetCollideByte || com == B13Com_LoadMonster) {
                    gDialogueBattleOps.push_back({(u16)header->index, (u8)i, com, v});
                    bool bad = (com == B13Com_SetBattlefield && v > 27) || (com == B13Com_setAniByte && v > 3) || (com == B13Com_SetCollideByte && v > 2);
                    if (bad) gDialogueBattleOpsBad++;
                }
            }
    }
    for (u32 a = 0; a < d.ActorCount; a++)
        for (int k = 0; k < 4; k++)
            if (d.actors[a][k] != Port_ReadBe16(&n64[actors + 8 * a + 2 * k])) {
                snprintf(why, whyLen, "actor %u differs from the file's", a);
                return false;
            }
    if ((d.ActorCount != 0) != (h->actorTable != nullptr)) {
        snprintf(why, whyLen, "its actor table wasn't made for %u actors", d.ActorCount);
        return false;
    }
    if (header->index != -1) {
        gDialogueLines += d.CmdCount;
        gDialogueActors += d.ActorCount;
        for (u32 a = 0; a < d.ActorCount; a++) gDialogueActorSlots += (d.actors[a][0] | d.actors[a][1]) != 0;
    }
    return true;
}

// Cameras: the floats and the viewport equal the file's (read big-endian), the viewport pointer points at the
// viewport after the data, and the matrix pointer is NULL.
bool CameraSane(borgHeader* header, const std::vector<u8>& n64, char* why, size_t whyLen) {
    const Borg3Data& d = ((Borg3Header*)header)->dat;
    const float f[6] = { d.unk0, d.fovy, d.nearplane, d.farplane, d.unk10, d.aspect };
    for (int i = 0; i < 6; i++)
        if (f[i] != BeF32(&n64[4 * i])) {
            snprintf(why, whyLen, "its float %d differs from the file's", i);
            return false;
        }
    u32 vp = Port_ReadBe32(&n64[24]);
    if ((const u8*)d.viewportP != (const u8*)&d + vp + (sizeof(Borg3Data) - 32) || d.mtx_ != nullptr) {
        snprintf(why, whyLen, "its viewport or matrix pointer is wrong");
        return false;
    }
    for (int i = 0; i < 4; i++)
        if (d.viewportP->vp.vscale[i] != (s16)Port_ReadBe16(&n64[vp + 2 * i]) ||
            d.viewportP->vp.vtrans[i] != (s16)Port_ReadBe16(&n64[vp + 8 + 2 * i])) {
            snprintf(why, whyLen, "its viewport differs from the file's");
            return false;
        }
    if (header->index != -1)
        Line("    camera %d: fov %g, near %g, far %g, aspect %g, viewport scale %d x %d, centre %d, %d", header->index,
             d.fovy, d.nearplane, d.farplane, d.aspect, d.viewportP->vp.vscale[0], d.viewportP->vp.vscale[1],
             d.viewportP->vp.vtrans[0], d.viewportP->vp.vtrans[1]);
    return true;
}

// Animations: the whole tree (tracks, channels, key frames and their values) equals the file's, walked through the
// loaded pointers; and borg6_func_b made the playback state (one Borg6Struct4 per track, weight 1). 102 animations
// in the ROM have no tracks.
u64 gAnimKeys, gAnimValues;
bool AnimationSane(borgHeader* header, const std::vector<u8>& n64, char* why, size_t whyLen) {
    const Borg6Header* h = (const Borg6Header*)header;
    const Borg6Data& d = *h->dat;
    u32 tracksAt = Port_ReadBe32(&n64[8]);
    if (d.borg5 != Port_ReadBe32(&n64[0]) || (u32)d.struct1Count != Port_ReadBe32(&n64[4]) ||
        (u32)d.aniLength != Port_ReadBe32(&n64[12]) || (d.struct1Count > 0 && !h->struct4) || h->weight != 1.0f) {
        // (an animation with no tracks gets no playback state: HALLOC(0) is NULL, as on the N64)
        snprintf(why, whyLen, "its header or playback state differs from the file's");
        return false;
    }
    u64 keys = 0, values = 0;
    for (s32 i = 0; i < d.struct1Count; i++) {
        const Borg6Struct1& T = d.struct1[i];
        const u8* t = &n64[tracksAt + 0x18 * i];
        if (T.borgInd != Port_ReadBe32(t) || T.type != Port_ReadBe32(t + 4) || (uintptr_t)T.target != Port_ReadBe32(t + 8) ||
            T.channelMask != Port_ReadBe32(t + 12) || T.struct2Count != Port_ReadBe32(t + 16) || h->struct4[i].struct1 != &T) {
            snprintf(why, whyLen, "track %d differs from the file's", i);
            return false;
        }
        u32 chAt = Port_ReadBe32(t + 20);
        for (u32 j = 0; j < T.struct2Count; j++) {
            const Borg6Struct2& C = T.struct2[j];
            const u8* c = &n64[chAt + 16 * j];
            if (C.lastFrame != (s16)Port_ReadBe16(c) || C.unk2 != (s16)Port_ReadBe16(c + 2) || C.loopType != (s32)Port_ReadBe32(c + 8) ||
                C.unkc != Port_ReadBe32(c + 12)) {
                snprintf(why, whyLen, "track %d channel %u differs from the file's", i, j);
                return false;
            }
            u32 keyAt = Port_ReadBe32(c + 4);
            for (u32 k = 0;; k++) {
                const Borg6Struct3& K = C.struct3[k];
                const u8* e = &n64[keyAt + 8 * k];
                if (K.frame != Port_ReadBe16(e) || K.mask != (s16)Port_ReadBe16(e + 2)) {
                    snprintf(why, whyLen, "track %d channel %u key %u differs from the file's", i, j, k);
                    return false;
                }
                u32 vAt = Port_ReadBe32(e + 4), n = 0;
                for (int b = 0; b < 4; b++)
                    if (K.mask & (1 << b)) {
                        if (K.values[n] != BeF32(&n64[vAt + 4 * n])) {
                            snprintf(why, whyLen, "track %d channel %u key %u value %u differs from the file's", i, j, k, n);
                            return false;
                        }
                        n++;
                    }
                keys++;
                values += n;
                if ((s16)K.frame == C.lastFrame) break;
            }
        }
    }
    if (header->index != -1) {
        gAnimKeys += keys;
        gAnimValues += values;
    }
    return true;
}

// Animated objects (the game loads them only as private copies: loadBorg7): the header, every set and its
// branches equal the file's; borg7_func_b made the sets table and
// loaded the first set's animation (the file it names, cached in slot 0); the current set is firstSet.
u32 gAnimSets, gAnimBranches, gAnimBadBranches;
bool AnimatedObjectSane(borgHeader* header, const std::vector<u8>& n64, char* why, size_t whyLen) {
    const Borg7Header* h = (const Borg7Header*)header;
    const Borg7Data& d = h->dat;
    if (d.transformIndex != Port_ReadBe32(&n64[0]) || (u32)d.subCount != Port_ReadBe32(&n64[4]) ||
        (u32)d.firstSet != Port_ReadBe32(&n64[8])) {
        snprintf(why, whyLen, "its header differs from the file's");
        return false;
    }
    u32 branches = 0;
    for (int i = 0; i < d.subCount; i++) {
        const Borg7Struct1& s = d.sub[i];
        const u8* r = &n64[12 + 12 * i];
        u32 at = Port_ReadBe32(r + 8);
        if (s.borg6 != Port_ReadBe32(r) || s.flag != Port_ReadBe16(r + 4) || s.subSubCount != (s16)Port_ReadBe16(r + 6) ||
            (s.subSubCount && memcmp(s.p, &n64[at], 4 * s.subSubCount) != 0)) {
            snprintf(why, whyLen, "set %d or its branches differ from the file's", i);
            return false;
        }
        if (h->sets[i].sub != &s) {
            snprintf(why, whyLen, "the sets table's entry %d isn't set %d", i, i);
            return false;
        }
        branches += s.subSubCount;
        for (int k = 0; gSweepFirstOfFile && k < s.subSubCount; k++)   // K11f: branches to a set the file doesn't have
            if (s.p[k].toSet < 0 || s.p[k].toSet >= d.subCount) {
                if (gAnimBadBranches < 30)
                    Line("    animation file %d (%d sets): set %d (borg6 %u) branch %d (ani %u, weight %u, flag %u) goes to set %d",
                         header->index, d.subCount, i, s.borg6, k, s.p[k].ani, s.p[k].weight, s.p[k].flag, s.p[k].toSet);
                gAnimBadBranches++;
            }
    }
    const Borg6Header* first = h->aniChache.anis[0];
    if (!first || first->head.index != (s32)d.sub[0].borg6 || h->aniChache.indecies[0] != d.sub[0].borg6 ||
        h->sets[0].b6 != first || h->current != h->sets + d.firstSet) {
        snprintf(why, whyLen, "its first animation or current set isn't set up");
        return false;
    }
    if (gSweepFirstOfFile) {
        gAnimSets += d.subCount;
        gAnimBranches += branches;
    }
    return true;
}

// Geometry: the header, both vertex lists (six 16-bit fields read big-endian, 4 bytes kept), every display list
// command (vertex loads' segment addresses marked with bit 0 for Fast3D), the table and the materials equal the
// file's; borg2_func_b made a 32-command render buffer per list.
u64 gGeoVertices, gGeoCommands;
u32 gGeoLists;
bool GeometrySane(borgHeader* header, const std::vector<u8>& n64, char* why, size_t whyLen) {
    const Borg2Header* h = (const Borg2Header*)header;
    const Borg2Data& d = *h->dat;
    if (d.alpha != BeF32(&n64[0]) || (u32)d.dsplistcount != Port_ReadBe32(&n64[4]) || d.scale != BeF32(&n64[8]) ||
        d.pos.x != BeF32(&n64[0x0C]) || d.rot.z != BeF32(&n64[0x20]) || memcmp(&d.locator, &n64[0x24], 4) ||
        d.hidden != Port_ReadBe32(&n64[0x28]) || d.vertcount != Port_ReadBe32(&n64[0x38]) || d.unk0x3c != nullptr) {
        snprintf(why, whyLen, "its header differs from the file's");
        return false;
    }
    u32 vl = Port_ReadBe32(&n64[0x30]), vl2 = Port_ReadBe32(&n64[0x34]);
    struct { const Vtx* v; u32 at, n; } lists[2] = { { d.vertlist, vl, (vl2 - vl) / 16 }, { d.vertlist2, vl2, d.vertcount } };
    for (auto& l : lists)
        for (u32 i = 0; i < l.n; i++) {
            const Vtx_t& pc = l.v[i].v;
            const u8* r = &n64[l.at + 16 * i];
            bool same = true;   // (N7a: the position is three floats on PC)
            for (int k = 0; k < 3; k++) if (pc.ob[k] != (float)(s16)Port_ReadBe16(r + 2 * k)) same = false;
            if (pc.flag != Port_ReadBe16(r + 6) || pc.tc[0] != (s16)Port_ReadBe16(r + 8) || pc.tc[1] != (s16)Port_ReadBe16(r + 10)) same = false;
            if (!same) {
                snprintf(why, whyLen, "a vertex differs from the file's");
                return false;
            }
            if (memcmp(pc.cn, r + 12, 4)) {
                snprintf(why, whyLen, "a vertex's colour differs from the file's");
                return false;
            }
        }
    u32 table = Port_ReadBe32(&n64[0x2C]), mats = Port_ReadBe32(&n64[0x40]);
    u64 commands = 0;
    for (int i = 0; i < d.dsplistcount; i++) {
        const Gfx* g = d.dsplists[i];
        u32 at = Port_ReadBe32(&n64[table + 4 * i]);
        for (u32 c = 0;; c++) {
            u32 w0 = Port_ReadBe32(&n64[at + 8 * c]), w1 = Port_ReadBe32(&n64[at + 8 * c + 4]);
            uintptr_t want = (w0 >> 24) == 0x01 ? (uintptr_t)((w1 & 0xFF000000u) | ((w1 & 0x00FFFFFF) / 16 * (u32)sizeof(Vtx)) | 1u) : (uintptr_t)w1;   // (N7a: PC-sized vertices)
            if (g[c].words.w0 != w0 || g[c].words.w1 != want) {
                snprintf(why, whyLen, "display list %d command %u differs from the file's", i, c);
                return false;
            }
            commands++;
            if ((w0 >> 24) == 0xDF) break;
        }
        const u8* m = &n64[mats + 20 * i];
        const Borg2Struct& M = d.materials[i];
        if (M.flags != Port_ReadBe32(m) || M.tint.r != BeF32(m + 4) || M.tint.g != BeF32(m + 8) || M.tint.b != BeF32(m + 12) ||
            M.tint.a != BeF32(m + 16)) {
            snprintf(why, whyLen, "material %d differs from the file's", i);
            return false;
        }
        if (!h->dlist || !h->dlist[i] || !h->dlistSet || h->dlistSet[i] != 1) {
            snprintf(why, whyLen, "display list %d has no render buffer", i);
            return false;
        }
    }
    if (gSweepFirstOfFile) {
        gGeoVertices += lists[0].n + lists[1].n;
        gGeoCommands += commands;
        gGeoLists += d.dsplistcount;
    }
    return true;
}

// Models (the game loads them only as private copies: BorgAnimLoadScene): the header, every transform (its links
// pointing at the transforms the file names), the instructions and the particle emitters equal the file's; and
// InitBorgScene loaded what the model names: its camera (private, with its matrices in the model's buffer), every
// light (private, with its Light there), every piece of geometry and every texture (the files named).
u32 gModelParts, gModelLoads, gModelParticles;
bool ModelSane(borgHeader* header, const std::vector<u8>& n64, char* why, size_t whyLen) {
    const Borg5Header* h = (const Borg5Header*)header;
    const Borg5Data& d = h->dat;
    if ((u32)d.transformCount != Port_ReadBe32(&n64[0]) || (u32)d.borg4Count != Port_ReadBe32(&n64[4]) ||
        (u32)d.borg2Count != Port_ReadBe32(&n64[8]) || d.borg1Count != Port_ReadBe32(&n64[12]) ||
        d.instructionCount != Port_ReadBe32(&n64[20]) || d.ParticleCount != Port_ReadBe32(&n64[0x40])) {
        snprintf(why, whyLen, "its counts differ from the file's");
        return false;
    }
    const u8* buf = (const u8*)h->allocedDat;
    u32 tr = Port_ReadBe32(&n64[0x18]);
    for (int i = 0; i < d.transformCount; i++) {
        const Borg5Transform& T = d.transforms[i];
        const u8* t = &n64[tr + 64 * i];
        if (T.flag != Port_ReadBe16(t) || T.mtxOp != t[2] || T.tier != t[3] || T.unk0x8 != Port_ReadBe32(t + 8) ||
            T.rot.x != BeF32(t + 16) || T.pos.y != BeF32(t + 32) || T.scale.z != BeF32(t + 48) || T.pivot.z != BeF32(t + 60) ||
            (const u8*)T.matrices < buf) {
            snprintf(why, whyLen, "transform %d differs from the file's", i);
            return false;
        }
        u32 lk = Port_ReadBe32(t + 4);
        for (int j = 0; j < T.tier; j++)
            if (T.links[j] != &d.transforms[Port_ReadBe32(&n64[lk + 4 * j])]) {
                snprintf(why, whyLen, "transform %d's link %d isn't the transform the file names", i, j);
                return false;
            }
    }
    u32 ins = Port_ReadBe32(&n64[0x38]);
    for (u32 k = 0; k < d.instructionCount; k++)
        if (d.instructions[k] != Port_ReadBe16(&n64[ins + 2 * k])) {
            snprintf(why, whyLen, "instruction %u differs from the file's", k);
            return false;
        }
    u32 pd = Port_ReadBe32(&n64[0x3C]);
    for (u32 k = 0; k < d.ParticleCount; k++) {
        const Borg5_particle& P = d.ParticleDat[k];
        const u8* r = &n64[pd + 0xC0 * k];
        if (P.locator0 != Port_ReadBe16(r) || P.flagE != Port_ReadBe16(r + 14) || P.emmiSpeed != BeF32(r + 16) ||
            P.count != Port_ReadBe16(r + 26) || P.pos.x != BeF32(r + 28) || P.unk40 != Port_ReadBe32(r + 64) ||
            P.colVA.r != BeF32(r + 68) || P.scaleValC != BeF32(r + 156) || memcmp(&P.colRandLo, r + 160, 32)) {
            snprintf(why, whyLen, "particle emitter %u differs from the file's", k);
            return false;
        }
    }
    // what InitBorgScene loaded
    s32 camera = (s32)Port_ReadBe32(&n64[0x24]);
    if (camera != -1 && (!d.borg3P || d.borg3P->head.index != -1 || (const u8*)d.borg3P->dat.mtx_ < buf)) {
        snprintf(why, whyLen, "its camera wasn't loaded (a private copy with its matrices)");
        return false;
    }
    struct { u32 at; u32 n; int type; } lists[3] = { { Port_ReadBe32(&n64[0x28]), d.borg4Count, 4 },
                                                     { Port_ReadBe32(&n64[0x2C]), (u32)d.borg2Count, 2 },
                                                     { Port_ReadBe32(&n64[0x30]), d.borg1Count, 1 } };
    for (auto& l : lists)
        for (u32 k = 0; k < l.n; k++) {
            u32 number = Port_ReadBe32(&n64[l.at + 4 * k]);
            const borgHeader* part = l.type == 4 ? (const borgHeader*)d.borg4p[k]
                                   : l.type == 2 ? (const borgHeader*)d.borg2p[k] : (const borgHeader*)d.borg1p[k];
            bool ok = part != nullptr;
            if (ok && l.type == 4) ok = part->index == -1 && (const u8*)((const Borg4Header*)part)->dat.l >= buf;
            if (ok && l.type == 2) ok = part->index == (s32)number;
            if (ok && l.type == 1) ok = part->index == (s32)number || part->index == -1;   // (procedural: private)
            if (!ok) {
                snprintf(why, whyLen, "its %s %u (file %u) wasn't loaded", l.type == 4 ? "light" : l.type == 2 ? "geometry" : "texture",
                         k, number);
                return false;
            }
        }
    if (gSweepFirstOfFile) {
        gModelParts += d.transformCount;
        gModelLoads += (camera != -1) + d.borg4Count + d.borg2Count + d.borg1Count;
        gModelParticles += d.ParticleCount;
    }
    return true;
}

// Maps: the header, both index lists, the vertices, every triangle (its vertex pointers into the vertex list at the
// file's offsets), every section (its lists inside the index lists) and every object's header equal the file's. The
// objects' contents are checked by what they mean: a sound names a music file, a dialogue a dialogue file, scenery
// a model or an animated object; reference points' and teleporters' names are readable; a container's gold, a
// monster party's dialogue, a camera's aim and a trigger's type equal the file's (read big-endian at N64 offsets).
u32 gMapTriangles, gMapObjects, gMapKinds[13], gMapRefs;
// K2 (B03): every monster party on every map, for the listing (which cell has which enemies).
struct MonsterPartyNote { u16 file, object; monsterparty_dat party; vec3f pos; u16 bits, flagA, flagB, flagC; };
std::vector<MonsterPartyNote> gMonsterParties;
bool ReadableName(const char* s, size_t n) {
    size_t len = strnlen(s, n);
    for (size_t i = 0; i < len; i++)
        if ((u8)s[i] < 0x20 || (u8)s[i] > 0x7E) return false;
    return true;
}
bool MapSane(borgHeader* header, const std::vector<u8>& n64, char* why, size_t whyLen) {
    const Borg9Data& d = ((Borg9Header*)header)->dat;
    u32 off[8];
    for (int i = 0; i < 8; i++) off[i] = Port_ReadBe32(&n64[0x2C + 4 * i]);
    if (d.floatsA.x != BeF32(&n64[0]) || d.floatsB.y != BeF32(&n64[16]) || d.shortA != Port_ReadBe16(&n64[0x1C]) ||
        d.borghpys_count != Port_ReadBe16(&n64[0x24]) || d.voxelObjCount != Port_ReadBe16(&n64[0x28]) ||
        d.collideSectionCount != Port_ReadBe16(&n64[0x2A])) {
        snprintf(why, whyLen, "its header differs from the file's");
        return false;
    }
    for (u32 i = 0; i < (off[3] - off[0]) / 2; i++)
        if (((const u16*)d.collideCount)[i] != Port_ReadBe16(&n64[off[0] + 2 * i])) {
            snprintf(why, whyLen, "its index lists differ from the file's");
            return false;
        }
    u32 nv = (off[4] - off[3]) / 12;
    for (u32 i = 0; i < nv; i++)
        if (d.verts[i].x != BeF32(&n64[off[3] + 12 * i]) || d.verts[i].z != BeF32(&n64[off[3] + 12 * i + 8])) {
            snprintf(why, whyLen, "vertex %u differs from the file's", i);
            return false;
        }
    for (u32 i = 0; i < d.borghpys_count; i++) {
        const borg9_phys& T = d.phys_pointer[i];
        const u8* e = &n64[off[4] + 32 * i];
        for (int j = 0; j < 3; j++)
            if (T.verts[j] != (vec3f*)((u8*)d.verts + Port_ReadBe32(e + 4 * j))) {
                snprintf(why, whyLen, "triangle %u's vertex %d isn't the file's", i, j);
                return false;
            }
        if (T.normal.y != BeF32(e + 16) || T.physProp != Port_ReadBe32(e + 24) || T.flags != Port_ReadBe16(e + 28) ||
            T.GroundType != Port_ReadBe16(e + 30)) {
            snprintf(why, whyLen, "triangle %u differs from the file's", i);
            return false;
        }
    }
    for (u32 i = 0; i < d.collideSectionCount; i++) {
        const CollideSection& S = d.collideSections[i];
        const u8* s = &n64[off[7] + 20 * i];
        if ((const u8*)S.collideIndecies != (const u8*)d.collideCount + Port_ReadBe32(s) ||
            (const u8*)S.voxelIndecies != (const u8*)d.lightCount + Port_ReadBe32(s + 8) ||
            S.collideCount != Port_ReadBe16(s + 12) || S.voxelSceneCount != Port_ReadBe16(s + 16) ||
            (S.voxelSceneCount && S.voxelIndecies[S.voxelSceneCount - 1] >= d.voxelObjCount)) {
            snprintf(why, whyLen, "section %u differs from the file's", i);
            return false;
        }
    }
    u32 refs = 0;
    for (u32 i = 0; i < d.voxelObjCount; i++) {
        const voxelObject& V = d.voxelObjs[i];
        const u8* o = &n64[off[6] + 0x6C * i];
        const u8* u = o + 40;
        const voxelHeader& H = V.header;
        if (H.pos.x != BeF32(o) || H.size != BeF32(o + 12) || H.timestamp != Port_ReadBe32(o + 16) ||
            H.Bitfeild != Port_ReadBe16(o + 20) || H.type != Port_ReadBe16(o + 22) || H.LinkID[1] != Port_ReadBe16(o + 26) ||
            H.flagC != Port_ReadBe16(o + 32) || H.ptr0x24 != nullptr) {
            snprintf(why, whyLen, "object %u's header differs from the file's", i);
            return false;
        }
        bool ok = true;
        switch (H.type) {
            case VOXEL_Scene:
                for (int k = 0; k < 3 && k < V.scene.BorgCount; k++) {
                    s16 t = get_borg_listing_type(V.scene.borgArray[k].borgIndex);
                    ok = ok && (t == 5 || t == 7) && V.scene.borgArray[k].renderProx == BeF32(u + 12 * k) &&
                         V.scene.borgArray[k].b7 == nullptr;
                    refs++;
                }
                ok = ok && V.scene.scale.z == BeF32(u + 56) && V.scene.sceneflags == Port_ReadBe16(u + 66);
                break;
            case VOXEL_Container: ok = V.container.Gold == Port_ReadBe16(u + 22) && V.container.LootCat == Port_ReadBe16(u + 16); break;
            case VOXEL_Light: ok = V.light.lightType == Port_ReadBe16(u + 12) && V.light.f1 == BeF32(u + 20); break;
            case VOXEL_Audio: ok = get_borg_listing_type(V.audio.borg12Index) == 12 && V.audio.volume == BeF32(u + 8); refs++; break;
            case VOXEL_WanderNode: ok = V.wander.wanderRadius == BeF32(u + 8) && V.wander.Timer == Port_ReadBe16(u + 20); break;
            case VOXEL_MonsterParty:
                ok = V.monster.enemyEntries[0].enemyID == Port_ReadBe16(u) && V.monster.borg_13 == Port_ReadBe32(u + 52) &&
                     V.monster.maxsize == Port_ReadBe16(u + 0x2A);
                if (gSweepFirstOfFile && header->index >= 0) gMonsterParties.push_back({(u16)header->index, (u16)i, V.monster, H.pos, H.Bitfeild, H.flagA, H.flagB, H.flagC});   // K2
                break;
            case VOXEL_ReferencePoint: ok = ReadableName(V.refpoint.name, 16) && V.refpoint.position.y == BeF32(u + 24); break;
            case VOXEL_Teleporter: ok = ReadableName(V.teleport.name, 16) && V.teleport.secretDoorVal == Port_ReadBe16(u + 26); break;
            case VOXEL_Camera: ok = V.camera.refpoint_ID == Port_ReadBe16(u) && V.camera.vec3_C.z == BeF32(u + 40); break;
            case VOXEL_Dialouge: ok = get_borg_listing_type(V.dialoug.borg_13) == 13 && V.dialoug.RefPointID == Port_ReadBe16(u + 8); refs++; break;
            case VOXEL_Trigger: ok = V.trigger.triggertype == (s16)Port_ReadBe16(u) && V.trigger.flagC == Port_ReadBe16(u + 8); break;
            default: ok = memcmp(V.dat, u, 68) == 0; break;   // savepoint, code: bytes
        }
        if (!ok) {
            snprintf(why, whyLen, "object %u (kind %u) doesn't read as the file's", i, H.type);
            return false;
        }
        if (gSweepFirstOfFile && H.type < 13) gMapKinds[H.type]++;
        if (gSweepFirstOfFile && header->index >= 0) {   // K11k: every 16-bit value of every object
            gDataValues[H.flagA] = gDataValues[H.flagB] = gDataValues[H.flagC] = true;
            for (int k = 0; k + 1 < 68; k += 2) gDataValues[(u16)(V.dat[k] | (V.dat[k + 1] << 8))] = true;
        }
        if (gSweepFirstOfFile && header->index >= 0 && H.type == VOXEL_Scene && d.borghpys_count) {   // K11o (B14): floating models
            // the highest ground triangle under the object's (x, z) that isn't above it
            float best = -1e9f;
            bool any = false;
            for (u32 t = 0; t < d.borghpys_count; t++) {
                const borg9_phys& p = d.phys_pointer[t];
                if (p.normal.y < 0.3f) continue;   // walls and ceilings
                const vec3f &a = *p.verts[0], &b = *p.verts[1], &c = *p.verts[2];
                float d0 = (b.x - a.x) * (H.pos.z - a.z) - (b.z - a.z) * (H.pos.x - a.x);
                float d1 = (c.x - b.x) * (H.pos.z - b.z) - (c.z - b.z) * (H.pos.x - b.x);
                float d2 = (a.x - c.x) * (H.pos.z - c.z) - (a.z - c.z) * (H.pos.x - c.x);
                if (!((d0 >= 0 && d1 >= 0 && d2 >= 0) || (d0 <= 0 && d1 <= 0 && d2 <= 0))) continue;
                if (p.normal.y == 0) continue;
                float y = a.y - (p.normal.x * (H.pos.x - a.x) + p.normal.z * (H.pos.z - a.z)) / p.normal.y;
                if (y <= H.pos.y + 0.25f && y > best) { best = y; any = true; }
            }
            gModelUses[V.scene.borgArray[0].borgIndex]++;
            if (any && H.pos.y - best > 1.5f)
                gFloaters.push_back({(u16)header->index, (u16)i, H.pos, H.pos.y - best, V.scene.borgArray[0].borgIndex});
        }
        if (gSweepFirstOfFile && header->index >= 0 && H.type == VOXEL_Container)   // K11k
            gChests.push_back({(u16)header->index, (u16)i, V.container.openFlag, V.container.explodeFlag, H.pos});
        if (gSweepFirstOfFile && header->index >= 0 && !gDumpDialogues.empty() &&   // K11m: where a dumped dialogue is placed
            ((H.type == VOXEL_Dialouge && InList(gDumpDialogues, V.dialoug.borg_13)) ||
             (H.type == VOXEL_MonsterParty && V.monster.borg_13 && InList(gDumpDialogues, V.monster.borg_13))))
            gPlacements.push_back({(u16)header->index, (u16)i, H.type, (u16)(H.type == VOXEL_Dialouge ? V.dialoug.borg_13 : V.monster.borg_13),
                                   H.pos, H.size, H.Bitfeild, H.flagA, H.flagB, H.flagC});
        if (gSweepFirstOfFile && header->index >= 0 && InList(gListMaps, (u32)header->index)) {   // K11h: one map's objects
            static const char* kKinds[] = {"scene", "container", "light", "audio", "wander node", "monster party", "refpoint",
                                           "teleporter", "camera", "dialogue", "trigger", "savepoint", "code"};
            char more[120] = "";
            if (H.type == VOXEL_Dialouge) snprintf(more, sizeof more, " dialogue %u", V.dialoug.borg_13);
            else if (H.type == VOXEL_Trigger) snprintf(more, sizeof more, " trigger type %d flags %u %u %u", V.trigger.triggertype, V.trigger.flagA, V.trigger.flagB, V.trigger.flagC);
            else if (H.type == VOXEL_MonsterParty) snprintf(more, sizeof more, " avatar %04X dialogue %u", V.monster.entityID, V.monster.borg_13);
            else if (H.type == VOXEL_Container)
                snprintf(more, sizeof more, " opened flag %u exploded %u, loot %04X item %04X gold %u, type %u, lock %u trap %u",
                         V.container.openFlag, V.container.explodeFlag, V.container.LootCat, V.container.item, V.container.Gold,
                         V.container.LootType, V.container.LockLV, V.container.trap_lv);
            Line("    map file %d object %u: %s at (%.1f, %.1f, %.1f) size %.1f, bits %04X, flags A %u B %u C %u;%s", header->index, i,
                 H.type < 13 ? kKinds[H.type] : "?", H.pos.x, H.pos.y, H.pos.z, H.size, H.Bitfeild, H.flagA, H.flagB, H.flagC, more);
        }
        if (gSweepFirstOfFile && header->index >= 0 && !gFindFlags.empty() &&
            (FindFlag(H.flagA) || FindFlag(H.flagB) || FindFlag(H.flagC) ||
             (H.type == VOXEL_Trigger && (FindFlag(V.trigger.flagA) || FindFlag(V.trigger.flagB) || FindFlag(V.trigger.flagC))))) {   // K11d: the flag finder
            gFlagRefs.push_back({(u16)header->index, (s32)i, H.type, (u32)((H.flagA << 16) | H.flagB), H.flagC, H.pos, H.size,
                                 H.type == VOXEL_Dialouge ? (u32)V.dialoug.borg_13 : H.type == VOXEL_Trigger ? (u32)(u16)V.trigger.triggertype : 0u});
            if (H.type == VOXEL_Trigger) {   // K11h: the trigger's own flags (type 1 sets its flag A)
                gFlagRefs.back().trig[0] = V.trigger.flagA;
                gFlagRefs.back().trig[1] = V.trigger.flagB;
                gFlagRefs.back().trig[2] = V.trigger.flagC;
            }
        }
    }
    if (gSweepFirstOfFile) {
        gMapTriangles += d.borghpys_count;
        gMapObjects += d.voxelObjCount;
        gMapRefs += refs;
    }
    return true;
}

const TypeSweep kSweeps[] = {
    { 4, (FreeFn)Borg4_free, LightSane },
    { 1, (FreeFn)borg1_free, TextureSane },
    { 11, (FreeFn)borg11_free, SampleSane },
    { 12, (FreeFn)n64BorgDCMModule_free, MusicSane },
    { 13, (FreeFn)borg13_free, DialogueSane },
    { 3, (FreeFn)borg3_free, CameraSane },
    { 6, (FreeFn)borg_6_free, AnimationSane },
    // loadBorg7 always calls setBorgFlag first, and borg7_free frees the cached animations on every free
    { 7, (FreeFn)borg7_free, AnimatedObjectSane, true },
    { 2, (FreeFn)borg_2_free, GeometrySane },
    // BorgAnimLoadScene always calls setBorgFlag first, and borg5_free frees the private camera and lights each time
    { 5, (FreeFn)borg5_free, ModelSane, true },
    { 9, (FreeFn)n64BorgCollisionZone_free, MapSane },
    { 8, (FreeFn)borg8_free, PictureSane },
};

// Load and free every file of one type through the game's getBorgItem: shared twice (the second load shares the
// first), then once as a private copy; each copy's data checked. At the end the heap and the type's counters must
// be back where they started.
void Sweep(const TypeSweep& s) {
    const char* name = kTypeNames[s.type];
    Guarded(name, [&] {
        u32 used0 = get_memUsed(), mem0 = borg_mem[s.type], count0 = borg_count[s.type];
        u32 files = 0, sane = 0, shared = 0, privateOk = 0, privateByType = 0;
        s32 firstBad = -1;
        char why[160] = "";
        for (s32 i = 0; i < kFiles; i++) {
            if (get_borg_listing_type(i) != s.type) continue;
            files++;
            std::vector<u8> n64 = UnpackN64(i);
            if (s.privateOnly) setBorgFlag();
            else clearBorgFlag();
            borgHeader* a = getBorgItem(i);
            if (s.privateOnly) setBorgFlag();
            borgHeader* b = getBorgItem(i);
            bool share = s.privateOnly
                             ? (a && b && a != b && a->index == -1 && b->index == -1 && get_borg_index_count(i) == 0)
                             : (get_borg_index_count(i) == 2 && a && b && a->index == i && b->index == i);
            // (a type's func_b may make each load a private copy: procedural textures)
            bool madePrivate = !s.privateOnly && a && b && a != b && a->index == -1 && b->index == -1 &&
                               get_borg_index_count(i) == 0;
            if (madePrivate) privateByType++;
            if (share || madePrivate) shared++;
            char w[160] = "";
            gSweepFirstOfFile = true;
            bool ok = s.sane(a, n64, w, sizeof w);
            gSweepFirstOfFile = false;
            if (s.privateOnly) ok = ok && s.sane(b, n64, w, sizeof w);
            s.free(b);
            s.free(a);
            share = (share || madePrivate) && get_borg_index_count(i) == 0 && getLoadedBorg(i) == nullptr;
            setBorgFlag();
            borgHeader* c = getBorgItem(i);
            bool priv = c && c->index == -1 && get_borg_index_count(i) == 0 && s.sane(c, n64, w, sizeof w);
            s.free(c);
            clearBorgFlag();
            if (priv) privateOk++;
            if (ok) sane++;
            if ((!ok || !share || !priv) && firstBad < 0) {
                firstBad = i;
                snprintf(why, sizeof why, "%s", w);
            }
        }
        Check(files > 0 && sane == files, "%s: all %u files load and convert to sane data%s%s", name, files,
              firstBad >= 0 ? "; first bad file: " : "", firstBad >= 0 ? why : "");
        if (s.privateOnly)
            Check(shared == files, "%s: two private copies (the only way the game loads them) load and free on their "
                  "own (%u of %u)", name, shared, files);
        else
            Check(shared == files, "%s: a second load shares the first, and two frees release it (%u of %u; %u made "
                  "private by the type itself)", name, shared, files, privateByType);
        Check(privateOk == files, "%s: a private copy (setBorgFlag) loads and frees on its own (%u of %u)", name,
              privateOk, files);
        // (borg_mem is a statistic the game never reads; for animated objects it drifts, as on the N64: the load
        // counts the cached animation's memory, the free doesn't. The heap is the leak test.)
        Check(get_memUsed() == used0 && borg_count[s.type] == count0,
              "%s: no leaks: heap used %u (was %u), the type's count %d (was %u)", name, get_memUsed(), used0,
              (s32)borg_count[s.type], count0);
        if (borg_mem[s.type] != mem0)
            Line("    %s: the game's (unread) borg_mem statistic drifted by %d bytes", name, (s32)(borg_mem[s.type] - mem0));
        borg_mem[s.type] = mem0;
    });
}

// The sweep of December 22, 2026: a file's users are counted, and the last one's free releases it. The count was a signed byte (as
// in the ROM): with DRAW DISTANCE's far cells loaded a texture shared by the rocks had more than 127 users, the count went round,
// and the file was freed while in use: a crash some time later. 300 users of that texture (2906), all but one of them freed.
void CheckManyUsers() {
    Guarded("many users", [&] {
        const s32 file = 2906;
        const u32 used0 = get_memUsed();
        clearBorgFlag();
        std::vector<borgHeader*> users;
        for (int i = 0; i < 300; i++) users.push_back(getBorgItem(file));
        const int most = get_borg_index_count(file);
        borgHeader* const data = getLoadedBorg(file);
        for (int i = 1; i < 300; i++) borg1_free((Borg1Header*)users[i]);
        const bool kept = get_borg_index_count(file) == 1 && getLoadedBorg(file) == data && data != nullptr;
        borg1_free((Borg1Header*)users[0]);
        Check(most == 300 && kept && getLoadedBorg(file) == nullptr && get_memUsed() == used0,
              "a file with 300 users (DRAW DISTANCE's cells) stays until the last one frees it: counted %d; heap used %u (was %u)", most,
              get_memUsed(), used0);
    });
}

// Moving textures (flag 0x200): the game's moveBitmap16/32 scroll the shown bitmap into the other one, one pixel
// sideways, then SwapMovingTexture shows it. On PC every row (odd ones too) must be the source row rotated.
void CheckMovingTextures() {
    Guarded("moving textures", [] {
        u32 used0 = get_memUsed(), tested = 0, ok = 0;
        for (s32 i = 0; i < kFiles; i++) {
            alignas(8) BorgListing l;
            if (GetBorgItemInfo(&l, i) != 1) continue;
            std::vector<u8> n64 = UnpackN64(i);
            if (!(Port_ReadBe16(&n64[2]) & 0x200)) continue;
            tested++;
            clearBorgFlag();
            Borg1Header* b1 = (Borg1Header*)getBorgItem(i);
            const Borg1Data& d = *b1->dat;
            u32 w = d.Width, h = d.Height;
            bool wide = d.type == B1_RGBA32;
            size_t px = wide ? 4 : 2;
            std::vector<u8> before((u8*)d.bmp, (u8*)d.bmp + w * h * px);
            u8* other = (d.bmp == b1->bitmapA8) ? b1->bitmapB : b1->bitmapA8;
            if (d.type < B1_CI8) moveBitmap16(b1, 1);
            else moveBitmap32(b1, 1);
            bool good = other != d.bmp;
            for (u32 y = 0; y < h && good; y++)
                for (u32 x = 0; x < w && good; x++)
                    if (memcmp(other + (y * w + x) * px, &before[(y * w + ((x + w - 1) & (w - 1))) * px], px) != 0) good = false;
            SwapMovingTexture(b1);
            good = good && d.bmp == other;
            if (good) ok++;
            borg1_free(b1);
        }
        Check(tested > 0 && ok == tested,
              "moving textures: %u of %u scroll every row (odd ones too) by one pixel through moveBitmap16/32, then swap",
              ok, tested);
        Check(get_memUsed() == used0, "moving textures: freed again");
    });
}

// Every model through the game's own scene loader, BorgAnimLoadScene (as for an animated object or a map's
// object): the scene holds the model, and each of its 8 locators is the first geometry piece with that locator
// number (or -1). Freed with borganim_free.
void CheckModelScenes() {
    Guarded("model scenes", [] {
        u32 used0 = get_memUsed(), scenes = 0, ok = 0, locators = 0;
        for (s32 i = 0; i < kFiles; i++) {
            if (get_borg_listing_type(i) != 5) continue;
            scenes++;
            SceneData* scene = BorgAnimLoadScene((u32)i);
            const Borg5Data& d = scene->borg5->dat;
            bool good = scene->borg5 && scene->borg5->head.index == -1;
            for (u8 loc = 0; loc < 8 && good; loc++) {
                s32 j = scene->locators[loc], first = -1;
                for (s32 k = 0; k < d.borg2Count && first < 0; k++)
                    if (d.borg2p[k]->dat->locator.A == loc) first = k;
                if (j != first) good = false;
                if (j >= 0) locators++;
            }
            if (good) ok++;
            borganim_free(scene);
            clearBorgFlag();
        }
        Check(scenes > 0 && ok == scenes,
              "model scenes: all %u models load through the game's BorgAnimLoadScene, each locator the first geometry "
              "with its number (%u locators found)", ok, locators);
        Check(get_memUsed() == used0, "model scenes: freed again with borganim_free (heap used %u, was %u)", get_memUsed(),
              used0);
    });
}

// The game's own use of pictures on the CPU: Font::SetupBorg8 measures each character of a font sheet from its
// pixels. Each face of font_face (the D4 table, ended by a zero entry, as App.cpp reads it) loaded as the game
// does (loadBorg8), then measured.
// K2 (B03): the 28 battlefield maps (mapDataList_Battlefeild, region 16; get_battle_terrain picks one by the terrain
// the party stands on) must have every reference point Combat_GetSpawnPoint can ask for: "<good|bad><row><a-d>", rows
// 1-4 (4 - aniByte, nudged by the ambush), a-d for the four party members + Sholeh and up to four enemies. The ROM's
// FindReferncePointName CRASHes ("Point Not Found": the System Crash screen) on a missing one. Lists what each
// battlefield lacks; the fix in Combat_GetSpawnPoint falls back instead of crashing.
void CheckBattlefields() {
    u32 fields = 0, complete = 0, missingPoints = 0;
    for (u32 b = 0; b < 29; b++) {
        const mapDataList& m = mapDataList_Battlefeild[b];
        if (m.mapShortA == 0 && m.MapShortB == 0) break;
        if (get_borg_listing_type(m.borg9) != 9) {
            Line("    battlefield %2u: cell (%u,%u) has no map file (%u)", b, m.mapShortA, m.MapShortB, m.borg9);
            continue;
        }
        fields++;
        clearBorgFlag();
        Borg9Header* h = (Borg9Header*)getBorgItem(m.borg9);
        u32 have[2] = {0, 0};   // bit row*4+letter, [0] good, [1] bad
        char extra[160] = "";
        u32 refs = 0;
        if (h) {
            const Borg9Data& d = h->dat;
            for (u32 i = 0; i < d.voxelObjCount; i++) {
                const voxelObject& V = d.voxelObjs[i];
                if (V.header.type != VOXEL_ReferencePoint) continue;
                refs++;
                const char* n = V.refpoint.name;
                int side = strncmp(n, "good", 4) == 0 ? 0 : strncmp(n, "bad", 3) == 0 ? 1 : -1;
                if (side < 0) continue;
                const char* p = n + (side ? 3 : 4);
                char* end;
                long row = strtol(p, &end, 10);
                if (end == p || end[0] < 'a' || end[0] > 'd' || end[1]) {
                    if (strlen(extra) < 120) snprintf(extra + strlen(extra), sizeof extra - strlen(extra), " %s", n);
                    continue;
                }
                if (row >= 1 && row <= 4) have[side] |= 1u << ((row - 1) * 4 + (end[0] - 'a'));
                else if (strlen(extra) < 120) snprintf(extra + strlen(extra), sizeof extra - strlen(extra), " %s", n);
            }
            n64BorgCollisionZone_free(h);
        }
        char missing[200] = "";
        for (int side = 0; side < 2; side++)
            for (int row = 1; row <= 4; row++)
                for (int l = 0; l < 4; l++)
                    if (!(have[side] & (1u << ((row - 1) * 4 + l)))) {
                        missingPoints++;
                        if (strlen(missing) < 160)
                            snprintf(missing + strlen(missing), sizeof missing - strlen(missing), " %s%d%c", side ? "bad" : "good", row, 'a' + l);
                    }
        bool ok = h && have[0] == 0xFFFF && have[1] == 0xFFFF;
        if (ok) complete++;
        Line("    battlefield %2u: file %4u, cell (%2u,%2u), %2u reference points%s%s%s%s", b, m.borg9, m.mapShortA,
             m.MapShortB, refs, ok ? ", all 32 battle points" : ", MISSING", missing, extra[0] ? "; other points:" : "", extra);
    }
    Check(fields == 28 && complete == fields,
          "battlefields: %u of %u have all 32 battle points (good/bad 1-4 a-d); %u points missing in all (B03: the ROM crashes on a missing one)",
          complete, fields, missingPoints);
}

// The battle tour (BT-01): the battle grid (init_combat_substruct) is sections x section size cells from (0, 0) and
// ignores the map's origin (floatsA), so a spawn point (Combat_GetSpawnPoint: the point's position as whole cells)
// can stand on the battlefield's ground but past the grid's end: a fighter there can't walk (HeightDifference says
// outside). The port's grid reaches the ground's far edge (port/battle_grid.h): every battle point of every battlefield
// must be inside it; the points with less than kRoom cells to the edge are listed (a bigger fighter is placed on the
// nearest free square).
void CheckBattleGrids() {
    const int kRoom = 4;   // (the biggest fighters seen are 4 cells)
    u32 outside = 0;
    u32 points = 0, tight = 0;
    for (u32 b = 0; b < 29; b++) {
        const mapDataList& m = mapDataList_Battlefeild[b];
        if (m.mapShortA == 0 && m.MapShortB == 0) break;
        if (get_borg_listing_type(m.borg9) != 9) continue;
        clearBorgFlag();
        Borg9Header* h = (Borg9Header*)getBorgItem(m.borg9);
        if (!h) continue;
        const Borg9Data& d = h->dat;
        int sizeX = Port_BattleGridCells(d.floatsA.x, d.floatsB.x, d.shortA);   // as init_combat_substruct (BT-01)
        int sizeY = Port_BattleGridCells(d.floatsA.z, d.floatsB.y, d.shortB);
        float maxX = 0, maxZ = 0;   // the battle points' far edge
        for (u32 i = 0; i < d.voxelObjCount; i++)
            if (d.voxelObjs[i].header.type == VOXEL_ReferencePoint) {
                maxX = std::max(maxX, d.voxelObjs[i].header.pos.x);
                maxZ = std::max(maxZ, d.voxelObjs[i].header.pos.z);
            }
        Line("    battlefield %2u (file %u): grid %d x %d; the map's ground from (%.1f, %.1f) to (%.1f, %.1f); points out to (%.1f, %.1f)", b,
             m.borg9, sizeX, sizeY, d.floatsA.x, d.floatsA.z, d.floatsA.x + d.floatsB.x * d.shortA, d.floatsA.z + d.floatsB.y * d.shortB, maxX, maxZ);
        for (u32 i = 0; i < d.voxelObjCount; i++) {
            const voxelObject& V = d.voxelObjs[i];
            if (V.header.type != VOXEL_ReferencePoint) continue;
            const char* n = V.refpoint.name;
            if (strncmp(n, "good", 4) != 0 && strncmp(n, "bad", 3) != 0) continue;
            points++;
            int x = (u8)V.header.pos.x, z = (u8)V.header.pos.z;
            int room = std::min(sizeX - x, sizeY - z);
            if (room >= kRoom) continue;
            tight++;
            if (room < 1) outside++;
            Line("      battlefield %u (file %u) object %u %s at (%.2f, %.2f): grid %d x %d, room %d%s", b, m.borg9, i, n,
                 V.header.pos.x, V.header.pos.z, sizeX, sizeY, room, room < 1 ? " (outside)" : "");
        }
        n64BorgCollisionZone_free(h);
    }
    Check(points > 0 && outside == 0, "battle grids: %u of %u battle points inside the battle grid (%u with less than %d cells to its edge; "
          "BT-01: the ROM's grid ignored the map's origin)", points - outside, points, tight, kRoom);
}

// K2 (B03): get_battle_terrain picks the battlefield from the cell's terrain with a switch over 0-27; a terrain
// outside leaves the last battle's battlefield (or 0) in place. Every cell of every region must have one of the 28.
void CheckTerrains() {
    struct { const char* name; const mapDataList* list; u32 count; } regions[] = {
        {"Overworld", mapDataList_Overworld, 173}, {"GoblinCamp", mapDataList_GoblinCamp, 20}, {"PortSaiid", mapDataList_PortSaiid, 22},
        {"Lighthouse", mapDataList_Lighthouse, 5}, {"GwerniaCastle", mapDataList_GwerniaCastle, 43}, {"GwerniaInteriors", mapDataList_GwerniaInteriors, 12},
        {"MiscInteriors", mapDataList_MiscInteriors, 26}, {"Erromon", mapDataList_Erromon, 29}, {"Terminor", mapDataList_Terminor, 35},
        {"Barrow", mapDataList_Barrow, 17}, {"RoogsCave", mapDataList_RoogsCave, 6}, {"JundarInteriors", mapDataList_JundarInteriors, 27},
        {"EhudTower", mapDataList_EhudTower, 64}, {"Ugarit", mapDataList_Ugarit, 37}, {"Ugarit2", mapDataList_Ugarit2, 8},
        {"ChaosIsle", mapDataList_ChaosIsle, 7}, {"Battlefeild", mapDataList_Battlefeild, 29}};
    u32 cells = 0, bad = 0, histogram[64] = {0};
    for (auto& r : regions)
        for (u32 i = 0; i < r.count; i++) {
            const mapDataList& m = r.list[i];
            if (m.mapShortA == 0 && m.MapShortB == 0) break;
            cells++;
            if (m.terrian < 64) histogram[m.terrian]++;
            if (m.terrian > 27) {
                bad++;
                Line("    terrain %u: region %s (%d) cell (%u,%u), map file %u", m.terrian, r.name, (int)(&r - regions), m.mapShortA, m.MapShortB, m.borg9);
            }
        }
    for (auto& r : regions) {   // (K11c: each region's first cells, for warps)
        char c[200] = "";
        for (u32 i = 0; i < r.count && i < 6; i++) {
            const mapDataList& m = r.list[i];
            if (m.mapShortA == 0 && m.MapShortB == 0) break;
            snprintf(c + strlen(c), sizeof c - strlen(c), " (%u,%u) scene %u map %u;", m.mapShortA, m.MapShortB, m.borg5, m.borg9);
        }
        Line("    region %s:%s", r.name, c);
    }
    char h[300] = "";
    for (u32 t = 0; t < 64; t++) if (histogram[t]) snprintf(h + strlen(h), sizeof h - strlen(h), " %u:%u", t, histogram[t]);
    Line("    cells per terrain:%s", h);
    Check(cells > 0 && bad == 0, "terrains: %u cells in 17 regions, every terrain 0-27 (picks a battlefield); %u outside", cells, bad);
}

// K2 (B03): the monster parties per cell (from the sweep), to find a reported battle's spot for a script's warp.
void ListMonsterParties() {
    struct { const char* name; const mapDataList* list; u32 count; } regions[] = {
        {"Overworld", mapDataList_Overworld, 173}, {"GoblinCamp", mapDataList_GoblinCamp, 20}, {"PortSaiid", mapDataList_PortSaiid, 22},
        {"Lighthouse", mapDataList_Lighthouse, 5}, {"GwerniaCastle", mapDataList_GwerniaCastle, 43}, {"GwerniaInteriors", mapDataList_GwerniaInteriors, 12},
        {"MiscInteriors", mapDataList_MiscInteriors, 26}, {"Erromon", mapDataList_Erromon, 29}, {"Terminor", mapDataList_Terminor, 35},
        {"Barrow", mapDataList_Barrow, 17}, {"RoogsCave", mapDataList_RoogsCave, 6}, {"JundarInteriors", mapDataList_JundarInteriors, 27},
        {"EhudTower", mapDataList_EhudTower, 64}, {"Ugarit", mapDataList_Ugarit, 37}, {"Ugarit2", mapDataList_Ugarit2, 8},
        {"ChaosIsle", mapDataList_ChaosIsle, 7}, {"Battlefeild", mapDataList_Battlefeild, 29}};
    u32 listed = 0;
    for (u32 r = 0; r < 17; r++)
        for (u32 i = 0; i < regions[r].count; i++) {
            const mapDataList& m = regions[r].list[i];
            if (m.mapShortA == 0 && m.MapShortB == 0) break;
            for (const MonsterPartyNote& n : gMonsterParties) {
                if (n.file != m.borg9) continue;
                char enemies[200] = "";
                for (const monsterpartyEntry& e : n.party.enemyEntries)
                    if (e.enemyID) snprintf(enemies + strlen(enemies), sizeof enemies - strlen(enemies), " %04X x%u-%u", e.enemyID, e.min, e.max);
                Line("    party: map %u %s cell (%u,%u) terrain %u, object %u at (%.0f, %.0f): size %u-%u, flags %04X, dialogue %u, shown bits %04X flags %u/%u/%u, avatar %04X:%s",
                     r, regions[r].name, m.mapShortA, m.MapShortB, m.terrian, n.object, n.pos.x, n.pos.z, n.party.minsize, n.party.maxsize,
                     n.party.flags, n.party.borg_13, n.bits, n.flagA, n.flagB, n.flagC, n.party.entityID, enemies);
                listed++;
            }
        }
    Line("    %u monster parties listed (%zu found in the map files; IDs as in the entity list above: Giant Rat 026E)", listed, gMonsterParties.size());
}

// K11d: the flag finder's results, with the map's region and cell for map objects.
// The regions and cells that use map file `file` (" Overworld(0) cell (9,8)..."; K11d, K11k).
std::string MapFileWhere(u32 file) {
    struct { const char* name; const mapDataList* list; u32 count; } regions[] = {
        {"Overworld", mapDataList_Overworld, 173}, {"GoblinCamp", mapDataList_GoblinCamp, 20}, {"PortSaiid", mapDataList_PortSaiid, 22},
        {"Lighthouse", mapDataList_Lighthouse, 5}, {"GwerniaCastle", mapDataList_GwerniaCastle, 43}, {"GwerniaInteriors", mapDataList_GwerniaInteriors, 12},
        {"MiscInteriors", mapDataList_MiscInteriors, 26}, {"Erromon", mapDataList_Erromon, 29}, {"Terminor", mapDataList_Terminor, 35},
        {"Barrow", mapDataList_Barrow, 17}, {"RoogsCave", mapDataList_RoogsCave, 6}, {"JundarInteriors", mapDataList_JundarInteriors, 27},
        {"EhudTower", mapDataList_EhudTower, 64}, {"Ugarit", mapDataList_Ugarit, 37}, {"Ugarit2", mapDataList_Ugarit2, 8},
        {"ChaosIsle", mapDataList_ChaosIsle, 7}, {"Battlefeild", mapDataList_Battlefeild, 29}};
    char where[200] = "";
    for (u32 r = 0; r < 17; r++)
        for (u32 i = 0; i < regions[r].count; i++) {
            const mapDataList& m = regions[r].list[i];
            if (m.mapShortA == 0 && m.MapShortB == 0) break;
            if (m.borg9 == file && strlen(where) < 150)
                snprintf(where + strlen(where), sizeof where - strlen(where), " %s(%u) cell (%u,%u)", regions[r].name, r, m.mapShortA, m.MapShortB);
        }
    return where;
}

void ListFlagRefs() {
    if (gFindFlags.empty()) return;
    for (const FlagRef& f : gFlagRefs) {
        if (f.kind == 0xFFFF) {
            if (f.line < 0) Line("    flag %u: dialogue %u, set when the scene ends (its file's flag)", f.b, f.file);
            else Line("    flag %u: dialogue %u line %d, %s", f.b, f.file, f.line, f.a == B13Com_CheckEventFlag ? "checked" : f.a == B13Com_SetFlag ? "set" : "unset");
            continue;
        }
        std::string whereS = MapFileWhere(f.file);
        const char* where = whereS.c_str();
        const char* kind = f.kind == VOXEL_Dialouge ? "dialogue" : f.kind == VOXEL_Trigger ? "trigger" : f.kind == VOXEL_MonsterParty ? "monster party" : "object";
        Line("    flag: map file %u object %d (%s %u, %s %u) at (%.1f, %.1f, %.1f) size %.1f, flags A %u B %u C %u:%s", f.file, f.line, kind, f.kind,
             f.kind == VOXEL_Dialouge ? "dialogue file" : "type", f.extra, f.pos.x, f.pos.y, f.pos.z, f.size, f.a >> 16, f.a & 0xFFFF, f.b, where);
        if (f.kind == VOXEL_Trigger)
            Line("      its trigger flags: %u %u %u (type 1 sets the first)", f.trig[0], f.trig[1], f.trig[2]);
    }
    Line("    %zu flag references listed (AMANN_FIND_FLAGS)", gFlagRefs.size());
}

// K2 (B03): every dialogue's battle commands, and a check that their values are ones the game can use
// (SetBattlefield 0-27: mapDataList_Battlefeild; setAniByte 0-3: Combat_GetSpawnPoint's row is 4 - aniByte;
// SetCollideByte 0-2). LoadMonster values are entity IDs (the entity list above).
// K11f (B25): the talking NPCs (a party with a dialogue) whose character a dialogue can recruit. The port hides such an
// NPC while that character is in the party; this lists every one the rule can touch.
void ListRecruitNPCs() {
    u32 n = 0;
    std::string who;
    for (const MonsterPartyNote& m : gMonsterParties)
        if (m.party.borg_13 && InList(gRecruits, m.party.entityID)) {
            char one[64];
            snprintf(one, sizeof one, " %04X (file %u object %u, dialogue %u)", m.party.entityID, m.file, m.object, m.party.borg_13);
            if (n < 40) who += one;
            n++;
        }
    Line("    recruit NPCs:%s", who.c_str());
    Check(!gRecruits.empty() && n > 0 && !InList(gRecruits, 0),
          "recruits: dialogues add %zu different characters; %u talking NPCs are one of them (hidden while that one is in the party)",
          gRecruits.size(), n);
}

// K11f (B10): the dialogue fixes (src/port/dialogue_patch.cpp) are made by loadBorg13, once per load, and only there:
// the file as the game reads it (getBorgItem) keeps the ROM's line.
void CheckDialoguePatches() {
    Guarded("dialogue patches", [] {
        u32 used0 = get_memUsed();
        clearBorgFlag();
        Borg13Header* raw = (Borg13Header*)getBorgItem(1220);
        bool romLine = raw && raw->dat->commands_pointer[12].ops[1].com == B13Com_EndDialoug && raw->dat->commands_pointer[12].children[0] == 0xFF;
        passto_borg13_free(raw);
        Borg13Header* a = loadBorg13(1220);
        Borg13Header* b = loadBorg13(1220);   // (shared with a: patched already, left alone)
        const borg13command& l12 = a->dat->commands_pointer[12];
        bool patched = l12.ops[1].com == B13Com_AddMember && l12.ops[1].val == 0x024D && l12.children[0] == 37 &&
                       l12.children[1] == 0xFF && a->dat->commands_pointer[37].ops[0].com == B13Com_SetFlag &&
                       a->dat->commands_pointer[37].ops[0].val == 523;
        int again = Port_PatchDialogue(1220, b->dat);
        passto_borg13_free(b);
        passto_borg13_free(a);
        Check(romLine && patched && again == 0 && get_memUsed() == used0,
              "dialogue fixes: Sholeh's inn talk (1220) line 12 ends the talk in the ROM; loaded by the game it adds her "
              "(47 024D) and goes on to line 37 (sets 523); a second patch changes nothing; freed again");
    });
    // U1 (sweep S-15): Lugash's scene (1233) asks for five members in turn; in the ROM each pair of branches jumps to
    // the next member's placing line, so the checks at 7, 11, 15, 19 and 23 never run
    Guarded("dialogue patches: Lugash", [] {
        u32 used0 = get_memUsed();
        const u8 checks[] = {3, 7, 11, 15, 19, 23};
        clearBorgFlag();
        Borg13Header* raw = (Borg13Header*)getBorgItem(1233);
        bool rom = raw != NULL;
        for (int k = 0; rom && k < 5; k++) {   // the ROM: the "not in party" branch of check k goes past check k+1
            const borg13command& no = raw->dat->commands_pointer[raw->dat->commands_pointer[checks[k]].children[1]];
            rom = no.children[0] == checks[k + 1] + 1;
        }
        passto_borg13_free(raw);
        Borg13Header* a = loadBorg13(1233);
        bool fixed = a != NULL;
        for (int k = 0; fixed && k < 5; k++) {
            const borg13command* L = a->dat->commands_pointer;
            u8 yes = L[checks[k]].children[0], no = L[checks[k]].children[1];
            // "yes" places the member (CreateActor) then goes on to the next check; "no" goes straight there
            fixed = L[checks[k]].ops[0].com == B13Com_CheckMemberInParty && L[L[yes].children[0]].children[0] == checks[k + 1] &&
                    L[no].children[0] == checks[k + 1] && L[no].ops[0].val == checks[k + 1];
        }
        bool last = fixed && a->dat->commands_pointer[23].ops[0].com == B13Com_CheckEventFlag && a->dat->commands_pointer[23].ops[0].val == 548;
        int again = Port_PatchDialogue(1233, a->dat);
        passto_borg13_free(a);
        Check(rom && fixed && last && again == 0 && get_memUsed() == used0,
              "dialogue fixes: Lugash's scene (1233): in the ROM each member check's branches skip the next check (Dougal, "
              "Sholeh, Baird, Donovan always placed); loaded by the game each branch goes on to the next check, the last "
              "the flag 548 one; a second patch changes nothing; freed again");
    });
}

// The sweep of December 22, 2026: every way through every conversation leads to a line that ends it (or to a question with
// answers left to give): no line without a next one, no question without its text or its "yes" or "no" line. One did:
// Keelin's first talk (1040) with Dougal in the party (dialogue_patch.cpp). Follows the lines as DialogNode.cpp does,
// taking both ways at each check; `raw`: the ROM's lines, without the fixes.
u32 DialogueDeadEnds(Borg13Data* d, u32 file, std::string* where) {
    const borg13command* L = d->commands_pointer;
    std::set<std::pair<u8, u8>> seen;                  // (a line to run, the question it goes back to)
    std::vector<std::pair<u8, u8>> todo;
    u32 bad = 0;
    auto wrong = [&](u8 line, const char* what) {
        if (++bad <= 5) *where += " " + std::to_string(file) + ":" + std::to_string(line) + " " + what;
    };
    auto ends = [&](u8 line) {
        for (const Borg13Op& op : L[line].ops) {
            if (!op.com) return false;
            if (op.com == B13Com_EndDialoug || op.com == B13Com_Shop || op.com == B13Com_Battle || op.com == B13Com_Train || op.com == B13Com_CampHeal) return true;
            if (op.com >= B13Com_SetFlag && op.com <= B13Com_58 && op.com != B13Com_55) return false;   // (only a line's first action runs)
        }
        return false;
    };
    auto go = [&](u8 from, u8 line, u8 back) {
        if (line >= d->CmdCount) return wrong(from, "leads nowhere");
        todo.push_back({line, back});
    };
    auto ask = [&](u8 line) {                          // a question put on the screen: each of its answers
        if (!d->text[L[line].text_marker]) wrong(line, "is a question without text");
        if (ends(line)) return;
        if (L[line].children[0] == 0xFF) wrong(line, "is a question without answers");
        for (int i = 0; i < 8 && L[line].children[i] != 0xFF; i++) go(line, L[line].children[i], line);
    };
    if (check_command_bitmask(d, 0) >= 2) ask(0);
    else todo.push_back({0, 0xFF});
    while (!todo.empty()) {
        auto [line, back] = todo.back();
        todo.pop_back();
        if (!seen.insert({line, back}).second || ends(line)) continue;
        const u8 type = check_command_bitmask(d, line);
        if (type == 0) {
            const u8 next = L[line].children[0] != 0xFF ? L[line].children[0] : back;
            if (next < d->CmdCount && check_command_bitmask(d, next) >= 2) ask(next);
            else go(line, next, back);
        } else if (type == 1) {
            go(line, L[line].children[0], back);
            go(line, L[line].children[1], back);
        } else wrong(line, "is a question run as a line");
    }
    return bad;
}

void CheckDialogueEnds() {
    Guarded("dialogue ends", [] {
        u32 used0 = get_memUsed(), n = 0, bad = 0;
        std::string where, romWhere;
        clearBorgFlag();
        Borg13Header* raw = (Borg13Header*)getBorgItem(1040);
        const u32 rom = raw ? DialogueDeadEnds(raw->dat, 1040, &romWhere) : 0;
        passto_borg13_free(raw);
        for (u32 i = 1; i < Ofunc_getBorgTotal(); i++) {
            if (get_borg_listing_type(i) != 13) continue;
            Borg13Header* h = loadBorg13(i);
            n++;
            bad += DialogueDeadEnds(h->dat, i, &where);
            passto_borg13_free(h);
        }
        Check(n > 800 && bad == 0 && rom == 1 && get_memUsed() == used0,
              "every way through the %u conversations ends (dead ends:%s); in the ROM Keelin's first talk doesn't, with Dougal in the party (%s )",
              n, bad ? where.c_str() : " none", romWhere.c_str());
    });
}

// U15 (sweep 4, B4-07): the two 1-gold payments get a gold check (the sailor's a new line, Yuli's her own line 77):
// with no gold a new refusal line, with any the way to the ROM's payment. Picks the check's next line as the game does (the first whose
// range holds the value).
void CheckDialogueGoldChecks() {
    Guarded("dialogue patches: gold checks", [] {
        u32 used0 = get_memUsed();
        // (`pay`: the check's next line with gold; `takes`: the ROM's 1-gold payment line)
        struct { u32 file; u8 romCount, from, check, refusal, pay, takes; const char* refusalText; } want[] = {
            {1054, 64, 43, 64, 65, 44, 44, "No coin, no tale."}, {913, 98, 76, 77, 98, 78, 81, "Not a single coin?"}};
        bool ok = true;
        char bad[120] = "";
        for (auto& w : want) {
            clearBorgFlag();
            Borg13Header* raw = (Borg13Header*)getBorgItem(w.file);
            bool rom = raw && raw->dat->CmdCount == w.romCount && raw->dat->commands_pointer[w.takes].ops[0].com == B13Com_TakeGold;
            passto_borg13_free(raw);
            Borg13Header* h = loadBorg13(w.file);
            const Borg13Data* d = h->dat;
            const borg13command* L = d->commands_pointer;
            auto pick = [&](int value) {
                for (int i = 0; i < 8 && L[w.check].children[i] != 0xFF; i++) {
                    const borg13command& c = L[L[w.check].children[i]];
                    if (c.minValue <= value && (value <= c.maxValue || c.maxValue == 65000)) return (int)L[w.check].children[i];
                }
                return -1;
            };
            bool fine = rom && d->CmdCount == w.romCount + (w.check >= w.romCount ? 2 : 1) && L[w.from].children[0] == w.check &&
                        (L[w.check].bitmask & 7) == 4 && L[w.check].ops[1].com == B13Com_CheckPartyGoldU16 &&
                        d->text[L[w.check].text_marker] != 0 && pick(0) == w.refusal && pick(1) == w.pay &&
                        pick(500) == w.pay && strstr(d->text + L[w.refusal].text_marker, w.refusalText) != NULL;
            int again = Port_PatchDialogue(w.file, h->dat);
            passto_borg13_free(h);
            if (!fine && ok) snprintf(bad, sizeof bad, " (dialogue %u)", w.file);
            ok = ok && fine && again == 0;
        }
        Check(ok && get_memUsed() == used0,
              "dialogue fixes: the sailor's legend (1054) and Pogerol's Spice (913) check the party's gold before the 1-gold "
              "payment (no gold: a new refusal line; 1 or more: the ROM's payment); a second patch changes nothing; "
              "freed again%s", bad);
    });
}

// K11k (B26): containers whose "opened" flag is shared with another container, set by a dialogue, or a fixed flag
// (0, 1): such a chest can be found open without having been opened.
void ListChestFlags() {
    u32 shared = 0, byDialogue = 0, fixed = 0;
    for (size_t a = 0; a < gChests.size(); a++) {
        const ChestNote& c = gChests[a];
        if (c.openFlag <= 1) {
            if (fixed < 20) Line("    chest: map file %u object %u at (%.0f, %.0f): opened flag %u (fixed)", c.file, c.object, c.pos.x, c.pos.z, c.openFlag);
            fixed++;
            continue;
        }
        for (size_t b = 0; b < gChests.size(); b++)
            if (b != a && gChests[b].openFlag == c.openFlag) {
                if (shared < 40) Line("    chest: map file %u object %u at (%.0f, %.0f)%s shares opened flag %u with map file %u object %u at (%.0f, %.0f)%s",
                                      c.file, c.object, c.pos.x, c.pos.z, MapFileWhere(c.file).c_str(), c.openFlag, gChests[b].file,
                                      gChests[b].object, gChests[b].pos.x, gChests[b].pos.z, MapFileWhere(gChests[b].file).c_str());
                shared++;
                break;
            }
        for (auto& f : gDialogueSetFlags)
            if (f.first == c.openFlag) {
                if (byDialogue < 20) Line("    chest: map file %u object %u: opened flag %u is set by dialogue %u", c.file, c.object, c.openFlag, f.second);
                byDialogue++;
                break;
            }
    }
    Line("    chests: %zu; %u share their opened flag with another, %u have it set by a dialogue, %u a fixed one",
         gChests.size(), shared, byDialogue, fixed);
}

// K11k: event flags nothing uses: no dialogue command or map object holds the value (any 16-bit field, so a value
// that happens to be a coordinate counts too), no computed flag reads it, the code names none of them, and they start
// clear. The chest fixes take theirs from here (src/port/map_patch.cpp).
void ListFreeFlags() {
    load_gamestateFunnel();
    for (int i = 5001; i < gameStates->flagTotal; i++) {
        const Struct_State& st = gameStates->states[i];
        if (st.type < FLAG_BIT)
            for (u16 k = 0; k < st.length; k++) gDataValues[gameStates->unklist[st.shortB + k]] = true;
    }
    std::string free;
    u32 n = 0;
    for (u32 f = 4990; f >= 4800 && n < 24; f--)
        if (!gDataValues[f] && !gameStates->states[f].Flag && gameStates->states[f].type == FLAG_BIT) {
            free += " " + std::to_string(f);
            n++;
        }
    bool patchFlagsFree = true;   // K11k: the chest fixes' flags are among them
    for (int i = 0; i < Port_MapPatchFlagCount(); i++) {
        u16 f = Port_MapPatchFlag(i);
        if (gDataValues[f] || gameStates->states[f].Flag || gameStates->states[f].type != FLAG_BIT) patchFlagsFree = false;
    }
    {   // (U108) CART TRAVEL's one-time warning remembers itself in one of them too
        u16 f = kPortCartWarnedFlag;
        if (gDataValues[f] || gameStates->states[f].Flag || gameStates->states[f].type != FLAG_BIT) patchFlagsFree = false;
    }
    clear_gamestatefunnel();
    Line("    free event flags (4800-4990, from the top):%s", free.c_str());
    gFreeFlagCount = n;
    Check(patchFlagsFree && n > 0, "free flags: the map fixes' flags (4990-4984, 4982, 4981) and CART TRAVEL's warning (%u) are held "
          "by no dialogue, map object or computed flag and start clear (%u free from 4990 down listed)",
          (unsigned)kPortCartWarnedFlag, n);
}

// V2 (Q34): the quest guide's way over the map: from the new game's first cell (Overworld (9, 8)) every main step's
// target is reached over the cells and the doors; M04 (Gwernia Castle's gate, on the Overworld) is walked to.
void CheckGuideWay() {
    Guarded("quest guide way", [] {
        int steps = Port_GuideStepCount();
        int doors = Port_GuideDoorCount(), reached = 0, targets = 0;
        std::string lost;
        for (int k = 0; k < steps; k++) {
            const PortGuideStep* s = Port_GuideStep(k);
            if (!s->main || s->region < 0) continue;
            targets++;
            int wx, wy;
            bool door;
            if (Port_GuideWayFrom(k, 0, 9, 8, &wx, &wy, &door)) reached++;
            else if (lost.size() < 60) lost += " M" + std::to_string(s->id);
        }
        // U14 (sweep 4, A4-02): the way with the doors as the game shows and opens them at each step: the story's flags
        // up to the step set (each earlier main step's needs and first done flag; the castle's companions once M06 is
        // behind), from the place of the main step before it
        int flagReached = 0, flagTargets = 0, flagWaits = 0;
        std::string flagLost, waits;
        int prev = -1;
        for (int k = 0; k < steps; k++) {
            const PortGuideStep* s = Port_GuideStep(k);
            if (!s->main) continue;
            if (s->region >= 0 && prev >= 0) {
                const PortGuideStep* p = Port_GuideStep(prev);
                load_gamestateFunnel();
                for (int j = 0; j < k; j++) {
                    const PortGuideStep* e = Port_GuideStep(j);
                    if (!e->main) continue;
                    for (int n = 0; n < 3 && e->needs[n]; n++) setEventFlag(e->needs[n], true);
                    if (e->clear[0]) setEventFlag(e->clear[0], true);
                    if (e->id == 6) {
                        setEventFlag(89, true);
                        setEventFlag(90, true);
                    }
                }
                for (int n = 0; n < 3 && s->needs[n]; n++) setEventFlag(s->needs[n], true);
                flagTargets++;
                int wx, wy;
                bool door;
                u16 flag = 0;
                if (Port_GuideWayFrom(k, p->region, p->cellX, p->cellY, &wx, &wy, &door)) flagReached++;
                else if (Port_GuideWayBlocker(k, p->region, p->cellX, p->cellY, &flag)) {
                    // a door the game keeps shut until a flag the check's chain doesn't set (a dialogue's, in play)
                    flagWaits++;
                    if (waits.size() < 90) waits += " M" + std::to_string(s->id) + ":" + std::to_string(flag);
                } else if (flagLost.size() < 80)
                    flagLost += " M" + std::to_string(p->id) + "->M" + std::to_string(s->id);
                clear_gamestatefunnel();
            }
            if (s->region >= 0) prev = k;
        }
        Check(flagReached + flagWaits == flagTargets && flagTargets > 30 && flagReached > 30,
              "quest guide: with the story's flags at each step (doors shown, found, unlocked as the game has them), the "
              "way from each main step's place reaches the next: %d of %d; the others wait on a door's flag the "
              "check's chain doesn't set (step:flag)%s%s%s", flagReached, flagTargets, waits.c_str(),
              flagLost.empty() ? "" : "; no way at all:", flagLost.c_str());
        int m4x = 0, m4y = 0;
        bool m4door = true;
        for (int k = 0; k < steps; k++)
            if (Port_GuideStep(k)->main && Port_GuideStep(k)->id == 4) Port_GuideWayFrom(k, 0, 9, 8, &m4x, &m4y, &m4door);
        // V3: every step (main and optional) has a place on the world map from there, on the Overworld's cells
        int placed = 0, all = 0;
        std::string unplaced;
        for (int k = 0; k < steps; k++) {
            const PortGuideStep* s = Port_GuideStep(k);
            if (s->region < 0) continue;
            all++;
            int cx, cy;
            float px, pz;
            if (Port_GuideMapPlaceFrom(k, 0, 9, 8, &cx, &cy, &px, &pz) && cx >= 1 && cx <= 20 && cy >= 4 && cy <= 28) placed++;
            else if (unplaced.size() < 60) unplaced += std::string(" ") + (s->main ? "M" : "O") + std::to_string(s->main ? s->id : s->id - 100);
        }
        Check(placed == all, "quest guide V3: %d of %d steps have a place on the world map from Overworld (9, 8)%s%s", placed, all,
              unplaced.empty() ? "" : ", not:", unplaced.c_str());
        Check(doors > 800 && reached == targets && !m4door && m4x == 13 && m4y == 6,
              "quest guide V2: the way's table holds %d doors; from Overworld (9, 8) the way reaches %d of %d main targets%s%s; "
              "M04 is walked to (cell %d, %d)", doors, reached, targets, lost.empty() ? "" : ", not:", lost.c_str(), m4x, m4y);
    });
}

// K11k (B26): the chest fixes are made by loadBorg9, on every load; the file as the sweep reads it keeps the ROM's.
void CheckMapPatches() {
    Guarded("map fixes", [] {
        u32 used0 = get_memUsed();
        struct { u32 file; u16 object; u16 open, explode; } want[] = {
            {3914, 37, 4990, 1765}, {5272, 14, 4989, 4988}, {13710, 12, 4987, 4987}, {3818, 20, 1854, 1960}, {4028, 56, 1654, 1655},
            {13703, 14, 1928, 1987}, {13653, 15, 1924, 4981}, {13652, 33, 1918, 1985}};   // (U13, C-02: the last two)
        bool ok = true;
        char bad[120] = "";
        for (auto& w : want) {
            Borg9Header* h = loadBorg9(w.file);
            const voxelObject& v = h->dat.voxelObjs[w.object];
            if (v.header.type != VOXEL_Container || v.container.openFlag != w.open || v.container.explodeFlag != w.explode) {
                if (ok) snprintf(bad, sizeof bad, " (map %u object %u: %u/%u)", w.file, w.object, v.container.openFlag, v.container.explodeFlag);
                ok = false;
            }
            remove_borg_9(h);
        }
        // E05: the four treasures that refilled have flags of their own when loaded; the piles' bits as every other pile's
        struct { u32 file; u16 object; u16 open, b, c, bits; } refill[] = {
            {4300, 37, 4986, 0, 0, 0}, {4735, 45, 4985, 0, 0, 0}, {4723, 37, 0, 4984, 4984, 0x4580}, {4741, 25, 0, 4982, 4982, 0x4580}};
        bool refillOk = true;
        for (auto& w : refill) {
            Borg9Header* h = loadBorg9(w.file);
            const voxelObject& v = h->dat.voxelObjs[w.object];
            bool good = v.header.type == VOXEL_Container && v.container.openFlag == w.open && v.header.flagB == w.b &&
                        v.header.flagC == w.c && (!w.bits || (u16)(v.header.Bitfeild & ~VOXEL_Active) == w.bits);
            if (!good && refillOk) snprintf(bad, sizeof bad, " (refill: map %u object %u)", w.file, w.object);
            refillOk = refillOk && good;
            remove_borg_9(h);
        }
        ok = ok && refillOk;
        // U13 (sweep 3 C-01): a chest's lock level reads as the ROM's number (it read 0x0800, cut to 0, before)
        Borg9Header* locked = loadBorg9(5653);
        u16 lock = locked->dat.voxelObjs[8].container.LockLV;
        remove_borg_9(locked);
        if (lock != 8 && ok) snprintf(bad, sizeof bad, " (Gwernia Castle's lock-8 chest reads %u)", lock);
        ok = ok && lock == 8;
        Borg9Header* tree = loadBorg9(4418);   // K11o (B14): the floating palm, on the ground
        float treeY = tree->dat.voxelObjs[11].header.pos.y;
        bool treeType = tree->dat.voxelObjs[11].header.type == VOXEL_Scene;
        remove_borg_9(tree);
        Check(ok && treeType && treeY > -27.5f && treeY < -27.48f && get_memUsed() == used0,
              "map fixes: the four pairs of chests that shared an opened or blown-up flag have one each when loaded (the first of each "
              "keeps the ROM's); the four treasures that refilled (E05) have flags of their own; the floating palm of Overworld (17,18) stands at y %.2f (the ROM's -24.91); Gwernia Castle's lock-8 chest reads 8 (U13); freed again%s",
              treeY, bad);
    });
}

// U18 (the door tour): the four door arrivals that hid Alaron from the camera, as loaded: three turned to face their
// door, one moved (map_patch.cpp); Ugarit's "hallwayB" as the ROM has it. Each by its own reference point id.
void CheckArrivalPatches() {
    Guarded("door arrivals", [] {
        u32 used0 = get_memUsed();
        struct { u32 file; u16 object, id; bool place; float x, z; const char* name; } want[] = {
            {4074, 122, 32768, false, 1.0f, 0.0f, "i12farmexit"}, {4074, 124, 32770, false, 0.0f, 1.0f, "i12farmexit2"},
            {6120, 26, 32770, false, -0.37378f, 0.927518f, "weap_train_exit"},
            {6288, 69, 32778, true, 25.113335f, 10.196542f, "ApprenQtrL1"}, {6165, 3, 32768, true, 18.773449f, 10.242132f, "hallwayB"}};
        bool ok = true;
        char bad[120] = "";
        for (auto& w : want) {
            Borg9Header* h = loadBorg9(w.file);
            const voxelObject& v = h->dat.voxelObjs[w.object];
            float x = w.place ? v.header.pos.x : v.refpoint.position.x, z = w.place ? v.header.pos.z : v.refpoint.position.z;
            bool good = v.header.type == VOXEL_ReferencePoint && v.refpoint.refpointID == w.id && fabsf(x - w.x) < 0.001f &&
                        fabsf(z - w.z) < 0.001f;
            if (!good && ok) snprintf(bad, sizeof bad, " (%s: %.3f, %.3f)", w.name, x, z);
            ok = ok && good;
            remove_borg_9(h);
        }
        Check(ok && get_memUsed() == used0, "door arrivals (U18): the two farm exits and Ugarit's weap_train_exit face their door; "
              "Jundar's ApprenQtrL1 is moved clear of the pillar; Ugarit's hallwayB is the ROM's; freed again%s", bad);
    });
}

// U26 (the dialogue tour, DL-02): the placeholder scene's object in Erromon (1,9) (map 4731 object 2, dialogue 994) is
// loaded with size 0 (map_patch.cpp): nothing can touch it, so its scene without cameras never stops the game.
void CheckPlaceholderScene() {
    Guarded("placeholder scene", [] {
        u32 used0 = get_memUsed();
        Borg9Header* h = loadBorg9(4731);
        bool ok = h && h->dat.voxelObjCount > 2;
        float size = -1.0f; u16 dlg = 0;
        if (ok) {
            const voxelObject& v = h->dat.voxelObjs[2];
            ok = v.header.type == VOXEL_Dialouge; dlg = v.dialoug.borg_13; size = v.header.size;
            ok = ok && dlg == 994 && size == 0.0f;
        }
        if (h) remove_borg_9(h);
        Check(ok && get_memUsed() == used0, "placeholder scene (U26, DL-02): Erromon (1,9)'s dialogue object 2 (dialogue %u, the "
              "unwritten one that stops the game on its cameras) loads with size 0 (it is %.1f): nothing touches it; freed again", dlg, size);
    });
}

// U33 (Q36): CART TRAVEL's objects. Gwernia's cart's map (file 4247, Overworld (13, 8), the bluff south of the village
// since U109; it was the village's 4244, (13, 7)) loaded with the row off keeps
// the ROM's objects, with the converter's room after them (port/cart_travel.h); with it on, three more: the cart (model
// 3246, its flag C 1: Gwernia's from the start since U110, on the ground), the carter's spot (a wander node) and the carter (0204, the marker for his
// dialogue, the spot as his node). Freed again; the row as it was.
void CheckCartObjects() {
    Guarded("cart travel objects", [] {
        u32 used0 = get_memUsed();
        u8 was = Port_EnhanceLevel(PORT_ENH_CART_TRAVEL);
        Port_EnhanceSet(PORT_ENH_CART_TRAVEL, 0, false);
        Borg9Header* h = loadBorg9(4247);
        u16 romCount = h ? h->dat.voxelObjCount : 0;
        bool room = h && h->dat.voxelObjs[romCount].header.type == kPortMapRoomMark;
        if (h) remove_borg_9(h);
        Port_EnhanceSet(PORT_ENH_CART_TRAVEL, 1, false);
        h = loadBorg9(4247);
        bool added = false;
        if (h) {
            const Borg9Data& d = h->dat;
            const voxelObject* o = d.voxelObjs + romCount;
            added = d.voxelObjCount == romCount + 3 && o[0].header.type == VOXEL_Scene && o[0].scene.borgArray[0].borgIndex == 3246 &&
                    o[0].header.flagC == 1 && o[1].header.type == VOXEL_WanderNode && o[2].header.type == VOXEL_MonsterParty &&
                    o[2].monster.entityID == 0x0204 && o[2].monster.borg_13 == kPortCartMarker && o[2].monster.wanderNode == romCount + 1 &&
                    o[0].header.pos.y > -27.0f && o[0].header.pos.y < -23.0f;
            remove_borg_9(h);
        }
        Port_EnhanceSet(PORT_ENH_CART_TRAVEL, was, false);
        Check(romCount > 0 && room && added, "Q36: Gwernia's cart's cell (13, 8): %u objects as shipped and room after them (%s); with "
              "CART TRAVEL on, the cart (model 3246, on the ground), the carter's spot and the carter (0204) after them (%s)",
              romCount, room ? "yes" : "NO", added ? "yes" : "NO");
        Check(get_memUsed() == used0, "Q36: both loads freed again");
    });
}

// U15 (sweep 4, C4-01 and C4-02): every monster party's list fits its size, as loaded (map_patch's fixes in). A party
// whose minimums add up to less than its minimum size can roll below it (then the battle is one lone Skeleton); one
// whose minimums add up to more than its maximum size never fields its last entries. Left as shipped: the three that
// list one enemy twice or pass a battle's 12 places.
void CheckPartySizes() {
    Guarded("monster party sizes", [] {
        struct { const mapDataList* list; u32 count; } regions[] = {
            {mapDataList_Overworld, 173}, {mapDataList_GoblinCamp, 20}, {mapDataList_PortSaiid, 22}, {mapDataList_Lighthouse, 5},
            {mapDataList_GwerniaCastle, 43}, {mapDataList_GwerniaInteriors, 12}, {mapDataList_MiscInteriors, 26},
            {mapDataList_Erromon, 29}, {mapDataList_Terminor, 35}, {mapDataList_Barrow, 17}, {mapDataList_RoogsCave, 6},
            {mapDataList_JundarInteriors, 27}, {mapDataList_EhudTower, 64}, {mapDataList_Ugarit, 37}, {mapDataList_Ugarit2, 8},
            {mapDataList_ChaosIsle, 7}};
        u32 used = get_memUsed();
        int parties = 0, below = 0, cut = 0;
        std::string belowList, cutList;
        for (auto& r : regions)
            for (u32 i = 0; i < r.count; i++) {
                const mapDataList& m = r.list[i];
                if (m.mapShortA == 0 && m.MapShortB == 0) break;
                if (get_borg_listing_type(m.borg9) != 9) continue;
                Borg9Header* h = loadBorg9(m.borg9);
                if (!h) continue;
                for (u16 k = 0; k < h->dat.voxelObjCount; k++) {
                    const voxelObject& v = h->dat.voxelObjs[k];
                    if (v.header.type != VOXEL_MonsterParty || v.monster.borg_13) continue;
                    parties++;
                    int mins = 0;
                    for (const monsterpartyEntry& e : v.monster.enemyEntries)
                        if (e.enemyID) mins += e.min;
                    std::string where = " " + std::to_string(m.borg9) + ":" + std::to_string(k);
                    if (mins < v.monster.minsize) {
                        below++;
                        if (belowList.size() < 60) belowList += where;
                    }
                    if (mins > v.monster.maxsize) {
                        cut++;
                        if (cutList.size() < 60) cutList += where;
                    }
                }
                remove_borg_9(h);
            }
        Check(parties > 600 && below == 0 && cut == 3 && get_memUsed() == used,
              "monster parties: %d (map objects without a dialogue, every cell's file); none can roll below its size (%d%s); "
              "%d list more than their size, the three left as shipped (two list one enemy twice, one has 13 for 12 places):%s",
              parties, below, belowList.c_str(), cut, cutList.c_str());
    });
}

// K11m: where the dumped dialogues (AMANN_DUMP_DIALOGUE) are placed on the maps: dialogue objects and talking NPCs.
void ListPlacements() {
    for (const Placement& p : gPlacements)
        Line("    placed: dialogue %u as map file %u object %u (%s) at (%.1f, %.1f, %.1f) size %.1f, bits %04X, flags A %u B %u C %u:%s",
             p.dialogue, p.file, p.object, p.kind == VOXEL_Dialouge ? "dialogue object" : "talking NPC", p.pos.x, p.pos.y, p.pos.z,
             p.size, p.bits, p.a, p.b, p.c, MapFileWhere(p.file).c_str());
}

// K11o (B14): scene objects (models: trees, rocks, props) standing more than 1.5 units above the ground triangle
// under them, by gap; a lead for "floating" reports (some hang on purpose: lamps, signs, birds).
void ListFloaters() {
    std::sort(gFloaters.begin(), gFloaters.end(), [](const Floater& a, const Floater& b) { return a.gap > b.gap; });
    u32 n = 0;
    for (const Floater& f : gFloaters) {
        std::string where = MapFileWhere(f.file);
        if (where.find("Overworld") == std::string::npos) continue;
        if (n++ >= 40) break;
        u32 floatingUses = 0;
        for (const Floater& g : gFloaters) floatingUses += g.model == f.model;
        Line("    floating: map file %u object %u (model %u: %u of its %u uses float) at (%.1f, %.4f, %.1f), %.4f above the ground:%s", f.file, f.object, f.model,
             floatingUses, gModelUses[f.model],
             f.pos.x, f.pos.y, f.pos.z, f.gap, where.c_str());
    }
    Line("    floating models: %zu above the ground by more than 1.5 (Overworld ones listed, largest gap first)", gFloaters.size());
}

void CheckDialogueBattles() {
    u32 files = 0;
    u16 last = 0xFFFF;
    char ops[300] = "";
    auto flush = [&] {
        if (last != 0xFFFF) Line("    dialogue %4u:%s", last, ops);
        ops[0] = 0;
    };
    for (const DialogueBattleOp& o : gDialogueBattleOps) {
        if (o.file != last) {
            flush();
            last = o.file;
            files++;
        }
        const char* name = o.com == B13Com_SetBattlefield ? "battlefield" : o.com == B13Com_setAniByte ? "approach" : o.com == B13Com_SetCollideByte ? "ambush" : "monster";
        if (strlen(ops) < 240) {
            if (o.com == B13Com_LoadMonster) snprintf(ops + strlen(ops), sizeof ops - strlen(ops), " [%u] %s %04X", o.line, name, o.val);
            else snprintf(ops + strlen(ops), sizeof ops - strlen(ops), " [%u] %s %u", o.line, name, o.val);
        }
    }
    flush();
    Check(gDialogueBattleOpsBad == 0, "dialogue battles: %zu battle commands in %u dialogues; %u with a value the game can't use (battlefield > 27, approach > 3, ambush > 2)",
          gDialogueBattleOps.size(), files, gDialogueBattleOpsBad);
}

// U36 (Q38): BATTLE TEXT's lines. Each outcome has a line for any weapon; no line uses a character the font lacks.
// The box: three lines of the first font face (11 px a line, the measure the box's log gives), wrapped between x 76
// and 241 as WidgetCinematicText does. Every line, filled with every weapon word, then (on a hit) the game's damage
// "999 damage." and WITH NUMBERS' "(100 vs 100)", must fit with Alaron against the widest name (both ways).
// With the widest name on both sides (a controlled monster attacking another) a line that doesn't fit is skipped in
// play (battle_text.cpp Fits) and the game's own line shown if none does: those are counted, not failed.
// U43 (B94): the row of each character of `text` wrapped from x `left` to `right`, as Font::PrintMain wraps it: at a
// space only (one that ends past the right edge, or before a word that wouldn't fit) and at '\n'.
static std::vector<int> WrapRows(FontStruct* font, const char* text, int left, int right) {
    std::vector<int> rows(strlen(text), 0);
    int x = left, row = 0;
    for (size_t i = 0; text[i]; i++) {
        rows[i] = row;
        char c = text[i];
        if (c == '\n') {
            row++, x = left;
            continue;
        }
        int w = Font::GetCharWidthScaled(font, c, font->scale);
        if (c != ' ') {
            x += w;
            continue;
        }
        if (x == left) continue;   // (no space at the start of a row)
        x += w;
        if (right < x) {
            row++, x = left;
            continue;
        }
        int end = x;
        for (size_t j = i + 1; text[j] && text[j] != ' ' && text[j] != '\n'; j++)
            end += Font::GetCharWidthScaled(font, text[j], font->scale);
        if (right < end) row++, x = left;
    }
    return rows;
}
// Does either group of `text` (characters from..to; -1: none) start and end on different rows of the battle box's
// column (from x 76 to `right`)?
static bool SplitsGroup(FontStruct* font, const char* text, int right, int from1, int to1, int from2, int to2) {
    std::vector<int> rows = WrapRows(font, text, 76, right);
    return (from1 >= 0 && rows[from1] != rows[to1]) || (from2 >= 0 && rows[from2] != rows[to2]);
}

// U48 (Q56): AIM INFO. The health words' bands; FULL's longest line ("Aiming at <name>: badly hurt, 255 of 255 HP.
// Chance 100.") fits the box's three rows for every entity name (the area spell's list fits itself: names are left
// out until it does).
void CheckAimInfo() {
    if (gBattleTextNames.empty()) return;
    Guarded("aim info", [] {
        Check(strcmp(Port_AimInfoHealthWord(20, 20), "unhurt") == 0 && strcmp(Port_AimInfoHealthWord(11, 20), "hurt") == 0 &&
                  strcmp(Port_AimInfoHealthWord(10, 20), "badly hurt") == 0 && strcmp(Port_AimInfoHealthWord(6, 20), "badly hurt") == 0 &&
                  strcmp(Port_AimInfoHealthWord(5, 20), "near death") == 0 && strcmp(Port_AimInfoHealthWord(0, 20), "near death") == 0,
              "aim info: the health words (unhurt; over half hurt; over a quarter badly hurt; else near death)");
        FontStruct font{};
        bool ok = Font::Init(&font, 1) && Font::LoadFace(&font, font_face[0].borg8, font_face[0].rows, font_face[0].cols);
        if (!ok) return;
        int lineH = (int)(font.charH * font.scale + 2.0f), worst = 0;
        std::string worstText;
        for (const std::string& n : gBattleTextNames) {
            char text[256];
            snprintf(text, sizeof text, "Aiming at %s: badly hurt, 255 of 255 HP. Chance 100.", n.c_str());
            int h = Font::GetHeight(&font, text, 76, 241);
            if (h > worst) worst = h, worstText = text;
        }
        Check(worst <= 3 * lineH, "aim info: FULL's longest line fits the box's three rows (%d px of %d: %s)", worst,
              3 * lineH, worstText.c_str());
    });
}

void CheckBattleText() {
    if (gBattleTextNames.empty()) return;
    Guarded("battle text", [] {
        FontStruct font{};
        bool ok = Font::Init(&font, 1) && Font::LoadFace(&font, font_face[0].borg8, font_face[0].rows, font_face[0].cols);
        Check(ok, "battle text: the font loads");
        if (!ok) return;
        int lineH = (int)(font.charH * font.scale + 2.0f);
        std::string wide = "Alaron";
        int wideW = 0;
        for (const std::string& n : gBattleTextNames) {
            int w = Font::GetWidth(&font, n.c_str());
            if (w > wideW) wideW = w, wide = n;
        }
        int outcomes = Port_BattleTextOutcomeCount(), lines = Port_BattleTextLineCount();
        std::vector<int> anyLines(outcomes, 0), fitsWidest(outcomes, 0);
        int over = 0, badChar = 0, worst = 0;
        std::string worstText;
        // Q49: in a 16:9 window the box's text runs to CombatTextbox_TextRight's edge (the side scope's shift: the
        // window's 53.3 extra pixels and the 10 px tuck)
        const int wideRight = CombatTextbox_TextRight(160.0f * ((16.0f / 9.0f) / (4.0f / 3.0f) - 1.0f) + 10.0f);
        int worstWide = 0, threeRows = 0, twoRowsWide = 0;
        std::string worstWideText;
        int dmgFrom = -1, dmgTo = -1, numFrom = -1, numTo = -1;   // (U43: where build put the damage and the numbers)
        int groupsMeasured = 0, splits = 0, plainSplits = 0;
        std::string splitText;
        auto build = [&](int i, const char* a, const char* t, int family, char* text) {
            int outcome = Port_BattleTextFill(i, a, t, family, text);
            if (outcome < 0) return outcome;
            const char* name = Port_BattleTextOutcomeName(outcome);
            bool hit = strncmp(name, "HIT", 3) == 0 && strcmp(name, "HIT_IMMUNE") != 0;
            dmgFrom = dmgTo = -1;
            if (hit || strcmp(name, "FLASK_HIT") == 0) {   // (as the game adds them: Port_BattleTextHit)
                dmgFrom = (int)strlen(text) + 1;
                Port_BattleTextAddDamage(text, 999);
                dmgTo = (int)strlen(text) - 1;
            }
            numFrom = (int)strlen(text) + 1;
            Port_BattleTextAddNumbers(text, 100, 100);
            numTo = (int)strlen(text) - 1;
            return outcome;
        };
        for (int i = 0; i < lines; i++) {
            int own = Port_BattleTextLineFamily(i);
            char probe[256];
            int o = Port_BattleTextFill(i, "A", "T", 0, probe);
            if (o >= 0 && own < 0) anyLines[o]++;
            bool fitAll = true;
            for (int family = 0; family <= WEAPON_Total; family++) {
                if (own >= 0 && family != own) continue;
                const char* pairs[2][2] = {{"Alaron", wide.c_str()}, {wide.c_str(), "Alaron"}};
                for (auto& pr : pairs) {
                    char text[256];
                    if (build(i, pr[0], pr[1], family, text) < 0) continue;
                    for (const char* p = text; *p; p++)
                        if (strchr("%;#[]<>|_~\\`{}", *p)) badChar++;
                    int h = Font::GetHeight(&font, text, 76, 241);
                    if (h > worst) worst = h, worstText = Port_BattleTextReadable(text);
                    int hw = Font::GetHeight(&font, text, 76, wideRight);
                    if (hw > worstWide) worstWide = hw, worstWideText = Port_BattleTextReadable(text);
                    // U43 (B94): "999 damage." and "(100 vs 100)" each on one row, in 4:3 and at 16:9 (and how many
                    // would split with plain spaces, as before)
                    std::string plain = text;
                    for (char& ch : plain)
                        if ((u8)ch == 0x8A) ch = ' ';
                    for (int right : {241, wideRight}) {
                        groupsMeasured++;
                        if (SplitsGroup(&font, text, right, dmgFrom, dmgTo, numFrom, numTo))
                            splits++, splitText = Port_BattleTextReadable(text);
                        if (SplitsGroup(&font, plain.c_str(), right, dmgFrom, dmgTo, numFrom, numTo)) plainSplits++;
                    }
                    if (h > 2 * lineH) {   // (three rows in 4:3: how many take two in wide)
                        threeRows++;
                        if (hw <= 2 * lineH) twoRowsWide++;
                    }
                    if (h > 3 * lineH) {
                        over++;
                        Line("    too tall (%d px): %s", h, Port_BattleTextReadable(text));
                    }
                }
                char both[256];
                if (build(i, wide.c_str(), wide.c_str(), family, both) >= 0 &&
                    Font::GetHeight(&font, both, 76, 241) > 3 * lineH) fitAll = false;
            }
            if (o >= 0 && fitAll) fitsWidest[o]++;
        }
        int missing = 0, fallback = 0;
        std::string fallbackNames;
        for (int o = 0; o < outcomes; o++) {
            if (anyLines[o] == 0) {
                missing++;
                Line("    no line for any weapon: %s", Port_BattleTextOutcomeName(o));
            }
            if (fitsWidest[o] == 0) fallback++, fallbackNames += std::string(" ") + Port_BattleTextOutcomeName(o);
        }
        Check(lineH == 11 && over == 0 && badChar == 0 && missing == 0,
              "battle text: %d lines for %d outcomes (each with a line for any weapon); with Alaron against the widest "
              "name (%s), every weapon word, the damage and the numbers, all fit 3 lines of %d px (the "
              "tallest %d px: %s); %d characters the font lacks. %s on both sides: %d outcome(s) with no line that "
              "fits (the game's own line then):%s", lines, outcomes, wide.c_str(), lineH, worst, worstText.c_str(),
              badChar, wide.c_str(), fallback, fallbackNames.c_str());
        Check(CombatTextbox_TextRight(0.0f) == 241 && wideRight == SCREEN_WIDTH - 5 && CombatTextbox_TextRight(5.0f) == 251 &&
                  worstWide <= worst,
              "battle text in a wide window (Q49): the column from x 76 to %d at 16:9 (241 in 4:3, as shipped; 251 for a "
              "5-pixel shift: the gap to the radar kept); of the %d filled lines that take three rows in 4:3, %d take two "
              "(the tallest wide: %d px, %s)", wideRight, threeRows, twoRowsWide, worstWide, worstWideText.c_str());
        u8 noBreakCell = struct_unk_.textIndexies[0x8A - ' '], spaceCell = struct_unk_.textIndexies[0];
        int noBreakW = Font::GetCharWidth(&font, 0x8A), spaceW = Font::GetCharWidth(&font, ' ');
        Check(groupsMeasured > 0 && splits == 0 && noBreakCell == spaceCell && noBreakW == spaceW && spaceW > 0,
              "battle text's damage and numbers each kept on one row (U43, B94): %d lines measured in 4:3 and at 16:9, "
              "%d split \"999 damage.\" or \"(100 vs 100)\"%s%s (with plain spaces %d would, e.g. \"(100 vs\" / "
              "\"100)\"); character 0x8A, the no-break space, drawn with the space's cell (%u; the space's %u), %d px "
              "wide (the space %d)",
              groupsMeasured, splits, splits ? ": " : "", splitText.c_str(), plainSplits, noBreakCell, spaceCell,
              noBreakW, spaceW);
        Font::Free(&font);
    });
}

// B92 (the art audit's pick 4): every help line the options pages can show fits the page's foot, measured in pixels
// with the game's font as the help line draws it (WidgetClipText, the first face, scale 1) against OPTIONS_HELP_X to
// OPTIONS_HELP_X1 (272 pixels). A count of characters didn't do: REVIVAL's "CUT FROM THE GAME: THE FALLEN ARE GONE"
// had the allowed 38 and was 274 pixels, its last letter cut (M is 11 pixels, I is 4).
void CheckHelpLines() {
    Guarded("help lines", [] {
        FontStruct font{};
        if (!(Font::Init(&font, 1) && Font::LoadFace(&font, font_face[0].borg8, font_face[0].rows, font_face[0].cols))) {
            Check(false, "help lines: the font loads");
            return;
        }
        const int room = OPTIONS_HELP_X1 - OPTIONS_HELP_X;
        std::vector<std::string> lines = Options_HelpLines();
        int widest = 0;
        std::string widestText, over;
        for (const std::string& l : lines) {
            int w = (int)Font::GetWidth(&font, l.c_str());
            if (w > widest) widest = w, widestText = l;
            if (w > room) over += " \"" + l + "\" (" + std::to_string(w) + ")";
        }
        Check(lines.size() > 40 && over.empty(), "help lines: the options pages' %zu, each within the page's %d pixels "
              "(the widest %d: \"%s\")%s%s", lines.size(), room, widest, widestText.c_str(),
              over.empty() ? "" : "; too wide:", over.c_str());
        Font::Free(&font);
    });
}

void CheckFontFaces() {
    int faces = 0;
    while (faces < 3 && font_face[faces].borg8) faces++;
    Check(faces > 0, "font faces: %d in the table", faces);
    for (int f = 0; f < faces; f++) {
        const FontFace& face = font_face[f];
        char what[48];
        snprintf(what, sizeof what, "font face %d", f);
        Guarded(what, [&] {
            u32 used0 = get_memUsed();
            Borg8Header* b8 = loadBorg8(face.borg8);
            u16 rows = face.rows, cols = face.cols;
            u16 charW = b8->dat.Width / cols;
            std::vector<u16> sizes(rows * cols), original(rows * cols);
            FontStruct font{};
            gPortFontTopRowOnly = true;
            Font::SetupBorg8(&font, b8, original.data(), rows, cols);
            gPortFontTopRowOnly = false;
            bool measured = Font::SetupBorg8(&font, b8, sizes.data(), rows, cols);
            // The port's fix (the L and R icons): only cells the original measured blank may change; list them.
            u32 changed = 0, wrong = 0;
            char widened[256] = "";
            for (size_t k = 0; k < sizes.size(); k++) {
                if (sizes[k] == original[k]) continue;
                bool wasBlank = original[k] == 0 || original[k] > charW;
                if (!wasBlank || sizes[k] == 0 || sizes[k] > charW) wrong++;
                changed++;
                snprintf(widened + strlen(widened), sizeof widened - strlen(widened), " cell %u: %u -> %u", (u32)k,
                         original[k], sizes[k]);
            }
            Check(wrong == 0, "font face %d: %u cells measured on their widest row (their top row blank):%s", f,
                  changed, changed ? widened : " none");
            if (f == 0) {
                u8 cellL = struct_unk_.textIndexies[0x88 - ' '], cellR = struct_unk_.textIndexies[0x89 - ' '];
                bool lr = cellL < sizes.size() && cellR < sizes.size() && original[cellL] == 0 && original[cellR] == 0 &&
                          sizes[cellL] > 0 && sizes[cellL] <= charW && sizes[cellR] > 0 && sizes[cellR] <= charW;
                Check(lr, "font face 0: the L and R icons (0x88, 0x89: cells %u, %u) %u and %u wide (the original: %u, %u)",
                      cellL, cellR, cellL < sizes.size() ? sizes[cellL] : 0, cellR < sizes.size() ? sizes[cellR] : 0,
                      cellL < sizes.size() ? original[cellL] : 0, cellR < sizes.size() ? original[cellR] : 0);
            }
            // A cell that is all background is cut past its left edge: the original's loop then ends at 0 or wraps
            // to 0xFFFF (u16). That is the N64's behaviour too (font.h: the L and R button characters come out
            // invisible). Every other cell must measure 1..charW.
            bool fit = measured;
            u32 distinct = 0, blank = 0;
            bool seen[256] = {};
            for (u16 s : sizes) {
                if (s == 0 || s == 0xFFFF) {
                    blank++;
                    continue;
                }
                if (s > charW) fit = false;
                if (s < 256 && !seen[s]) seen[s] = true, distinct++;
            }
            Check(fit && distinct >= 4 && blank <= 5,
                  "font face %d (picture 0x%X, %ux%u, format %u): %u characters in %u x %u cells, measured 1..%u wide "
                  "(%u different widths), %u blank cells cut to 0 or 0xFFFF as on the N64", f, face.borg8,
                  b8->dat.Width, b8->dat.Height, b8->dat.format, rows * cols, cols, rows, charW, distinct, blank);
            char list[1024] = "";
            for (size_t k = 0; k < sizes.size(); k++)
                snprintf(list + strlen(list), sizeof list - strlen(list), "%u ", sizes[k]);
            Line("    widths: %s", list);
            borg8_free(b8);
            clearBorgFlag();
            Check(get_memUsed() == used0, "font face %d: freed again", f);
        });
    }
}

// A file a converter rejects stops the game with CRASH, naming it, and leaves nothing allocated.
void CheckRejection() {
    Guarded("rejection", [] {
        s32 index = -1;
        alignas(8) BorgListing l;
        for (s32 i = 0; i < kFiles && index < 0; i++)
            if (GetBorgItemInfo(&l, i) == 4 && l.Compression == Compress_None) index = i;
        if (index < 0) {
            Check(false, "rejection: no plain light file to test with");
            return;
        }
        l.compressed = l.uncompressed = 20;   // a light cut short
        u32 used0 = get_memUsed();
        bool crashed = false, named = false;
        try {
            Port_LoadBorgFile(index, &l, gBorgHeaderSizes[4], __LINE__);
        } catch (const GameCrash& c) {
            crashed = true;
            char want[32];
            snprintf(want, sizeof want, "Borg file %d (type 4", index);
            named = strstr(c.cause, want) != nullptr;
            Line("    %s", c.cause);
        }
        Check(crashed && named, "a light cut to 20 bytes stops with CRASH, naming the file");
        Check(get_memUsed() == used0, "and leaves nothing allocated (heap used %u, was %u)", get_memUsed(), used0);
    });
}

void ListCellSpots(const char* path);   // (the cell tour; below)
void ListDoors(const char* path);       // (the door tour; below)
void ListStoryObjects(const char* path);   // (the story tour; below)
void ListCellObjects(const char* path);    // (U77, the portals: every object; below)

void CheckPipeline() {
    Section("D6 asset pipeline");
    int converted = 0;
    char row[200] = "";
    for (int t = 0; t < kBorgTypes; t++)
        if (const PortBorgConverter* c = Port_BorgConverter(t)) {
            converted++;
            snprintf(row + strlen(row), sizeof row - strlen(row), " %d (%s)", t, c->name);
        }
    Line("  converted types:%s", converted ? row : " none");
    Check(converted == (int)(sizeof kSweeps / sizeof kSweeps[0]), "%d of the 12 used types converted, each with a sweep",
          converted);
    for (const TypeSweep& s : kSweeps) Sweep(s);
    static const char* const kFormats[10] = { "?", "RGBA32", "RGBA16", "IA16", "CI8", "IA8", "I8", "CI4", "IA4", "I4" };
    char formats[200] = "";
    for (int f = 1; f < 10; f++)
        if (gPictureFormats[f])
            snprintf(formats + strlen(formats), sizeof formats - strlen(formats), " %s %u", kFormats[f], gPictureFormats[f]);
    Line("    picture loads by format (shared and private copies):%s", formats);
    Check(gTexRougher == 0 && gTexSmoother > 1000,
          "textures in plain row order: odd rows match their neighbours better in %u, worse in %u, about the same in %u "
          "(flat or noisy)", gTexSmoother, gTexRougher, gTexFlat);
    Check(gMusicInstruments > 0, "music: %u instruments loaded as samples and attached (shared loads)", gMusicInstruments);
    Check(gDialogueLines > 0, "dialogue: %u script lines (each line's text read through get_borg_13_text) and %u actors checked", gDialogueLines,
          gDialogueActors);
    Check(gDialogueActorSlots == 0, "dialogue: every actor's player slot is 0 in the files (%u aren't): it starts empty",
          gDialogueActorSlots);
    Check(gAnimKeys > 0, "animations: %llu key frames and %llu values checked through the loaded pointers (shared loads)",
          (unsigned long long)gAnimKeys, (unsigned long long)gAnimValues);
    Check(gAnimSets > 0, "animated objects: %u animation sets and %u branches checked (once per file)", gAnimSets,
          gAnimBranches);
    Check(gAnimBadBranches == 0, "animated objects: every branch goes to a set its file has (%u don't)", gAnimBadBranches);   // K11f
    Check(gGeoLists > 0, "geometry: %u display lists (%llu commands) and %llu vertices checked (once per file)", gGeoLists,
          (unsigned long long)gGeoCommands, (unsigned long long)gGeoVertices);
    Check(gModelParts > 0, "models: %u transforms, %u files loaded with them (cameras, lights, geometry, textures), %u "
          "particle emitters checked (once per file)", gModelParts, gModelLoads, gModelParticles);
    {
        char kinds[200] = "";
        for (int k = 0; k < 13; k++) snprintf(kinds + strlen(kinds), sizeof kinds - strlen(kinds), " %u", gMapKinds[k]);
        Check(gMapObjects > 0, "maps: %u triangles and %u objects checked, %u file references of the right type "
              "(objects per kind:%s)", gMapTriangles, gMapObjects, gMapRefs, kinds);
    }
    CheckModelScenes();
    CheckManyUsers();
    CheckMovingTextures();
    Check(gSampleBe > 0 && gSampleLe == 0,
          "samples: the 16-bit ones are big-endian (smooth read that way) in %u, little-endian in %u, unclear in %u; "
          "%u are 8-bit", gSampleBe, gSampleLe, gSampleUnclear, gSample8);
    CheckFontFaces();
    CheckBattleText();     // U36 (Q38)
    CheckAimInfo();        // U48 (Q56)
    CheckHelpLines();      // B92 (the art audit's pick 4)
    CheckBattlefields();   // K2 (B03)
    CheckBattleGrids();    // the battle tour (BT-01)
    CheckTerrains();
    ListMonsterParties();
    CheckDialogueBattles();
    ListRecruitNPCs();
    ListChestFlags();
    ListFreeFlags();
    CheckMapPatches();
    CheckArrivalPatches();                             // U18 (the door tour)
    CheckPlaceholderScene();                           // U26 (the dialogue tour, DL-02)
    CheckCartObjects();                                // U33 (Q36)
    CheckPartySizes();                                 // U15 (sweep 4, C4-01, C4-02)
    CheckGuideWay();     // V2 (Q34)
    CheckDialoguePatches();
    CheckDialogueEnds();
    CheckDialogueGoldChecks();                         // U15 (sweep 4, B4-07)
    ListFlagRefs();
    ListPlacements();
    if (getenv("AMANN_FLOATERS")) ListFloaters();
    if (const char* spots = getenv("AMANN_CELL_SPOTS")) ListCellSpots(spots);   // the cell tour
    if (const char* doors = getenv("AMANN_DOORS")) ListDoors(doors);   // the door tour
    if (const char* story = getenv("AMANN_STORY_OBJECTS")) ListStoryObjects(story);   // the story tour
    if (const char* all = getenv("AMANN_CELL_OBJECTS")) ListCellObjects(all);   // U77: every map object
    CheckRejection();
}

// The cell tour (sweep idea 1, claude/CELL_TOUR_PLAN.md): a standing spot in every cell of the 16 playable regions,
// written as a table to the file AMANN_CELL_SPOTS names (the full run only, like the other research lists). First
// choice: where a door or teleporter of any map drops the player in that cell (its arrival reference point, in the
// cell's own frame, as TeleportPlayer places him); otherwise the middle of the solid, upward-facing floor triangle
// nearest the cell's centre with room above it (no solid triangle within 2.5 over it) and not a trigger's. A cell
// with neither is listed as "none". Columns: region, cellX, cellY, x, z, y, source, note.
namespace {
struct TourRegion { const char* name; const mapDataList* list; u32 count; };
const TourRegion kTourRegions[] = {
    {"Overworld", mapDataList_Overworld, 173}, {"GoblinCamp", mapDataList_GoblinCamp, 20}, {"PortSaiid", mapDataList_PortSaiid, 22},
    {"Lighthouse", mapDataList_Lighthouse, 5}, {"GwerniaCastle", mapDataList_GwerniaCastle, 43}, {"GwerniaInteriors", mapDataList_GwerniaInteriors, 12},
    {"MiscInteriors", mapDataList_MiscInteriors, 26}, {"Erromon", mapDataList_Erromon, 29}, {"Terminor", mapDataList_Terminor, 35},
    {"Barrow", mapDataList_Barrow, 17}, {"RoogsCave", mapDataList_RoogsCave, 6}, {"JundarInteriors", mapDataList_JundarInteriors, 27},
    {"EhudTower", mapDataList_EhudTower, 64}, {"Ugarit", mapDataList_Ugarit, 37}, {"Ugarit2", mapDataList_Ugarit2, 8},
    {"ChaosIsle", mapDataList_ChaosIsle, 7}};
struct TourArrival { u32 region, x, y; u16 ref; u32 fromFile; u16 fromObj; char name[17]; };

// The height of triangle <p> at (x, z), or false when (x, z) isn't over it.
bool TriangleHeightAt(const borg9_phys& p, float x, float z, float* y) {
    const vec3f &a = *p.verts[0], &b = *p.verts[1], &c = *p.verts[2];
    float d = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);
    if (fabsf(d) < 1e-6f) return false;
    float l1 = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / d;
    float l2 = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / d;
    float l3 = 1.0f - l1 - l2;
    if (l1 < -1e-4f || l2 < -1e-4f || l3 < -1e-4f) return false;
    *y = l1 * a.y + l2 * b.y + l3 * c.y;
    return true;
}
// Solid, and not a trigger of a teleporter or a dialogue spot (camera triggers are floors like any other; the raw
// data names the trigger's object in the ground type's low 7 bits, attachPhysicsProperties moves them up).
bool SolidTriangle(const Borg9Data& d, const borg9_phys& p) {
    if (p.flags & B9Phys_0001) return false;
    if ((p.GroundType & B9Ground_mf000) != B9Ground_VoxTrigger) return true;
    u32 obj = p.GroundType & 0x7F;
    if (obj >= d.voxelObjCount) return false;
    u16 type = d.voxelObjs[obj].header.type;
    return type != VOXEL_Teleporter && type != VOXEL_Dialouge;
}
// Solid floor under (x, z) within [y - below, y + above]: the highest such height.
bool FloorNear(const Borg9Data& d, float x, float z, float y, float below, float above, float* floorY) {
    bool found = false;
    for (u32 i = 0; i < d.borghpys_count; i++) {
        const borg9_phys& p = d.phys_pointer[i];
        if (!SolidTriangle(d, p) || p.normal.y < 0.5f) continue;
        float h;
        if (!TriangleHeightAt(p, x, z, &h) || h < y - below || h > y + above) continue;
        if (!found || h > *floorY) *floorY = h;
        found = true;
    }
    return found;
}
// Room to stand at (x, y, z): no solid triangle over it within <room>.
bool Headroom(const Borg9Data& d, float x, float z, float y, float room) {
    for (u32 i = 0; i < d.borghpys_count; i++) {
        const borg9_phys& p = d.phys_pointer[i];
        if (p.flags & B9Phys_0001) continue;
        float h;
        if (TriangleHeightAt(p, x, z, &h) && h > y + 0.1f && h < y + room) return false;
    }
    return true;
}
} // namespace

void ListCellSpots(const char* path) {
    FILE* out = fopen(path, "w");
    if (!out) {
        Line("    cell spots: can't write %s", path);
        return;
    }
    const u32 regionCount = sizeof(kTourRegions) / sizeof(kTourRegions[0]);
    // pass 1: every teleporter of every cell, by where it arrives
    std::vector<TourArrival> arrivals;
    for (u32 r = 0; r < regionCount; r++)
        for (u32 i = 0; i < kTourRegions[r].count; i++) {
            const mapDataList& m = kTourRegions[r].list[i];
            if (m.mapShortA == 0 && m.MapShortB == 0) break;
            if (!m.borg5 || !m.borg9 || get_borg_listing_type(m.borg9) != 9) continue;
            clearBorgFlag();
            Borg9Header* h = (Borg9Header*)getBorgItem(m.borg9);
            if (!h) continue;
            for (u32 v = 0; v < h->dat.voxelObjCount; v++) {
                const voxelObject& V = h->dat.voxelObjs[v];
                if (V.header.type != VOXEL_Teleporter || V.teleport.refPoint_Pos == 0x7FF8) continue;
                TourArrival a = {V.teleport.MapDatA, V.teleport.MapShort1, V.teleport.MapShort2, V.teleport.refPoint_Pos,
                                 m.borg9, (u16)v, {0}};
                memcpy(a.name, V.teleport.name, 16);
                arrivals.push_back(a);
            }
            n64BorgCollisionZone_free(h);
        }
    // pass 2: each cell's spot
    u32 cells = 0, byDoor = 0, byFloor = 0, none = 0;
    fprintf(out, "region\tcellX\tcellY\tx\tz\ty\tsource\tnote\n");
    for (u32 r = 0; r < regionCount; r++)
        for (u32 i = 0; i < kTourRegions[r].count; i++) {
            const mapDataList& m = kTourRegions[r].list[i];
            if (m.mapShortA == 0 && m.MapShortB == 0) break;
            if (!m.borg5 || !m.borg9 || get_borg_listing_type(m.borg9) != 9) continue;
            cells++;
            clearBorgFlag();
            Borg9Header* h = (Borg9Header*)getBorgItem(m.borg9);
            if (!h) {
                fprintf(out, "%u\t%u\t%u\t-\t-\t-\tnone\tmap file %u not loaded\n", r, m.mapShortA, m.MapShortB, m.borg9);
                none++;
                continue;
            }
            const Borg9Data& d = h->dat;
            bool done = false;
            // the cell's size is the region's, as BorgMaps::LoadMap sets mapCellSize: MiscInteriors 500, Erromon 30,
            // Terminor 200, Barrow 25, EhudTower 1000, the rest 100; a cell's collision (and a door's arrival point)
            // can reach past it, into the next; a spot must be inside (the warp tool reads a negative x or z as "none")
            static const float kCellSize[16] = {100, 100, 100, 100, 100, 100, 500, 30, 200, 25, 100, 100, 1000, 100, 100, 100};
            const float sizeX = kCellSize[r], sizeZ = kCellSize[r];
            // a door's arrival point (with floor under it, so a dead reference doesn't count)
            for (const TourArrival& a : arrivals) {
                if (done) break;
                if (a.region != r || a.x != m.mapShortA || a.y != m.MapShortB) continue;
                for (u32 v = 0; v < d.voxelObjCount && !done; v++) {
                    const voxelObject& V = d.voxelObjs[v];
                    if (V.header.type != VOXEL_ReferencePoint || V.refpoint.refpointID != a.ref) continue;
                    vec3f p = V.header.pos;
                    if (p.x < 0.3f || p.z < 0.3f || p.x > sizeX - 0.3f || p.z > sizeZ - 0.3f) continue;   // (over the cell's edge)
                    float fy;
                    if (!FloorNear(d, p.x, p.z, p.y, 3.0f, 1.5f, &fy)) continue;
                    fprintf(out, "%u\t%u\t%u\t%.2f\t%.2f\t%.2f\tdoor\tfrom file %u obj %u \"%s\", floor %.2f\n", r,
                            m.mapShortA, m.MapShortB, p.x, p.z, p.y, a.fromFile, a.fromObj, a.name, fy);
                    byDoor++;
                    done = true;
                }
            }
            // the cell's solid floor area and extent: almost none is a placeholder cell (no ground to stand on)
            float area = 0.0f, minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
            for (u32 t = 0; t < d.borghpys_count; t++) {
                const borg9_phys& p = d.phys_pointer[t];
                for (int k = 0; k < 3; k++) {
                    minX = fminf(minX, p.verts[k]->x); maxX = fmaxf(maxX, p.verts[k]->x);
                    minZ = fminf(minZ, p.verts[k]->z); maxZ = fmaxf(maxZ, p.verts[k]->z);
                }
                if (!SolidTriangle(d, p) || p.normal.y < 0.7f) continue;
                const vec3f &a = *p.verts[0], &b = *p.verts[1], &c = *p.verts[2];
                area += 0.5f * fabsf((b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z));
            }
            if (!done && area < 25.0f) {
                fprintf(out, "%u\t%u\t%u\t-\t-\t-\tnone\tplaceholder: %u triangles, floor area %.2f, x %.1f..%.1f, z %.1f..%.1f\n",
                        r, m.mapShortA, m.MapShortB, d.borghpys_count, area, minX, maxX, minZ, maxZ);
                none++;
                done = true;
            }
            if (!done) {
                // the floor nearest the cell's centre, inside the cell
                const float halfX = sizeX * 0.5f, halfZ = sizeZ * 0.5f;
                std::vector<std::pair<float, u32>> order;
                for (u32 t = 0; t < d.borghpys_count; t++) {
                    const borg9_phys& p = d.phys_pointer[t];
                    if (!SolidTriangle(d, p) || p.normal.y < 0.7f) continue;
                    float cx = (p.verts[0]->x + p.verts[1]->x + p.verts[2]->x) / 3.0f;
                    float cz = (p.verts[0]->z + p.verts[1]->z + p.verts[2]->z) / 3.0f;
                    if (cx < 0.3f || cz < 0.3f || cx > sizeX - 0.3f || cz > sizeZ - 0.3f) continue;   // (another cell's ground)
                    order.push_back({(cx - halfX) * (cx - halfX) + (cz - halfZ) * (cz - halfZ), t});
                }
                std::sort(order.begin(), order.end());
                for (int pass = 0; pass < 2 && !done; pass++)   // (room 2.5, then 1.5 for low rooms)
                for (const auto& o : order) {
                    const borg9_phys& p = d.phys_pointer[o.second];
                    float cx = (p.verts[0]->x + p.verts[1]->x + p.verts[2]->x) / 3.0f;
                    float cz = (p.verts[0]->z + p.verts[1]->z + p.verts[2]->z) / 3.0f;
                    float cy;
                    if (!TriangleHeightAt(p, cx, cz, &cy)) continue;
                    float top;
                    if (FloorNear(d, cx, cz, cy, 0.05f, 0.05f, &top) && top > cy + 0.01f) continue;   // (a floor at the same spot above)
                    if (!Headroom(d, cx, cz, cy, pass ? 1.5f : 2.5f)) continue;
                    fprintf(out, "%u\t%u\t%u\t%.2f\t%.2f\t%.2f\tfloor\ttriangle %u, %.1f from the centre, %u floor triangles%s\n",
                            r, m.mapShortA, m.MapShortB, cx, cz, cy, o.second, sqrtf(o.first), (u32)order.size(),
                            pass ? ", low room (1.5 to 2.5 above)" : "");
                    byFloor++;
                    done = true;
                    break;
                }
            }
            if (!done) {
                char what[256] = "";
                if (d.borghpys_count == 1) {
                    const borg9_phys& p = d.phys_pointer[0];
                    snprintf(what, sizeof what, " (normal y %.2f, flags 0x%x, ground 0x%x, heights %.1f %.1f %.1f)", p.normal.y,
                             p.flags, p.GroundType, p.verts[0]->y, p.verts[1]->y, p.verts[2]->y);
                }
                if (d.borghpys_count > 1) {
                    u32 up = 0, upSolid = 0, upTrig = 0, upNoCol = 0;
                    for (u32 t = 0; t < d.borghpys_count; t++) {
                        const borg9_phys& p = d.phys_pointer[t];
                        if (p.normal.y < 0.7f) continue;
                        up++;
                        if (p.flags & B9Phys_0001) upNoCol++;
                        else if ((p.GroundType & B9Ground_mf000) == B9Ground_VoxTrigger) upTrig++;
                        else upSolid++;
                    }
                    snprintf(what, sizeof what, " (%u facing up: %u solid, %u triggers, %u not solid; origin %.1f %.1f %.1f, "
                             "sections %.1f x %.1f, %d x %d; x %.1f..%.1f, z %.1f..%.1f)", up, upSolid, upTrig, upNoCol,
                             d.floatsA.x, d.floatsA.y, d.floatsA.z, d.floatsB.x, d.floatsB.y, (s16)d.shortA, (s16)d.shortB,
                             minX, maxX, minZ, maxZ);
                }
                fprintf(out, "%u\t%u\t%u\t-\t-\t-\tnone\t%u triangles, no floor with room%s\n", r, m.mapShortA, m.MapShortB,
                        d.borghpys_count, what);
                none++;
            }
            n64BorgCollisionZone_free(h);
        }
    fclose(out);
    Line("    cell spots: %u cells, %u at a door's arrival, %u on the floor nearest the centre, %u with none (%zu "
         "teleporters read); table in %s", cells, byDoor, byFloor, none, arrivals.size(), path);
}

// The door tour (claude/DOOR_TOUR_PLAN.md): every teleporter of the 16 playable regions with what opening it needs and
// where it leads, written as a table to the file AMANN_DOORS names (the full run only). Columns: region, cellX, cellY,
// object, name, tangible, secret flag and skill value (a secret door only with both), lock level, lock flag, trap (its
// level when armed: teleport_trap springs while trapBool16 is set and TrapFlag isn't, at any level but 0xFF; else -),
// trap flag, trap disarm flag, show flags (A, C, bits),
// destination region, cellX, cellY, arrival point id, arrival x, z, y, arrival note, camera point id, camera note.
// The notes are findings before anything runs: a destination cell that doesn't exist, an arrival or camera point
// missing, an arrival point over its cell's edge or with no floor under it.
void ListDoors(const char* path) {
    FILE* out = fopen(path, "w");
    if (!out) {
        Line("    doors: can't write %s", path);
        return;
    }
    static const float kCellSize[16] = {100, 100, 100, 100, 100, 100, 500, 30, 200, 25, 100, 100, 1000, 100, 100, 100};
    const u32 regionCount = sizeof(kTourRegions) / sizeof(kTourRegions[0]);
    fprintf(out, "region\tcellX\tcellY\tobject\tname\ttangible\tsecretFlag\tsecretVal\tlockLv\tlockFlag\ttrap\ttrapFlag\ttrapDisarmFlag\tflagA\tflagC\tbits\t"
                 "toRegion\ttoX\ttoY\tarrivalId\tx\tz\ty\tarrival\tcameraId\tcamera\n");
    u32 doors = 0, noCell = 0, noPoint = 0, overEdge = 0, noFloor = 0, noCam = 0, locked = 0, secret = 0, trapped = 0;
    for (u32 r = 0; r < regionCount; r++)
        for (u32 i = 0; i < kTourRegions[r].count; i++) {
            const mapDataList& m = kTourRegions[r].list[i];
            if (m.mapShortA == 0 && m.MapShortB == 0) break;
            if (!m.borg5 || !m.borg9 || get_borg_listing_type(m.borg9) != 9) continue;
            // this cell's doors first (the next getBorgItem may reuse the memory: copy them out)
            std::vector<std::pair<u16, voxelObject>> mine;
            clearBorgFlag();
            Borg9Header* h = (Borg9Header*)getBorgItem(m.borg9);
            if (!h) continue;
            for (u32 v = 0; v < h->dat.voxelObjCount; v++)
                if (h->dat.voxelObjs[v].header.type == VOXEL_Teleporter) mine.push_back({(u16)v, h->dat.voxelObjs[v]});
            n64BorgCollisionZone_free(h);
            for (const auto& [index, V] : mine) {
                const teleport_dat& t = V.teleport;
                doors++;
                char name[17] = {0};
                memcpy(name, t.name, 16);
                for (char* c = name; *c; c++) if (*c == '\t' || *c == '\n') *c = ' ';
                if (t.lock_lv) locked++;
                if (t.secrect_door_flag && t.secretDoorVal) secret++;
                const bool armed = t.trapBool16 && t.trap_value != 0xFF;
                if (armed) trapped++;
                char trap[8];
                if (armed) snprintf(trap, sizeof trap, "%u", t.trap_value);
                else snprintf(trap, sizeof trap, "-");
                // the destination
                const mapDataList* dest = nullptr;
                if (t.MapDatA < regionCount)
                    for (u32 k = 0; k < kTourRegions[t.MapDatA].count; k++) {
                        const mapDataList& d = kTourRegions[t.MapDatA].list[k];
                        if (d.mapShortA == 0 && d.MapShortB == 0) break;
                        if (d.mapShortA == t.MapShort1 && d.MapShortB == t.MapShort2 && d.borg5 && d.borg9) dest = &d;
                    }
                std::string arrival = "ok", camera = t.refPoint_Cam ? "ok" : "none";
                vec3f at = {0, 0, 0};
                if (!dest) { arrival = "NO CELL"; noCell++; }
                else if (t.refPoint_Pos == 0x7FF8) arrival = "the door's own position";
                else {
                    clearBorgFlag();
                    Borg9Header* dh = (Borg9Header*)getBorgItem(dest->borg9);
                    if (dh) {
                        const Borg9Data& d = dh->dat;
                        bool found = false, cam = false;
                        for (u32 v = 0; v < d.voxelObjCount; v++) {
                            const voxelObject& P = d.voxelObjs[v];
                            if (P.header.type != VOXEL_ReferencePoint) continue;
                            if (P.refpoint.refpointID == t.refPoint_Pos) { at = P.header.pos; found = true; }
                            if (t.refPoint_Cam && P.refpoint.refpointID == t.refPoint_Cam) cam = true;
                        }
                        const float S = kCellSize[t.MapDatA];
                        float fy;
                        if (!found) { arrival = "NO POINT"; noPoint++; }
                        else if (at.x < 0.0f || at.z < 0.0f || at.x > S || at.z > S) { arrival = "over the cell's edge"; overEdge++; }
                        else if (!FloorNear(d, at.x, at.z, at.y, 3.0f, 1.5f, &fy)) { arrival = "NO FLOOR under it"; noFloor++; }
                        if (t.refPoint_Cam && !cam) { camera = "NO POINT"; noCam++; }
                        n64BorgCollisionZone_free(dh);
                    }
                }
                fprintf(out, "%u\t%u\t%u\t%u\t%s\t%u\t%u\t%u\t%u\t%u\t%s\t%u\t%u\t%u\t%u\t0x%04x\t%u\t%u\t%u\t%u\t%.2f\t%.2f\t%.2f\t%s\t%u\t%s\n",
                        r, m.mapShortA, m.MapShortB, index, name, (V.header.Bitfeild & VOXEL_Tangible) ? 1 : 0, t.secrect_door_flag, t.secretDoorVal,
                        t.lock_lv, t.lock_flag, trap, t.TrapFlag, t.trapDisarmFlag, V.header.flagA, V.header.flagC, V.header.Bitfeild,
                        t.MapDatA, t.MapShort1, t.MapShort2, t.refPoint_Pos, at.x, at.z, at.y, arrival.c_str(), t.refPoint_Cam,
                        camera.c_str());
            }
        }
    fclose(out);
    Line("    doors: %u teleporters (%u locked, %u secret, %u trapped); destination cell missing %u, arrival point missing "
         "%u, over its cell's edge %u, no floor under it %u; camera point missing %u; table in %s", doors, locked, secret,
         trapped, noCell, noPoint, overEdge, noFloor, noCam, path);
}

// The story tour (sweep idea 3, claude/STORY_TOUR_PLAN.md): every map object of the 16 playable regions whose showing
// or use depends on an event flag the story sets, written as a table to the file AMANN_STORY_OBJECTS names (the full
// run only). An object is shown when its bit 7 (VOXEL_CheckFlagC) xor its flag C holds (VoxelObjectIsVisible; flag 0:
// the bit alone, 1: flipped) and its kind's own test passes: doors, triggers and scenes read flag C again, monster
// parties flag A with bit 8 (IsObjectShown; a battle also goes once its flag B, "won", is set); doors, triggers and
// dialogue spots are used only while flag A with bit 8 holds (trigger_event_flag_check). Listed: every object with a
// flag C, or a flag A its kind reads, of 2 or more. Columns: region, cellX, cellY, object, kind, flagA, flagB, flagC,
// bits, shownNew (flag C's test at a new game), usableNew (flag A's), computedC/computedA (1: a computed flag), what
// (a door's name, a dialogue's file, a party's entity, a container's gold).
void ListStoryObjects(const char* path) {
    FILE* out = fopen(path, "w");
    if (!out) {
        Line("    story objects: can't write %s", path);
        return;
    }
    load_gamestateFunnel();   // a new game's flags
    static const char* const kKinds[] = {"scene", "container", "light", "audio", "wandernode", "monster", "refpoint", "door",
                                         "camera", "dialogue", "trigger", "savepoint", "code"};
    auto test = [](u16 flag, u16 bits, u16 mask) -> int {
        int state = (bits & mask) != 0;
        if (flag == 0) return state;
        if (flag == 1) return state ^ 1;
        return getEventFlag(flag) ^ state;
    };
    auto computed = [](u16 flag) { return flag >= 2 && flag < gameStates->flagTotal && gameStates->states[flag].type != FLAG_BIT; };
    const u32 regionCount = sizeof(kTourRegions) / sizeof(kTourRegions[0]);
    fprintf(out, "region\tcellX\tcellY\tobject\tkind\tflagA\tflagB\tflagC\tbits\tshownNew\tusableNew\tcomputedC\tcomputedA\twhat\n");
    u32 listed = 0, cells = 0, hiddenNew = 0, perKind[13] = {};
    for (u32 r = 0; r < regionCount; r++)
        for (u32 i = 0; i < kTourRegions[r].count; i++) {
            const mapDataList& m = kTourRegions[r].list[i];
            if (m.mapShortA == 0 && m.MapShortB == 0) break;
            if (!m.borg5 || !m.borg9 || get_borg_listing_type(m.borg9) != 9) continue;
            clearBorgFlag();
            Borg9Header* h = (Borg9Header*)getBorgItem(m.borg9);
            if (!h) continue;
            bool any = false;
            for (u32 v = 0; v < h->dat.voxelObjCount; v++) {
                const voxelObject& V = h->dat.voxelObjs[v];
                u16 type = V.header.type, a = V.header.flagA, c = V.header.flagC;
                bool readsA = type == VOXEL_Teleporter || type == VOXEL_Trigger || type == VOXEL_Dialouge || type == VOXEL_MonsterParty;
                if (type > 12 || (c < 2 && !(readsA && a >= 2))) continue;
                char what[40] = "";
                if (type == VOXEL_Teleporter) { memcpy(what, V.teleport.name, 16); what[16] = 0; }
                else if (type == VOXEL_Dialouge) snprintf(what, sizeof what, "dialogue %u", V.dialoug.borg_13);
                else if (type == VOXEL_MonsterParty)
                    snprintf(what, sizeof what, "%s %04X", V.monster.borg_13 ? "talker" : "party", (u16)V.monster.entityID);
                else if (type == VOXEL_Container) snprintf(what, sizeof what, "gold %u", V.container.Gold);
                for (char* x = what; *x; x++) if (*x == '\t' || *x == '\n') *x = ' ';
                int shown = test(c, V.header.Bitfeild, VOXEL_CheckFlagC);
                if (type == VOXEL_MonsterParty) shown = shown && test(a, V.header.Bitfeild, VOXEL_Flag100);
                int usable = readsA ? test(a, V.header.Bitfeild, VOXEL_Flag100) : 1;
                fprintf(out, "%u\t%u\t%u\t%u\t%s\t%u\t%u\t%u\t0x%04x\t%d\t%d\t%d\t%d\t%s\n", r, m.mapShortA, m.MapShortB, v, kKinds[type], a,
                        V.header.flagB, c, V.header.Bitfeild, shown, usable, computed(c), computed(a), what);
                listed++;
                perKind[type]++;
                if (!shown || !usable) hiddenNew++;
                any = true;
            }
            if (any) cells++;
            n64BorgCollisionZone_free(h);
        }
    fclose(out);
    char kinds[240] = "";
    for (int k = 0; k < 13; k++)
        if (perKind[k]) snprintf(kinds + strlen(kinds), sizeof kinds - strlen(kinds), " %s %u", kKinds[k], perKind[k]);
    Line("    story objects: %u in %u cells (%u hidden or unusable at a new game);%s; table in %s", listed, cells, hiddenNew, kinds, path);
}

// U77 (research for the portals' "found" note): every map object of the playable regions, written as a table to the
// file AMANN_CELL_OBJECTS names (the full run only): its place, kind, header flags and bits, and what its kind holds
// (a door's or a dialogue spot's destination, a trigger's kind and flags, a scene's models).
void ListCellObjects(const char* path) {
    FILE* out = fopen(path, "w");
    if (!out) {
        Line("    cell objects: can't write %s", path);
        return;
    }
    static const char* const kKinds[] = {"scene", "container", "light", "audio", "wandernode", "monster", "refpoint", "door",
                                         "camera", "dialogue", "trigger", "savepoint", "code"};
    fprintf(out, "region\tcellX\tcellY\tobject\tkind\tx\ty\tz\tsize\tbits\tflagA\tflagB\tflagC\tlink0\tlink1\twhat\n");
    u32 listed = 0;
    const u32 regionCount = sizeof(kTourRegions) / sizeof(kTourRegions[0]);
    for (u32 r = 0; r < regionCount; r++)
        for (u32 i = 0; i < kTourRegions[r].count; i++) {
            const mapDataList& m = kTourRegions[r].list[i];
            if (m.mapShortA == 0 && m.MapShortB == 0) break;
            if (!m.borg5 || !m.borg9 || get_borg_listing_type(m.borg9) != 9) continue;
            clearBorgFlag();
            Borg9Header* h = (Borg9Header*)getBorgItem(m.borg9);
            if (!h) continue;
            for (u32 v = 0; v < h->dat.voxelObjCount; v++) {
                const voxelObject& V = h->dat.voxelObjs[v];
                u16 type = V.header.type;
                char what[120] = "";
                if (type == VOXEL_Teleporter) {
                    char name[17];
                    memcpy(name, V.teleport.name, 16);
                    name[16] = 0;
                    snprintf(what, sizeof what, "%s to %u (%u,%u) point %u", name, V.teleport.MapDatA, V.teleport.MapShort1,
                             V.teleport.MapShort2, V.teleport.refPoint_Pos);
                } else if (type == VOXEL_Dialouge) {
                    char name[57];
                    memcpy(name, V.dialoug.name, 56);
                    name[56] = 0;
                    snprintf(what, sizeof what, "dialogue %u to %u (%u,%u) point %u %s", V.dialoug.borg_13, V.dialoug.MapDatA,
                             V.dialoug.MapShortA, V.dialoug.MapShortB, V.dialoug.RefPointID, name);
                } else if (type == VOXEL_Trigger)
                    snprintf(what, sizeof what, "trigger kind %d flags %u %u %u", V.trigger.triggertype, V.trigger.flagA,
                             V.trigger.flagB, V.trigger.flagC);
                else if (type == VOXEL_Scene)
                    snprintf(what, sizeof what, "models %u: %u %u %u flags 0x%x", V.scene.BorgCount, V.scene.borgArray[0].borgIndex,
                             V.scene.borgArray[1].borgIndex, V.scene.borgArray[2].borgIndex, V.scene.sceneflags);
                else if (type == VOXEL_MonsterParty)
                    snprintf(what, sizeof what, "%s %04X", V.monster.borg_13 ? "talker" : "party", (u16)V.monster.entityID);
                for (char* x = what; *x; x++) if (*x == '\t' || *x == '\n') *x = ' ';
                fprintf(out, "%u\t%u\t%u\t%u\t%s\t%.2f\t%.2f\t%.2f\t%.2f\t0x%04x\t%u\t%u\t%u\t%u\t%u\t%s\n", r, m.mapShortA,
                        m.MapShortB, v, type <= 12 ? kKinds[type] : "?", V.header.pos.x, V.header.pos.y, V.header.pos.z,
                        V.header.size, V.header.Bitfeild, V.header.flagA, V.header.flagB, V.header.flagC, V.header.LinkID[0],
                        V.header.LinkID[1], what);
                listed++;
            }
            n64BorgCollisionZone_free(h);
        }
    fclose(out);
    Line("    cell objects: %u; table in %s", listed, path);
}

// ---- D18: everything ----

// All 14,585 files in listing order, each loaded as the game loads its type (a private copy for animated objects
// and models, shared for the rest) and freed with its type's free function; at the end the heap and every type's
// count are back where they started. Then a type without a converter must stop with CRASH and leak nothing.
void CheckEverything() {
    Section("D18 everything");
    Guarded("all files", [] {
        auto start = std::chrono::steady_clock::now();
        u32 used0 = get_memUsed(), loaded = 0, perType[kBorgTypes] = {};
        u32 count0[kBorgTypes];
        for (int t = 0; t < kBorgTypes; t++) count0[t] = borg_count[t];
        u64 peak = 0;
        bool ok = true;
        s32 firstBad = -1;
        for (s32 i = 0; i < kFiles; i++) {
            s16 type = get_borg_listing_type(i);
            const TypeSweep* s = nullptr;
            for (const TypeSweep& x : kSweeps)
                if (x.type == type) s = &x;
            if (!s) {
                ok = false;
                if (firstBad < 0) firstBad = i;
                continue;
            }
            if (s->privateOnly) setBorgFlag();
            else clearBorgFlag();
            borgHeader* h = getBorgItem(i);
            if (!h) {
                ok = false;
                if (firstBad < 0) firstBad = i;
                continue;
            }
            if (get_memUsed() - used0 > peak) peak = get_memUsed() - used0;
            s->free(h);
            clearBorgFlag();
            loaded++;
            perType[type]++;
        }
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        char row[200] = "";
        for (int t = 0; t < kBorgTypes; t++)
            if (perType[t]) snprintf(row + strlen(row), sizeof row - strlen(row), " %d:%u", t, perType[t]);
        Line("    files per type:%s", row);
        Check(ok && loaded == (u32)kFiles,
              "all %u of %d Borg files loaded (each as the game loads its type) and freed in one pass, %.2f s; largest "
              "single load %llu KB%s", loaded, kFiles, secs, (unsigned long long)(peak / 1024),
              firstBad >= 0 ? "; a file failed to load" : "");
        bool counts = true;
        for (int t = 0; t < kBorgTypes; t++)
            if (borg_count[t] != count0[t]) counts = false;
        Check(get_memUsed() == used0 && counts, "after all files: heap used %u (was %u), every type's count back",
              get_memUsed(), used0);
    });
    Guarded("type without a converter", [] {
        alignas(8) BorgListing l;
        GetBorgItemInfo(&l, 0);
        l.Type = 14;   // (no file in the ROM has it)
        u32 used0 = get_memUsed();
        bool crashed = false, named = false;
        try {
            Port_LoadBorgFile(0, &l, sizeof(borgHeader), __LINE__);
        } catch (const GameCrash& c) {
            crashed = true;
            named = strstr(c.cause, "without a converter") != nullptr;
        }
        Check(crashed && named && get_memUsed() == used0,
              "a type without a converter (14) stops with CRASH, saying so, and leaves nothing allocated");
    });
}

} // namespace

void CheckBorgAssets() {
    for (auto [name, list] : {std::pair<const char*, std::vector<u16>*>{"AMANN_FIND_VALUES", &gFindValues},
                              {"AMANN_DUMP_DIALOGUE", &gDumpDialogues}, {"AMANN_LIST_MAP", &gListMaps}})   // K11e, K11h
        if (const char* ff = getenv(name))
            for (const char* p = ff; *p;) {
                list->push_back((u16)strtoul(p, (char**)&p, 0));
                while (*p == ',' || *p == ' ') p++;
            }
    if (const char* ft = getenv("AMANN_FIND_TEXT")) gFindText = ft;   // K11m
    if (const char* ff = getenv("AMANN_FIND_FLAGS"))   // K11d
        for (const char* p = ff; *p;) {
            gFindFlags.push_back((u16)strtoul(p, (char**)&p, 10));
            while (*p == ',' || *p == ' ') p++;
        }
    Guarded("Borg listing", [] { CheckListing(); });
    if (borgTotal != (u32)kFiles) return;
    Guarded("Borg unpack", [] { CheckUnpack(); });
    CheckPipeline();
    CheckEverything();
}
