// The data check's Borg sections (see check_borg.h).

#include "check_borg.h"
#include "check_report.h"

#include <cmath>
#include <cstddef>
#include <cstring>
#include <vector>

#include "typedefs.h"
#include "borg/borgHead.h"
#include "borg/n64Borg.h"
#include "borg/borg3.h"
#include "borg/borg4.h"
#include "borg/borg5.h"
#include "borg/borg7.h"
#include "borg/borg8.h"
#include "borg/borg9.h"
#include "engine/crash.h"
#include "engine/heapN64.h"
#include "lib/decompress.h"
#include "port/borg_convert.h"
#include "port/borg/converters.h"
#include "port/rom.h"
#include "port/rom_offsets.h"
#include "port/rom_records.h"
#include "ui/font.h"

#define FILENAME "port/check_borg.cpp"

using namespace CheckReport;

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
};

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

const TypeSweep kSweeps[] = {
    { 4, (FreeFn)Borg4_free, LightSane },
    { 8, (FreeFn)borg8_free, PictureSane },
};

// Load and free every file of one type through the game's getBorgItem: shared twice (the second load shares the
// first), then once as a private copy; each copy's data checked. At the end the heap and the type's counters must
// be back where they started.
void Sweep(const TypeSweep& s) {
    const char* name = kTypeNames[s.type];
    Guarded(name, [&] {
        u32 used0 = get_memUsed(), mem0 = borg_mem[s.type], count0 = borg_count[s.type];
        u32 files = 0, sane = 0, shared = 0, privateOk = 0;
        s32 firstBad = -1;
        char why[160] = "";
        for (s32 i = 0; i < kFiles; i++) {
            if (get_borg_listing_type(i) != s.type) continue;
            files++;
            std::vector<u8> n64 = UnpackN64(i);
            clearBorgFlag();
            borgHeader* a = getBorgItem(i);
            borgHeader* b = getBorgItem(i);
            bool share = get_borg_index_count(i) == 2 && a && b && a->index == i && b->index == i;
            if (share) shared++;
            char w[160] = "";
            bool ok = s.sane(a, n64, w, sizeof w);
            s.free(b);
            s.free(a);
            share = share && get_borg_index_count(i) == 0 && getLoadedBorg(i) == nullptr;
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
        Check(shared == files, "%s: a second load shares the first, and two frees release it (%u of %u)", name, shared,
              files);
        Check(privateOk == files, "%s: a private copy (setBorgFlag) loads and frees on its own (%u of %u)", name,
              privateOk, files);
        Check(get_memUsed() == used0 && borg_mem[s.type] == mem0 && borg_count[s.type] == count0,
              "%s: no leaks: heap used %u (was %u), the type's memory and count back to %u and %u", name, get_memUsed(),
              used0, mem0, count0);
    });
}

// The game's own use of pictures on the CPU: Font::SetupBorg8 measures each character of a font sheet from its
// pixels. Each face of font_face (the D4 table, ended by a zero entry, as App.cpp reads it) loaded as the game
// does (loadBorg8), then measured.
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
            std::vector<u16> sizes(rows * cols);
            FontStruct font{};
            bool measured = Font::SetupBorg8(&font, b8, sizes.data(), rows, cols);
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
    CheckFontFaces();
    CheckRejection();
}

} // namespace

void CheckBorgAssets() {
    Guarded("Borg listing", [] { CheckListing(); });
    if (borgTotal != (u32)kFiles) return;
    Guarded("Borg unpack", [] { CheckUnpack(); });
    CheckPipeline();
}
