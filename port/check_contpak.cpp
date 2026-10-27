// The check mode's Controller Pak section (stage A4 M6): the pak file (src/port/contpak.cpp) through libultra's
// calls and the game's own Controller:: save functions, its layout on disk, and what happens to damaged, foreign
// and four-pak files. Uses pak files in a scratch folder only.

#include "check_contpak.h"
#include "check_report.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>
#include "typedefs.h"
#include "engine/Controller.h"
#include "port/contpak.h"
#include "port/os_extra.h"
#include "port/save_order.h"
#include "lib/CRC.h"
#include "save/savefiles.h"
#include "save/QuestData.h"
#include "world/voxelChart.h"

using namespace CheckReport;

extern ContManageStruct gContManager;   // Controller.cpp

namespace {

namespace fs = std::filesystem;
constexpr u32 kSave = 7168;   // sizeof(SaveDatStruct): 28 pages

std::vector<u8> ReadFile(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::vector<u8>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}
void WriteFile(const fs::path& p, const std::vector<u8>& b) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out.write((const char*)b.data(), (std::streamsize)b.size());
}
u16 Be16(const u8* p) { return (u16)((p[0] << 8) | p[1]); }

bool IdValid(const u8* id) {
    u16 s = 0, inv = 0;
    for (int i = 0; i < 14; i++) {
        s += Be16(id + 2 * i);
        inv += (u16)~Be16(id + 2 * i);
    }
    return Be16(id + 0x1C) == s && Be16(id + 0x1E) == inv;
}
bool TableValid(const u8* t) {
    u32 s = 0;
    for (int i = 10; i < 256; i++) s += t[i];
    return t[1] == (u8)s;
}

u8 FreePages() {
    u8 pages = 0;
    Controller::GetPakFreeBlocks8(&pages, 0);
    return pages;
}
u8 NewSave(const char* ext, u16 bytes, u8* fileNo) {
    return Controller::NewPakSave(fileNo, "CHRONICLES", (char*)ext, THQCompCode, AidynGameCode, bytes, 0);
}

} // namespace

// ---- A4 M7: the save's byte order ----

void CheckSaveOrder() {
    Section("A4 M7 save byte order");
    CRCTable::Init();   // (the pak menus build it when they open, and free it when they close)
    static SaveDatStruct save, copy;
    u8* raw = (u8*)&save;
    for (u32 i = 0; i < sizeof(save); i++) raw[i] = (u8)(i * 31 + 7);
    copy = save;
    Port_SaveSwapOrder(&copy);
    Port_SaveSwapOrder(&copy);
    Check(memcmp(&copy, &save, sizeof(save)) == 0, "swapping twice gives the save back");

    memset(&save, 0, sizeof(save));
    save.headerDat.time = 0x01020304;
    save.headerDat.party[1] = 0x0A0B;
    memcpy(save.headerDat.name, "ALARON", 7);
    save.mapDat.playerVec3.x = 1.0f;
    save.mapDat.mapDatB = -1;
    VoxelChartEntry e = {};
    e.id = 0x1234;
    e.savedInt = 0x89ABCDEF;
    memcpy(save.voxelChart + 1 + VCHARTCOUNT + 2 * sizeof(e), &e, sizeof(e));
    save.flags[3] = 0x55;
    copy = save;
    Port_SaveSwapOrder(&copy);
    const u8* n = (const u8*)&copy;
    const u8* v = copy.voxelChart + 1 + VCHARTCOUNT + 2 * sizeof(e);
    Check(n[0] == 1 && n[3] == 4 && n[6] == 0x0A && n[7] == 0x0B && memcmp(n + 12, "ALARON", 7) == 0,
          "header in N64 order: play time and item IDs big-endian, the name as it is");
    Check(n[0x40] == 0x3F && n[0x41] == 0x80 && n[0x40 + 0x26] == 0xFF && n[0x40 + 0x27] == 0xFF,
          "map position in N64 order (1.0f is 3F 80 00 00)");
    Check(v[0] == 0x12 && v[1] == 0x34 && v[8] == 0x89 && v[11] == 0xEF, "voxel chart entries in N64 order");
    Check(copy.flags[3] == 0x55, "bytes (event flags, minimap, bit stream, screenshot) are left as they are");

    // the checksum: over the N64 form, stored big-endian there
    Port_SaveSetChecksum(&save);
    copy = save;
    Port_SaveSwapOrder(&copy);
    static SaveDatStruct check;
    check = copy;
    Check(Port_SaveVerifyChecksum(&save) && CRC::VerifyChecksum(&check, sizeof(check)),
          "the checksum verifies, in memory and in the N64 form (the file)");
    save.gameState[100] ^= 1;
    Check(!Port_SaveVerifyChecksum(&save), "one changed bit fails it");
    // the CRC reads the bytes in memory order (as the N64's word loads did): a byte-at-a-time version agrees
    u32 ref = 0;
    for (u32 i = 0; i < sizeof(copy); i++) ref = (ref << 8 | n[i]) ^ gCRCTableP[ref >> 24];
    Check(CRC::CalculateCheckSum32(&copy, sizeof(copy)) == ref, "the CRC is the bytes' CRC (byte order the N64's)");
    CRCTable::Free();
}

