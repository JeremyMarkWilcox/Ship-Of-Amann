// The check mode's Controller Pak section (stage A4 M6): the pak file (src/port/contpak.cpp) through libultra's
// calls and the game's own Controller:: save functions, its layout on disk, and what happens to damaged, foreign
// and four-pak files. Uses pak files in a scratch folder only.

#include "check_contpak.h"
#include "check_report.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>
#include "typedefs.h"
#include "engine/Controller.h"
#include "port/contpak.h"
#include "port/os_extra.h"
#include "port/save_order.h"
#include "port/save_picture.h"   // U107 (S5-E2)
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

int FreePages() { return Port_ContPakFreePages(); }   // N10: the real count (the game's byte counter stops at 255)
u8 FreePages8() {
    u8 pages = 0;
    Controller::GetPakFreeBlocks8(&pages, 0);
    return pages;
}
// N10: turn a four-bank image's first bank into a one-bank pak (the ID's bank count, resealed), as before N10.
std::vector<u8> OneBankOf(const std::vector<u8>& img) {
    std::vector<u8> one(img.begin(), img.begin() + 32768);
    for (u32 at : {0x20u, 0x60u, 0x80u, 0xC0u}) {
        u8* id = one.data() + at;
        id[0x1A] = 1;
        u16 sum = 0, inv = 0;
        for (int i = 0; i < 14; i++) { sum += Be16(id + 2 * i); inv += (u16)~Be16(id + 2 * i); }
        id[0x1C] = sum >> 8; id[0x1D] = (u8)sum; id[0x1E] = inv >> 8; id[0x1F] = (u8)inv;
    }
    return one;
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
        Check(FreePages() == 492 && FreePages8() == 255 && Port_ContPakWrites() == 0, "492 free pages (four banks; the game's byte says 255); nothing written yet (%d)", FreePages());

        // ---- a save, through the game's own functions ----
        u8 file = 0xFF;
        u8 made1 = NewSave("A", kSave, &file);
        Check(made1 == 0 && file == 0, "Controller::NewPakSave: note %u made", file);
        Check(fs::exists(pak) && fs::file_size(pak) == 131072 && FreePages() == 464,
              "the file is made (128 KB, four banks); 28 pages used, 464 free (%d)", FreePages());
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
        Check(ids && img[0x3A] == 4, "on disk: four good ID copies, four banks");
        bool tables = true;
        for (int b = 0; b < 4; b++) tables &= TableValid(img + (b * 128 + 1) * 256) && memcmp(img + (b * 128 + 1) * 256, img + (b * 128 + 2) * 256, 256) == 0;
        Check(tables, "on disk: every bank's page table checksum good, backup equal");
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

        // ---- full (N10: 16 saves) ----
        u8 f2, f3, f4, f5;
        Check(NewSave("B", kSave, &f2) == 0 && NewSave("C", kSave, &f3) == 0 && NewSave("D", kSave, &f4) == 0 &&
                  FreePages() == 380 && NewSave("E", kSave, &f5) == 0 && f5 == 4,
              "four saves leave 380 pages; a fifth is note 5 (the N64's pak was full at four)");
        int made = 5;
        char ext[2] = "F";
        for (; made < 16; made++, ext[0]++) {
            u8 n;
            if (NewSave(ext, kSave, &n)) break;
        }
        u8 n17;
        Check(made == 16 && FreePages() == 44 && NewSave("Z", kSave, &n17) == PFS_DIR_FULL,
              "sixteen full saves fit (44 pages left); a 17th: PFS_DIR_FULL");
        std::vector<u8> sixteenth(kSave);
        Check(Controller::WritePakSave(out.data(), 15, 0, kSave, 0) == 0 &&
                  Controller::ReadPakSave(sixteenth.data(), 15, 0, kSave, 0) == 0 && sixteenth == out,
              "the sixteenth save (its pages in banks 3 and 4) round-trips");
        for (int i = 1; i < 16; i++) Controller::ErasePakSave(i, 0);
        Check(FreePages() == 464, "Controller::ErasePakSave frees their pages (464 free)");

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
        live[(2 * 128 + 1) * 256 + 40] ^= 1;   // N10: bank 3's table
        Check(Controller::GetPFSERR(0) == 0 && TableValid(live + (2 * 128 + 1) * 256) &&
                  live[(2 * 128 + 1) * 256 + 40] == live[(2 * 128 + 2) * 256 + 40],
              "another bank's damaged page table is restored from its own backup");
        live[256 + 40] ^= 1;
        live[512 + 40] ^= 1;
        Check(Controller::InitPak(0) == PFS_ERR_INCONSISTENT, "both damaged: PFS_ERR_INCONSISTENT");
        live[256 + 40] ^= 1;
        live[512 + 40] ^= 1;

        // ---- other files ----
        // N10: a one-bank pak (the port's own before N10, an emulator's): grown to four banks when opened
        fs::path one = base / "one-bank.mpk";
        std::vector<u8> oneBank = OneBankOf(disk);
        WriteFile(one, oneBank);
        fileState_aidyn grownState;
        bool grown = Port_ContPakOpen(one.string(), &why) && Controller::GetPFSERR(0) == 0 && fs::file_size(one) == 131072 &&
                     ReadFile(one.string() + ".bak") == oneBank && FreePages() == 464 && Controller::GetPakSaveState(&grownState, 0, 0) == 0 &&
                     Controller::ReadPakSave(in.data(), 0, 0, kSave, 0) == 0 && in == out;
        Check(grown, "a 32 KB one-bank pak is grown to four banks on opening (128 KB on disk, the 32 KB kept as .bak, note A intact, 464 free)");
        fs::path four = base / "four-paks.mpk";
        std::vector<u8> big(4 * 32768, 0x5A);
        memcpy(big.data(), oneBank.data(), 32768);
        WriteFile(four, big);
        u8 g;
        Check(Port_ContPakOpen(four.string(), &why) && Controller::GetPFSERR(0) == 0 && fs::file_size(four) == 131072 &&
                  ReadFile(four.string() + ".bak") == big && NewSave("B", 512, &g) == 0,
              "an emulator's 128 KB four-pak file: its first pak is grown to four banks (the file kept as .bak), and works");

        fs::path odd = base / "odd-size.mpk";
        std::vector<u8> junk(1000, 0x11);
        WriteFile(odd, junk);
        bool refused = !Port_ContPakOpen(odd.string(), &why) && !Port_ContPakPresent() && Controller::InitPak(0) == PFS_ERR_NOPACK;
        Check(refused && ReadFile(odd) == junk, "a file of another size: no pak, and the file is left as it is");

        fs::path zero = base / "zeros.mpk";
        WriteFile(zero, std::vector<u8>(32768, 0));
        Check(Port_ContPakOpen(zero.string(), &why) && Controller::GetPFSERR(0) == 0 && FreePages() == 492 &&
                  ReadFile(zero) == std::vector<u8>(32768, 0),
              "an all-zero file is a new pak (formatted in memory, four banks; the file unchanged until a write)");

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
                         FreePages() == 464;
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
        // the pak gone, empty or all zeros (a save cut short: the game ended between its two renames, the power gone before the
        // file was on the disk) with a good backup: the backup is used, and the next write doesn't put an empty pak over it
        bool cutShort = true;
        for (int how = 0; how < 3; how++) {
            WriteFile(bkBak, latest);
            if (how == 0) fs::remove(bk, ec);
            else WriteFile(bk, std::vector<u8>(how == 1 ? 0 : latest.size(), 0));
            cutShort &= Port_ContPakOpen(bk.string(), &why) && Controller::GetPFSERR(0) == 0 && ReadFile(bk) == latest &&
                        Controller::GetPakSaveState(&noteState, 1, 0) == 0 && Controller::ErasePakSave(0, 0) == 0 && ReadFile(bkBak) == latest;
        }
        Check(cutShort, "the pak missing, empty or all zeros, a good backup: the backup is used (note B intact, the backup still whole after the next write)");
        fs::remove(bkBak, ec);
        WriteFile(bk, {});
        Check(Port_ContPakOpen(bk.string(), &why) && Controller::GetPFSERR(0) == 0 && FreePages() == 492 && NewSave("A", kSave, &b1) == 0 &&
                  fs::file_size(bk) == 131072,
              "an empty file with no backup is a new pak, and can be saved to");
        // a bank of zeros (a part of the file that never reached the disk): its page table's checksum is right (0), but an entry
        // of 0 is nothing. Sixteen saves, their last ones in banks 3 and 4; those two banks zeros
        std::vector<u8> full;
        {
            bool made16 = true;
            u8 at = 0;
            const char* letters = "BCDEFGHIJKLMNOP";
            for (int i = 0; i < 15; i++) {
                char ext[2] = { letters[i], 0 };
                made16 &= NewSave(ext, kSave, &at) == 0;
            }
            full = ReadFile(bk);
            Check(made16 && FreePages() == 44 && full.size() == 131072, "sixteen saves for the next checks");
            full.resize(131072);
        }
        std::vector<u8> holed = full;
        std::fill(holed.begin() + 2 * 32768, holed.end(), (u8)0);
        WriteFile(bk, holed);
        WriteFile(bkBak, full);
        Check(Port_ContPakOpen(bk.string(), &why) && Controller::GetPFSERR(0) == 0 && ReadFile(bk) == full &&
                  Controller::GetPakSaveState(&noteState, 15, 0) == 0 && FreePages() == 44,
              "banks 3 and 4 all zeros, a good backup: the backup is used (the sixteenth save intact)");
        fs::remove(bkBak, ec);
        WriteFile(bk, holed);
        bool offered = Port_ContPakOpen(bk.string(), &why) && Controller::InitPak(0) == PFS_ERR_INCONSISTENT;
        bool mended = Controller::RepairPak(0) == 0 && Controller::GetPFSERR(0) == 0;
        int whole = 0;
        for (u8 i = 0; i < 16; i++) whole += Controller::GetPakSaveState(&noteState, i, 0) == 0;
        int freeNow = FreePages();
        bool roomAgain = NewSave("Z", kSave, &b1) == 0;
        Check(offered && mended && whole == 8 && freeNow == 492 - 8 * 28 && roomAgain,
              "the same with no backup: the game's repair is offered, keeps the 8 whole saves, frees the rest (%d whole, %d free) and new saves fit",
              whole, freeNow);
        // several changes as one write (the autosave's), and a write that fails (its folder gone): the pak in memory is as the file
        fs::path held = base / "held" / "pak.mpk";
        bool one1 = Port_ContPakOpen(held.string(), &why) && Controller::GetPFSERR(0) == 0 && NewSave("A", kSave, &b1) == 0;
        std::vector<u8> before = ReadFile(held);
        Port_ContPakHold(true);
        bool inside = Controller::ErasePakSave(b1, 0) == 0 && NewSave("B", kSave, &b2) == 0 && ReadFile(held) == before;
        bool ended = Port_ContPakHold(false) && ReadFile(held) != before && ReadFile(held.string() + ".bak") == before;
        Check(one1 && inside && ended, "a held pak: an erase and a new save reach the file as one write");
        std::vector<u8> good = ReadFile(held);
        fs::remove_all(base / "held", ec);
        WriteFile(base / "held", {});   // (a file where its folder was: nothing can be written)
        bool failed = NewSave("C", kSave, &b1) != 0;
        bool same = Port_ContPakImage() && good.size() == 131072 && memcmp(Port_ContPakImage(), good.data(), good.size()) == 0;
        fs::remove(base / "held", ec);
        Check(failed && same, "a write that fails: an error, and no save that isn't on the disk is listed");

        // the sweep of December 22: a four-bank pak cut to its first 32 KB (a copy that stopped), no backup: the image always has
        // the four banks' room (the calls read all four: they read past its end), and the note that is whole stays
        fs::path cut = base / "cut-pak.mpk";
        WriteFile(cut, std::vector<u8>(first.begin(), first.begin() + 32768));
        u8 inCut = 0xFF;
        bool cutPak = Port_ContPakOpen(cut.string(), &why) && Controller::GetPFSERR(0) == 0 && Controller::GetPakSaveState(&noteState, 0, 0) == 0 &&
                      FreePages() == 464 && NewSave("B", kSave, &inCut) == 0;
        Check(cutPak, "a four-bank pak cut to its first 32 KB: note A is still there, 464 pages free, and a second save fits");

        // the sweep of December 23: an all-zero pak (a new pak in memory) whose first write fails: the pak goes back to the new
        // pak, not to the file's zeros, which no save fits in (no save could be made for the rest of the session)
        fs::path zf = base / "zerofail" / "pak.mpk";
        fs::create_directories(zf.parent_path(), ec);
        WriteFile(zf, std::vector<u8>(131072, 0));
        u8 z1 = 0xFF;
        bool zOpen = Port_ContPakOpen(zf.string(), &why) && Controller::GetPFSERR(0) == 0 && FreePages() == 492;
        fs::create_directories(zf.string() + ".tmp", ec);   // (a folder where the write's temporary file goes: the write fails)
        bool zFailed = NewSave("A", kSave, &z1) != 0;
        fs::remove(zf.string() + ".tmp", ec);
        bool zAgain = Controller::GetPFSERR(0) == 0 && NewSave("A", kSave, &z1) == 0 && FreePages() == 464 && fs::file_size(zf) == 131072;
        Check(zOpen && zFailed && zAgain, "an all-zero pak whose first write fails: the next save fits (the pak in memory is the new pak, not the file's zeros)");

        // the file changed by another program that still holds it when the game reads it again (a sync or backup program putting
        // an older copy back): the pak in memory stays (it was gone until the game was started again: no autosave, no Controller
        // Pak on the save pages), and the next look reads the file
        fs::path rf = base / "refresh" / "pak.mpk";
        u8 r1 = 0xFF, r2 = 0xFF;
        bool rOpen = Port_ContPakOpen(rf.string(), &why) && Controller::GetPFSERR(0) == 0 && NewSave("A", kSave, &r1) == 0;
        std::vector<u8> older = ReadFile(rf);   // (note A alone)
        rOpen = rOpen && NewSave("B", kSave, &r2) == 0;
        WriteFile(rf, older);
        fs::last_write_time(rf, fs::last_write_time(rf, ec) + std::chrono::seconds(5), ec);
        Port_ContPakHeldForCheck(true);
        Port_ContPakRefresh();
        bool rKept = Port_ContPakPresent() && Controller::GetPakSaveState(&noteState, r2, 0) == 0;
        Port_ContPakHeldForCheck(false);
        Port_ContPakRefresh();
        bool rRead = Port_ContPakPresent() && Controller::GetPakSaveState(&noteState, r1, 0) == 0 &&
                     Controller::GetPakSaveState(&noteState, r2, 0) == PFS_ERR_INVALID && NewSave("C", kSave, &r2) == 0;
        Check(rOpen && rKept && rRead, "the file changed and still held by another program when it is read again: the pak in memory stays, and the next look reads the file");

        // ---- O2: the autosaves' own pak, selected apart from the player's ----
        fs::path normal = base / "two-normal.mpk", autoPak = base / "two-auto.mpk";
        u8 n1 = 0, a1 = 0;
        bool both = Port_ContPakOpen(normal.string(), &why) && Port_ContPakOpenAuto(autoPak.string(), &why) &&
                    Port_ContPakSelected() == PORT_PAK_NORMAL && Port_ContPakPresent();
        Check(both, "two paks open, the player's selected");
        Port_ContPakSelect(PORT_PAK_AUTO);
        bool autoWritten = Port_ContPakPresent() && Port_ContPakSetLabelByte(0, 'A') && Port_ContPakSetLabelByte(1, 3) &&
                           Controller::NewPakSave(&a1, "AUTOSAVE", (char*)"1", THQCompCode, AidynGameCode, kSave, 0) == 0 &&
                           FreePages() == 464 && Port_ContPakLabelByte(0) == 'A' && Port_ContPakLabelByte(1) == 3 &&
                           fs::exists(autoPak) && !fs::exists(normal);
        Check(autoWritten, "selected: an autosave file and the label (the ring's next slot) go to the autosaves' pak only");
        Port_ContPakSelect(PORT_PAK_NORMAL);
        bool normalApart = FreePages() == 492 && Port_ContPakLabelByte(0) == 0 && Controller::GetPakSaveState(&noteState, 0, 0) == PFS_ERR_INVALID &&
                           NewSave("A", kSave, &n1) == 0 && fs::exists(normal) && FreePages() == 464;
        Port_ContPakSelect(PORT_PAK_AUTO);
        fileState_aidyn autoState;
        bool autoApart = Controller::GetPakSaveState(&autoState, 0, 0) == 0 && autoState.ext_name[0] == '1' && FreePages() == 464 &&
                         Controller::GetPakSaveState(&autoState, 1, 0) == PFS_ERR_INVALID;
        Port_ContPakSelect(PORT_PAK_NORMAL);
        Check(normalApart && autoApart, "the player's pak is untouched by it, and its own note doesn't reach the autosaves' pak");

        // ---- U107 (sweep 5 S5-E2): a save's sharp picture goes with the save, read from both paks ----
        {
            fs::path pics = base / "pictures";
            std::string keepFolder = Port_SavePictureFolder();
            Port_SavePictureSetFolder(pics.string());
            static SaveDatStruct x, y, n64;
            memset(&x, 0, sizeof x);
            memset(&y, 0, sizeof y);
            for (int i = 0; i < 4096; i++) {
                x.screenshot[i] = (u8)(i * 5);
                y.screenshot[i] = (u8)(i * 5 + 1);
            }
            std::vector<u16> capture((size_t)kSavePictureW * kSavePictureH, 0x8001);
            Port_SavePictureSetCaptureForCheck(capture.data());
            bool made = Port_SavePictureStore(x.screenshot, 4096) && Port_SavePictureStore(y.screenshot, 4096);
            auto has = [](const SaveDatStruct& s) {
                std::error_code e;
                return fs::exists(Port_SavePicturePath(s.screenshot, 4096), e);
            };
            auto write = [&](int pak, u8 file, const SaveDatStruct& s) {
                Port_ContPakSelect(pak);
                n64 = s;
                Port_SaveSwapOrder(&n64);
                bool ok = Controller::WritePakSave((u8*)&n64, file, 0, kSave, 0) == 0;
                Port_ContPakSelect(PORT_PAK_NORMAL);
                return ok;
            };
            // the player's note A and the autosave "1" both picture X: A written over keeps X (the autosave shows it)
            bool written = write(PORT_PAK_NORMAL, n1, x) && write(PORT_PAK_AUTO, a1, x);
            Port_SavePictureForgetFile(n1, nullptr);
            bool keptShared = has(x);
            // the autosave now Y: A written over again, X goes (no other save shows it), Y stays
            written = write(PORT_PAK_AUTO, a1, y) && written;
            Port_SavePictureForgetFile(n1, nullptr);
            bool goneAlone = !has(x) && has(y);
            // the autosave written over by a save of the same picture (the new one already made): Y stays
            Port_ContPakSelect(PORT_PAK_AUTO);
            Port_SavePictureForgetFile(a1, y.screenshot);
            Port_ContPakSelect(PORT_PAK_NORMAL);
            bool keptNew = has(y);
            // the Save page closed unsaved: its picture goes unless a save shows it (A written over with Y as the
            // game would after its picture's removal: Y, both saves show it; X, none does)
            written = write(PORT_PAK_NORMAL, n1, y) && written;
            Port_SavePictureStore(x.screenshot, 4096);
            Port_SavePictureForgetUnsaved(y.screenshot);
            Port_SavePictureForgetUnsaved(x.screenshot);
            bool unsaved = has(y) && !has(x);
            Port_SavePictureClear();
            Port_SavePictureSetFolder(keepFolder);
            Check(made && written && keptShared && goneAlone && keptNew && unsaved && Port_ContPakSelected() == PORT_PAK_NORMAL,
                  "U107 a save's picture goes with it (both paks read): kept while the other pak's save shows it (%s); "
                  "removed once none does (%s); kept for a new save of the same picture (%s); the Save page closed "
                  "unsaved: its picture removed unless a save shows it (%s); the selection kept",
                  keptShared ? "yes" : "no", goneAlone ? "yes" : "no", keptNew ? "yes" : "no", unsaved ? "yes" : "no");
        }
    });

    Port_ContPakClose();
    gContManager = saved;
    fs::remove_all(base, ec);
}
