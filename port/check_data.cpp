// The data check mode. Stage A3 adds a check here for each kind of data as it gets converted.

#include "check_data.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <vector>

#include "typedefs.h"
#include "engine/crash.h"
#include "engine/heapN64.h"
#include "engine/romcopy.h"
#include "port/crash_handler.h"
#include "port/game_heap.h"
#include "port/rom.h"
#include "port/rom_offsets.h"
#include "port/data_image.h"
#include "dialogue/cinematics.h"
#include "gameclasses/entity.h"
#include "ui/menuImages.h"
#include "world/borgMaps.h"

#define FILENAME "port/check_data.cpp"

namespace {

// ---- the report ----

FILE* gReport = nullptr;
int gPassed = 0;
int gFailed = 0;

void Line(const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (gReport) fprintf(gReport, "%s\n", buf);
}

void Section(const char* name) {
    Line("");
    Line("== %s ==", name);
    printf("%s...\n", name);
}

void Check(bool ok, const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    Line("  [%s] %s", ok ? "pass" : "FAIL", buf);
    if (ok) {
        gPassed++;
    } else {
        gFailed++;
        printf("  FAIL: %s\n", buf);
    }
}

// CRASH during a check becomes a failure of that check, not the end of the run.
void ThrowingCrashHandler(const char* pos, const char* cause) {
    GameCrash c{};
    snprintf(c.pos, sizeof c.pos, "%s", pos ? pos : "?");
    snprintf(c.cause, sizeof c.cause, "%s", cause ? cause : "?");
    throw c;
}

template <typename F> void Guarded(const char* what, F&& body) {
    try {
        body();
    } catch (const GameCrash& c) {
        Check(false, "%s: the game called CRASH (%s: %s)", what, c.pos, c.cause);
    }
}

// ---- D1: the ROM and RomCopy ----

void CheckRom() {
    Section("D1 ROM");
    Line("  file:        %s", Rom::Path().c_str());
    Line("  stored as:   .%s", Rom::ByteOrderName());
    Check(Rom::Size() == Rom::kExpectedSize, "size 0x%zX", Rom::Size());
    std::string sha = Rom::Sha1();
    Check(sha == Rom::kExpectedSha1, "SHA-1 %s (US Rev 1)", sha.c_str());
    std::string name = Rom::InternalName();
    Check(name == "AIDYN_CHRONICLES", "internal name \"%s\"", name.c_str());
}

void CheckRomCopy() {
    Section("D1 RomCopy");
    Guarded("RomCopy", [] {
        alignas(8) u8 buf[0x40];
        RomCopy::Copy(buf, (void*)(uintptr_t)0, sizeof buf, 1, FILENAME, __LINE__);
        Check(memcmp(buf, Rom::Data(), sizeof buf) == 0, "the ROM header, read through RomCopy::Copy");

        alignas(8) u8 listing[8];
        ROMCOPYS(listing, ROM_PTR(u8, borg_listings_OFFSET), sizeof listing, __LINE__);
        u32 count = (u32)listing[0] << 24 | (u32)listing[1] << 16 | (u32)listing[2] << 8 | listing[3];
        Check(count == 14585, "the Borg listing at ROM 0x%X says %u asset files", (u32)borg_listings_OFFSET, count);

        alignas(8) u8 viaCart[0x10], viaOffset[0x10];
        RomCopy::Copy(viaCart, (void*)(uintptr_t)(0xB0000000u + borg_files_OFFSET), sizeof viaCart, 1, FILENAME,
                      __LINE__);
        RomCopy::Copy(viaOffset, ROM_PTR(u8, borg_files_OFFSET), sizeof viaOffset, 0, FILENAME, __LINE__);
        Check(RomCopy::Cancel(0, 1) && memcmp(viaCart, viaOffset, sizeof viaCart) == 0,
              "a cartridge address (0xB0000000 + offset) reads the same as the offset; type 0 + Cancel work");
    });
    Guarded("RomCopy range check", [] {
        bool crashed = false;
        try {
            alignas(8) u8 buf[8];
            RomCopy::Copy(buf, (void*)(uintptr_t)(Rom::Size() - 4), sizeof buf, 1, FILENAME, __LINE__);
        } catch (const GameCrash&) {
            crashed = true;
        }
        Check(crashed, "a read past the end of the ROM stops with CRASH");
    });
}

// ---- D2: the game heap ----

void CheckHeap() {
    Section("D2 game heap");
    if (!Port_InitGameHeap()) {
        Check(false, "couldn't get %zu MB for the game heap", kGameHeapBytes >> 20);
        return;
    }
    Line("  arena:       %zu MB at %p", Port_GameHeapSize() >> 20, Port_GameHeapStart());
    u32 used0 = get_memUsed();
    u32 free0 = get_MemFree();
    u32 freeBlocks0 = get_obj_free();
    Line("  after HeapInit: used %u, free %u, free blocks %u", used0, free0, freeBlocks0);
    Check(freeBlocks0 == 1, "one free block after HeapInit");

    Guarded("heap stress", [&] {
        // 4,000 blocks from 1 byte to 64 KB (and a few of several MB), each filled with its own pattern, checked,
        // then freed in a shuffled order. At the end the heap must be back to one free block.
        struct Blk {
            u8* p;
            u32 n;
            u8 pat;
        };
        std::vector<Blk> blocks;
        u32 seed = 12345;
        auto rnd = [&seed] {
            seed = seed * 1103515245u + 12345u;
            return seed >> 8;
        };
        for (int i = 0; i < 4000; i++) {
            u32 n = (i % 500 == 499) ? (2u << 20) + rnd() % (4u << 20) : 1 + rnd() % ((i % 7 == 0) ? 65536 : 64);
            u8* p = (u8*)HALLOC(n, __LINE__);
            u8 pat = (u8)(i * 37 + 11);
            memset(p, pat, n);
            blocks.push_back({ p, n, pat });
        }
        bool aligned = true, intact = true;
        for (const Blk& b : blocks) {
            if ((uintptr_t)b.p & 7) aligned = false;
            for (u32 k = 0; k < b.n; k++)
                if (b.p[k] != b.pat) {
                    intact = false;
                    break;
                }
        }
        Check(aligned, "every allocation is 8-byte aligned");
        Check(intact, "no allocation overlaps another (patterns intact)");
        for (size_t i = blocks.size(); i > 1; i--) std::swap(blocks[i - 1], blocks[rnd() % i]);
        for (size_t i = 0; i < blocks.size(); i++) {
            HFREE(blocks[i].p, __LINE__);
            // free half, then check the rest are still intact (merging must not touch used blocks)
            if (i == blocks.size() / 2) {
                bool ok = true;
                for (size_t j = i + 1; j < blocks.size() && ok; j++)
                    for (u32 k = 0; k < blocks[j].n; k++)
                        if (blocks[j].p[k] != blocks[j].pat) {
                            ok = false;
                            break;
                        }
                Check(ok, "freeing half the blocks left the other half intact");
            }
        }
        Check(get_memUsed() == used0 && get_MemFree() == free0, "everything freed: used %u (was %u), free %u (was %u)",
              get_memUsed(), used0, get_MemFree(), free0);
        Check(get_obj_free() == 1, "back to one free block (%u)", get_obj_free());
    });
}

// ---- D4: the data block ----

// N64 address -> ROM offset, and big-endian reads of the ROM by N64 address.
u32 RomBe32At(u32 n64) {
    return Rom::Be32(n64 - kDataBlockStart + kDataBlockRom);
}
u16 RomBe16At(u32 n64) {
    return Rom::Be16(n64 - kDataBlockStart + kDataBlockRom);
}

void CheckDataBlock() {
    Section("D4 data block");
    std::string error;
    int fillers = Port_FillData(&error);
    Check(fillers == 28, "%d source files' tables filled at start-up (28 expected)%s%s", fillers,
          error.empty() ? "" : ": ", error.c_str());
    if (fillers < 0) return;

    // Numbers: each value equals the ROM's big-endian bytes (proves the byte order and the addresses).
    bool exp = true, rising = true;
    for (int i = 0; i < 43; i++) {
        if (EXP_TNL[i] != RomBe32At(0x800E2C44 + 4 * i)) exp = false;
        if (i > 0 && EXP_TNL[i] < EXP_TNL[i - 1] && EXP_TNL[i] != 0) rising = false;
    }
    Check(exp, "experience table (43 x u32) matches the ROM");
    Check(rising, "experience table rises level by level (%u, %u, %u, ... %u)", EXP_TNL[0], EXP_TNL[1], EXP_TNL[2],
          EXP_TNL[30]);

    bool maps = true;
    for (int i = 0; i < 173; i++) {
        u32 a = 0x800DB1D0 + 12 * i;
        const mapDataList& m = mapDataList_Overworld[i];
        if (m.mapShortA != RomBe16At(a) || m.MapShortB != RomBe16At(a + 2) || m.borg5 != RomBe16At(a + 4) || m.borg5_2 != RomBe16At(a + 6) ||
            m.borg9 != RomBe16At(a + 8) || m.terrian != RomBe16At(a + 10))
            maps = false;
    }
    Check(maps, "overworld map list (173 x 6 fields) matches the ROM; first cell: map %u-%u, model %u, collision %u",
          mapDataList_Overworld[0].mapShortA, mapDataList_Overworld[0].MapShortB, mapDataList_Overworld[0].borg5,
          mapDataList_Overworld[0].borg9);

    bool icons = true;
    for (u32 i = 0; i < 286; i++)
        if (ItemIcons[i].key != RomBe16At(0x800DEB40 + 4 * i) || ItemIcons[i].value != RomBe16At(0x800DEB42 + 4 * i))
            icons = false;
    Check(icons && ItemIconCount != 0, "item icon table (286 entries) matches the ROM; ItemIconCount = %u", ItemIconCount);

    bool font = memcmp(gCrashFont, Rom::Data() + (0x800D7B70 - kDataBlockStart + kDataBlockRom), 95 * 8) == 0;
    Check(font, "crash-screen font (95 x 8 bytes) copied as is");

    // Pointers: into slices converted as their real type.
    const CinematicPointers& c0 = gCinematicPointers[0];
    u32 pBorg6 = RomBe32At(0x800E07C0), pFlags = RomBe32At(0x800E07C4), pBorg12 = RomBe32At(0x800E07C8),
        pPlanes = RomBe32At(0x800E07CC);
    float plane0 = 0;
    bool cine = c0.borg6 && c0.flags && c0.borg12 && c0.planes && pBorg6 && pFlags && pBorg12 && pPlanes;
    if (cine) {
        u32 bits = RomBe32At(pPlanes);
        memcpy(&plane0, &bits, 4);
        cine = c0.borg6[0] == RomBe32At(pBorg6) && c0.flags[0] == RomBe16At(pFlags) &&
               c0.flags[1] == RomBe16At(pFlags + 2) && c0.borg12[0] == RomBe32At(pBorg12) && c0.planes[0][0] == plane0;
    }
    Check(cine,
          "opening cinematic: its file list, flags (u16), music list and planes (float pairs) each read as their own "
          "type (first animation file %u, flags %u %u)", cine ? c0.borg6[0] : 0, cine ? c0.flags[0] : 0,
          cine ? c0.flags[1] : 0);
    u32 pFade = RomBe32At(0x800E09D8);
    bool fades = sCFadePs[0] && pFade && sCFadePs[0]->index == Rom::Data()[pFade - kDataBlockStart + kDataBlockRom] &&
                 sCFadePs[0]->runtime == RomBe16At(pFade + 2) && sCFadePs[0]->fadeTime == RomBe16At(pFade + 4);
    Check(fades, "cinematic fades: the first fade record reads as a CinematicFade");
}

// ---- D3: CRASH ----

void CheckCrash() {
    Section("D3 CRASH");
    bool caught = false;
    try {
        CRASH("check_data.cpp", "a deliberate test crash");
    } catch (const GameCrash& c) {
        caught = strcmp(c.cause, "a deliberate test crash") == 0;
    }
    Check(caught, "CRASH stops the code that called it and reports its message");
}

} // namespace

int RunCheckData(const std::string& romPath, const std::string& exeDir) {
    namespace fs = std::filesystem;
    fs::path logDir = fs::path(exeDir) / "logs";
    std::error_code ec;
    fs::create_directories(logDir, ec);
    fs::path reportPath = logDir / "check-data.txt";
    gReport = fopen(reportPath.string().c_str(), "w");
    Port_SetCrashHandler(ThrowingCrashHandler);

    Line("Gwernia Reborn data check");
    auto start = std::chrono::steady_clock::now();

    std::string error;
    if (!Rom::Load(romPath, exeDir, &error)) {
        Section("D1 ROM");
        Check(false, "%s", error.c_str());
    } else {
        CheckRom();
        CheckRomCopy();
        CheckHeap();
        CheckCrash();
        CheckDataBlock();
    }

    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    Line("");
    Line("%d passed, %d failed (%.1f s)", gPassed, gFailed, secs);
    if (gReport) fclose(gReport);
    printf("\n%d passed, %d failed. Report: %s\n", gPassed, gFailed, reportPath.string().c_str());
    Port_SetCrashHandler(nullptr);
    return gFailed == 0 ? 0 : 1;
}