void CheckContPak(const std::string& dir) {
    CheckSaveOrder();
    Section("A4 M6 Controller Pak");
    fs::path base = fs::path(dir) / "check-pak";
    std::error_code ec;
    fs::remove_all(base, ec);
    fs::create_directories(base, ec);
    fs::path pak = base / "controller-pak-1.mpk";

    // the game's queues, as Controller::InitBuffer makes them (it needs the window)
    ContManageStruct saved = gContManager;
    static controllerBuffer buffers[1];
    memset(buffers, 0, sizeof(buffers));
    static OSMesg siMesg, lockMesg;
    osCreateMesgQueue(&gContManager.SIMesgQ, &siMesg, 1);
    osCreateMesgQueue(&gContManager.contMesgQ, &lockMesg, 1);
    gContManager.BufferPointer = buffers;
    gContManager.ports = 1;
    OSPfs* pfs = &buffers[0].pfs;

    Guarded("Controller Pak", [&] {
        // ---- a new pak ----
        std::string why;
        Check(Port_ContPakOpen(pak.string(), &why) && Port_ContPakPresent() && !fs::exists(pak),
              "no file yet: a new, empty pak (the file is made on the first write)");
        u8 pattern = 0;
        osPfsIsPlug(nullptr, &pattern);
        OSContStatus st[MAXCONTROLLERS];
        osContGetQuery(st);
        Check(pattern == 1 && st[0].status == CONT_CARD_ON, "the pak is plugged into port 1 (osPfsIsPlug, osContGetQuery)");
        Check(Controller::GetPFSERR(0) == 0 && (pfs->status & PFS_INITIALIZED) && pfs->inodeStartPage == 5 &&
                  pfs->dir_size == 16,
              "Controller::GetPFSERR: a working pak (osPfsInitPak)");
        Check(FreePages() == 123 && Port_ContPakWrites() == 0, "123 free pages; nothing written yet (%u)", FreePages());

        // ---- a save, through the game's own functions ----
        u8 file = 0xFF;
        u8 made1 = NewSave("A", kSave, &file);
        Check(made1 == 0 && file == 0, "Controller::NewPakSave: note %u made", file);
        Check(fs::exists(pak) && fs::file_size(pak) == 32768 && FreePages() == 95,
              "the file is made (32 KB); 28 pages used, 95 free (%u)", FreePages());
        std::vector<u8> out(kSave), in(kSave);
        for (u32 i = 0; i < kSave; i++) out[i] = (u8)(i * 7 + i / 256);
        Check(Controller::WritePakSave(out.data(), file, 0, kSave, 0) == 0 &&
                  Controller::ReadPakSave(in.data(), file, 0, kSave, 0) == 0 && in == out,
              "Controller::WritePakSave / ReadPakSave: 7168 bytes round-trip");
        fileState_aidyn info;
        u8 stateErr = Controller::GetPakSaveState(&info, file, 0);
        Check(stateErr == 0 && info.filesize == kSave &&
                  info.comp_code == THQCompCode && info.game_code == AidynGameCode &&
                  strncmp(info.game_name, "CHRONICLES", 10) == 0 && info.ext_name[0] == 'A',
              "Controller::GetPakSaveState: \"%.10s\" %s, %u bytes (the rest of the name is the game's blank, 0x8A)",
              info.game_name, info.ext_name, info.filesize);
        u8 found = 0xFF;
        Check(Controller::GetPakSave(&found, (char*)"CHRONICLES", (char*)"A", THQCompCode, AidynGameCode, 0) == 0 &&
                  found == file,
              "Controller::GetPakSave finds it");
        u8 again;
        Check(NewSave("A", kSave, &again) == PFS_ERR_EXIST, "a second note with the same name: PFS_ERR_EXIST");
        Check(Controller::GetPakSaveState(&info, 5, 0) == PFS_ERR_INVALID, "an empty note: PFS_ERR_INVALID (a free slot)");
        Check(osPfsReadWriteFile(pfs, file, PFS_READ, 16, 32, in.data()) == PFS_ERR_INVALID &&
                  osPfsReadWriteFile(pfs, file, PFS_READ, kSave - 32, 64, in.data()) == PFS_ERR_INVALID,
              "reads must be whole 32-byte blocks inside the note");

        // ---- the file on disk ----
        std::vector<u8> disk = ReadFile(pak);
        const u8* img = disk.data();
        bool ids = true;
        for (u32 at : {0x20u, 0x60u, 0x80u, 0xC0u}) ids &= IdValid(img + at) && memcmp(img + at, img + 0x20, 32) == 0;
        Check(ids && img[0x3A] == 1, "on disk: four good ID copies, one bank");
        Check(TableValid(img + 256) && memcmp(img + 256, img + 512, 256) == 0, "on disk: page table checksum good, backup equal");
        const u8* note = img + 3 * 256;
        int chain = 0;
        for (u16 p = Be16(note + 6); p != PFS_EOF && chain < 200; p = Be16(img + 256 + 2 * p)) chain++;
        Check(Be16(note + 4) == THQCompCode && Be16(note + 6) == 5 && chain == 28 &&
                  memcmp(img + 5 * 256, out.data(), 256) == 0,
              "on disk: note 1 is THQ's, pages 5 onwards, 28 long, holding the data (%d pages)", chain);

        // ---- read back after reopening ----
        Check(Port_ContPakOpen(pak.string(), &why) && Controller::GetPFSERR(0) == 0 &&
                  Controller::ReadPakSave(in.data(), file, 0, kSave, 0) == 0 && in == out,
              "reopened from the file: the same save");

        // ---- full ----
        u8 f2, f3, f4, f5;
        Check(NewSave("B", kSave, &f2) == 0 && NewSave("C", kSave, &f3) == 0 && NewSave("D", kSave, &f4) == 0 &&
                  FreePages() == 11 && NewSave("E", kSave, &f5) == PFS_DATA_FULL,
              "four saves leave 11 pages; a fifth: PFS_DATA_FULL");
        Check(Controller::ErasePakSave(f2, 0) == 0 && Controller::ErasePakSave(f3, 0) == 0 &&
                  Controller::ErasePakSave(f4, 0) == 0 && FreePages() == 95,
              "Controller::ErasePakSave frees their pages (95 free)");
        int made = 1;
        char ext[2] = "F";
        for (; made < 16; made++, ext[0]++) {
            u8 n;
            if (NewSave(ext, 256, &n)) break;
        }
        u8 n17;
        Check(made == 16 && NewSave("Z", 256, &n17) == PFS_DIR_FULL, "16 notes fill the directory; a 17th: PFS_DIR_FULL");
        for (int i = 1; i < 16; i++) Controller::ErasePakSave(i, 0);
        Check(FreePages() == 95, "erased again (95 free)");

        // ---- damage ----
        u8* live = Port_ContPakImageForCheck();
        live[0x25] ^= 0xFF;
        Check(Controller::GetPFSERR(0) == 0 && IdValid(live + 0x20), "a damaged ID block is restored from a copy");
        for (u32 at : {0x20u, 0x60u, 0x80u, 0xC0u}) live[at + 5] ^= 0xFF;
        u8 err = Controller::InitPak(0);
        Check(err == PFS_ERR_ID_FATAL && (pfs->status & PFS_ID_BROKEN), "all four damaged: PFS_ERR_ID_FATAL (%u)", err);
        Check(Controller::RepairPak(0) == 0 && Controller::GetPFSERR(0) == 0 &&
                  Controller::ReadPakSave(in.data(), file, 0, kSave, 0) == 0 && in == out,
              "Controller::RepairPak makes a new ID; the save is still there");
        live[256 + 40] ^= 1;
        Check(Controller::GetPFSERR(0) == 0 && TableValid(live + 256) && live[256 + 40] == live[512 + 40],
              "a damaged page table is restored from its backup");
        live[256 + 40] ^= 1;
        live[512 + 40] ^= 1;
        Check(Controller::InitPak(0) == PFS_ERR_INCONSISTENT, "both damaged: PFS_ERR_INCONSISTENT");
        live[256 + 40] ^= 1;
        live[512 + 40] ^= 1;

        // ---- other files ----
        fs::path four = base / "four-paks.mpk";
        std::vector<u8> big(4 * 32768, 0x5A);
        memcpy(big.data(), disk.data(), 32768);
        WriteFile(four, big);
        u8 g;
        Check(Port_ContPakOpen(four.string(), &why) && Controller::GetPFSERR(0) == 0 && NewSave("B", 512, &g) == 0,
              "a 128 KB file (four paks): port 1's is the first, and works");
        std::vector<u8> after = ReadFile(four);
        bool othersKept = after.size() == big.size();
        for (size_t i = 32768; i < after.size() && othersKept; i++) othersKept = after[i] == 0x5A;
        Check(othersKept, "writing it keeps the other three paks byte for byte");

        fs::path odd = base / "odd-size.mpk";
        std::vector<u8> junk(1000, 0x11);
        WriteFile(odd, junk);
        bool refused = !Port_ContPakOpen(odd.string(), &why) && !Port_ContPakPresent() && Controller::InitPak(0) == PFS_ERR_NOPACK;
        Check(refused && ReadFile(odd) == junk, "a file of another size: no pak, and the file is left as it is");

        fs::path zero = base / "zeros.mpk";
        WriteFile(zero, std::vector<u8>(32768, 0));
        Check(Port_ContPakOpen(zero.string(), &why) && Controller::GetPFSERR(0) == 0 && FreePages() == 123 &&
                  ReadFile(zero) == std::vector<u8>(32768, 0),
              "an all-zero file is a new pak (formatted in memory; the file unchanged until a write)");

        // ---- K3 (B02): the backup and the recovery ----
        fs::path bk = base / "backup.mpk";
        fs::path bkBak = base / "backup.mpk.bak";
        fs::path bkBad = base / "backup.mpk.bad";
        u8 b1, b2;
        bool opened = Port_ContPakOpen(bk.string(), &why) && Controller::GetPFSERR(0) == 0 && NewSave("A", kSave, &b1) == 0;
        std::vector<u8> first = ReadFile(bk);
        bool second = NewSave("B", kSave, &b2) == 0;
        std::vector<u8> firstAgain = ReadFile(bkBak);
        std::vector<u8> latest = ReadFile(bk);
        Check(opened && second && fs::exists(bkBak) && firstAgain == first && latest != first,
              "every write keeps the previous pak as <pak>.bak (the one-note pak, after the second note)");
        // the pak on disk truncated (an interrupted copy, a disk fault): the backup is used, the bad file kept
        WriteFile(bk, std::vector<u8>(first.begin(), first.begin() + 10000));
        fileState_aidyn noteState;
        bool recovered = Port_ContPakOpen(bk.string(), &why) && Controller::GetPFSERR(0) == 0 && ReadFile(bk) == first &&
                         fs::exists(bkBad) && fs::file_size(bkBad) == 10000 && Controller::GetPakSaveState(&noteState, 0, 0) == 0 &&
                         FreePages() == 95;
        Check(recovered, "a truncated pak with a good backup: the backup is used, the bad file kept as <pak>.bad, note A intact");
        // the pak damaged in a way the game's own repair can't mend (both page tables) with a good backup: the same
        std::vector<u8> damaged = latest;
        damaged[256 + 40] ^= 1;
        damaged[512 + 40] ^= 1;
        WriteFile(bk, damaged);
        WriteFile(bkBak, latest);
        bool recovered2 = Port_ContPakOpen(bk.string(), &why) && Controller::GetPFSERR(0) == 0 && ReadFile(bk) == latest &&
                          Controller::GetPakSaveState(&noteState, 1, 0) == 0;
        Check(recovered2, "both page tables damaged, a good backup: the backup is used (note B intact)");
        // no backup: the file is left for the game's repair, as before
        fs::remove(bkBak, ec);
        WriteFile(bk, damaged);
        bool asBefore = Port_ContPakOpen(bk.string(), &why) && Controller::InitPak(0) == PFS_ERR_INCONSISTENT && ReadFile(bk) == damaged;
        Check(asBefore, "the same with no backup: left as it is, PFS_ERR_INCONSISTENT for the game's repair box");
    });

    Port_ContPakClose();
    gContManager = saved;
    fs::remove_all(base, ec);
}
