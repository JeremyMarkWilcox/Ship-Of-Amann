// PORT: the Controller Pak on PC (stage A4 M6): osPfs* over a pak file. See include/port/contpak.h.
//
// The layout and rules are libultra's (as the game and emulators expect them), written from the documented format,
// not copied from libultra:
//   - "pages" are 256 bytes, "blocks" 32 (BLOCKSIZE); reads and writes go in whole blocks.
//   - page 0: bytes 0x00-0x1F the label; the ID block (32 bytes) at 0x20, with copies at 0x60, 0x80 and 0xC0:
//     u32 repaired, u32 random, u64 serial (twice), u16 device id, u8 banks, u8 version, u16 checksum (the sum of
//     its first 14 big-endian u16), u16 inverted checksum (0xFFF2 minus it).
//   - pages 1 and 2: the page table and its backup, 128 big-endian u16, one per page: the next page of the note
//     (bank << 8 | page), PFS_EOF (1) for its last page, PFS_PAGE_NOT_USED (3) for a free page. Entries 0-4 are the
//     system pages; entry 0's low byte holds the table's checksum (the sum of the bytes of entries 5-127).
//   - pages 3 and 4: the directory, 16 notes of 32 bytes: u32 game code, u16 company code, u16 first page,
//     u8 status, u8 reserved, u16 data sum, ext name[4], game name[16] (N64 character set). Empty: a zero company
//     or game code.
//   - pages 5-127: the notes' pages (123).

#include "port/contpak.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>
#include "port/os_extra.h"
#include "port/port_log.h"

namespace {

constexpr int kPage = 256;
constexpr int kPages = 128;
constexpr int kTable = 1, kTableBackup = 2, kDir = 3;
constexpr int kFirstData = 5;        // the first page a note can use
constexpr int kNotes = 16;
constexpr u32 kIdCopies[4] = {0x20, 0x60, 0x80, 0xC0};
constexpr u8 kNoteOccupied = 2;

struct PakFile {
    bool present = false;
    bool onDisk = false;     // the file exists (else it's made on the first write)
    std::string path;
    std::vector<u8> bytes;   // the whole file: 32 KB, or 128 KB (four paks; port 1's is the first)
    int writes = 0;
} gPak;

u8* Img() { return gPak.bytes.data(); }   // port 1's pak is the file's first 32 KB

u16 Get16(const u8* p) { return (u16)((p[0] << 8) | p[1]); }
u32 Get32(const u8* p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }
void Put16(u8* p, u16 v) {
    p[0] = v >> 8;
    p[1] = (u8)v;
}
void Put32(u8* p, u32 v) {
    Put16(p, v >> 16);
    Put16(p + 2, (u16)v);
}

// ---- the ID area ----
void IdSums(const u8* id, u16* sum, u16* inverted) {
    u16 s = 0, inv = 0;
    for (int i = 0; i < 14; i++) {
        u16 w = Get16(id + 2 * i);
        s += w;
        inv += (u16)~w;
    }
    *sum = s;
    *inverted = inv;
}
bool IdOk(const u8* id) {
    u16 sum, inv;
    IdSums(id, &sum, &inv);
    return Get16(id + 0x1C) == sum && Get16(id + 0x1E) == inv;
}
// A new ID block (a new pak, or the game's "repair"), in all four places.
void WriteNewId() {
    u8 id[32] = {};
    u64 t = (u64)std::chrono::steady_clock::now().time_since_epoch().count() ^
            (u64)std::chrono::system_clock::now().time_since_epoch().count();
    Put32(id + 0x00, 0xFFFFFFFF);   // "repaired" (as libultra's repair writes it)
    Put32(id + 0x04, (u32)t);       // random
    Put32(id + 0x08, (u32)(t >> 32));
    Put32(id + 0x10, (u32)(t * 2654435761u));
    Put16(id + 0x18, 0x0001);       // device id (bit 0: a usable pak)
    id[0x1A] = 1;                   // banks: one (32 KB)
    id[0x1B] = 0;                   // version
    u16 sum, inv;
    IdSums(id, &sum, &inv);
    Put16(id + 0x1C, sum);
    Put16(id + 0x1E, inv);
    for (u32 at : kIdCopies) memcpy(Img() + at, id, 32);
}

// ---- the page table ----
u8* Table() { return Img() + kTable * kPage; }
u16 Next(int page) { return Get16(Table() + 2 * page); }
void SetNext(int page, u16 v) { Put16(Table() + 2 * page, v); }
u8 TableSum(const u8* table) {
    u32 s = 0;
    for (int i = kFirstData * 2; i < kPage; i++) s += table[i];
    return (u8)s;
}
bool TableOk(const u8* table) { return table[1] == TableSum(table); }
// After a change: the checksum, then the backup.
void SealTable() {
    Table()[1] = TableSum(Table());
    memcpy(Img() + kTableBackup * kPage, Table(), kPage);
}
int FreePages() {
    int n = 0;
    for (int p = kFirstData; p < kPages; p++) n += Next(p) == PFS_PAGE_NOT_USED;
    return n;
}

// ---- the directory ----
u8* Note(int i) { return Img() + kDir * kPage + 32 * i; }
bool NoteEmpty(int i) { return Get32(Note(i)) == 0 || Get16(Note(i) + 4) == 0; }
// The pages of note i, in order. False if the chain is broken (a page out of range, a loop, a free page).
bool NotePages(int i, std::vector<int>* pages) {
    pages->clear();
    u16 p = Get16(Note(i) + 6);
    while (p != PFS_EOF) {
        if (p < kFirstData || p >= kPages || (int)pages->size() >= kPages - kFirstData) return false;
        pages->push_back(p);
        p = Next(p);
    }
    return !pages->empty();
}
bool SameNote(int i, u16 company, u32 game, const u8* name, const u8* ext) {
    const u8* n = Note(i);
    return !NoteEmpty(i) && Get32(n) == game && Get16(n + 4) == company && memcmp(n + 12, ext, 4) == 0 &&
           memcmp(n + 16, name, 16) == 0;
}

// A new pak: the ID, an empty page table (and backup), an empty directory.
void Format() {
    gPak.bytes.assign(kContPakBytes, 0);
    WriteNewId();
    for (int p = kFirstData; p < kPages; p++) SetNext(p, PFS_PAGE_NOT_USED);
    SealTable();
}

// Write the file: a temporary file next to it, then it replaces the pak (so a failed write leaves the old one).
bool Save() {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path path(gPak.path);
    if (path.has_parent_path()) fs::create_directories(path.parent_path(), ec);
    fs::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out.write((const char*)gPak.bytes.data(), (std::streamsize)gPak.bytes.size());
        if (!out) {
            Port_Log("Controller Pak: can't write %s", tmp.string().c_str());
            return false;
        }
    }
    fs::rename(tmp, path, ec);
    if (ec) {
        Port_Log("Controller Pak: can't replace %s: %s", path.string().c_str(), ec.message().c_str());
        return false;
    }
    if (!gPak.onDisk) Port_Log("Controller Pak: made %s", path.string().c_str());
    gPak.onDisk = true;
    gPak.writes++;
    return true;
}

// The checks every call but InitPak starts with.
s32 Ready(OSPfs* pfs) {
    if (!gPak.present || pfs->channel != 0) return PFS_ERR_NOPACK;
    if (!(pfs->status & PFS_INITIALIZED)) return PFS_ERR_INVALID;
    return 0;
}

} // namespace

bool Port_ContPakOpen(const std::string& path, std::string* why) {
    gPak = PakFile();
    gPak.path = path;
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        Format();   // a new pak, written when the game first writes to it
        gPak.present = true;
        return true;
    }
    std::ifstream in(path, std::ios::binary);
    std::vector<u8> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (bytes.size() != kContPakBytes && bytes.size() != 4 * kContPakBytes) {
        if (why) *why = path + " is " + std::to_string(bytes.size()) + " bytes; a Controller Pak file is 32 KB (or 128 KB "
                        "for four paks). It is left as it is, and the game sees no Controller Pak.";
        return false;
    }
    gPak.bytes = std::move(bytes);
    gPak.onDisk = true;
    gPak.present = true;
    // An all-zero pak (some emulators make new paks that way) is a pak that was never formatted: a new pak.
    bool blank = true;
    for (size_t i = 0; i < kContPakBytes && blank; i++) blank = Img()[i] == 0;
    if (blank) {
        std::vector<u8> rest(gPak.bytes.begin() + kContPakBytes, gPak.bytes.end());
        Format();
        gPak.bytes.insert(gPak.bytes.end(), rest.begin(), rest.end());
    }
    return true;
}

void Port_ContPakClose() { gPak = PakFile(); }
bool Port_ContPakPresent() { return gPak.present; }
const u8* Port_ContPakImage() { return gPak.present ? Img() : nullptr; }
u8* Port_ContPakImageForCheck() { return gPak.present ? Img() : nullptr; }
int Port_ContPakWrites() { return gPak.writes; }

// ---- libultra's Controller Pak calls (declared in port/os_extra.h) ----

s32 osPfsIsPlug(OSMesgQueue* mq, u8* pattern) {
    *pattern = gPak.present ? 1 : 0;   // one bit per port
    return 0;
}

s32 osPfsInitPak(OSMesgQueue* mq, OSPfs* pfs, int channel) {
    memset(pfs, 0, sizeof(*pfs));
    pfs->queue = mq;
    pfs->channel = channel;
    if (channel != 0 || !gPak.present) return PFS_ERR_NOPACK;
    // the ID: from a good copy if the first is damaged (and put back), else the pak is unusable until repaired
    u8* id = Img() + kIdCopies[0];
    if (!IdOk(id)) {
        int good = -1;
        for (int k = 1; k < 4 && good < 0; k++)
            if (IdOk(Img() + kIdCopies[k])) good = k;
        if (good < 0) {
            pfs->status = PFS_ID_BROKEN;
            return PFS_ERR_ID_FATAL;
        }
        memcpy(id, Img() + kIdCopies[good], 32);
        if (!Save()) return PFS_ERR_CONTRFAIL;
    }
    if (id[0x1A] != 1) {   // a 1 MB pak (four banks) image: not this format
        Port_Log("Controller Pak: the pak says it has %u banks; only 32 KB paks are supported", id[0x1A]);
        pfs->status = PFS_ID_BROKEN;
        return PFS_ERR_ID_FATAL;
    }
    memcpy(pfs->id, id, 32);
    memcpy(pfs->label, Img(), 32);
    pfs->version = id[0x1B];
    pfs->banks = 1;
    pfs->activebank = 0;
    pfs->dir_size = kNotes;
    pfs->inode_table = kTable * PFS_ONE_PAGE;          // in blocks
    pfs->minode_table = kTableBackup * PFS_ONE_PAGE;
    pfs->dir_table = kDir * PFS_ONE_PAGE;
    pfs->inodeStartPage = kFirstData;
    pfs->status = PFS_INITIALIZED;
    // the page table: from the backup if the first is damaged
    if (!TableOk(Table())) {
        const u8* backup = Img() + kTableBackup * kPage;
        if (!TableOk(backup)) return PFS_ERR_INCONSISTENT;
        memcpy(Table(), backup, kPage);
        if (!Save()) return PFS_ERR_CONTRFAIL;
    }
    return 0;
}

s32 osPfsRepairId(OSPfs* pfs) {
    if (!gPak.present || pfs->channel != 0) return PFS_ERR_NOPACK;
    WriteNewId();
    if (!Save()) return PFS_ERR_CONTRFAIL;
    memcpy(pfs->id, Img() + kIdCopies[0], 32);
    pfs->status &= ~PFS_ID_BROKEN;
    return 0;
}

s32 osPfsFreeBlocks(OSPfs* pfs, s32* bytesNotUsed) {
    *bytesNotUsed = 0;
    if (s32 err = Ready(pfs)) return err;
    *bytesNotUsed = FreePages() * kPage;
    return 0;
}

s32 osPfsFileState(OSPfs* pfs, s32 fileNo, OSPfsState* state) {
    if (s32 err = Ready(pfs)) return err;
    if (fileNo < 0 || fileNo >= kNotes || NoteEmpty(fileNo)) return PFS_ERR_INVALID;
    std::vector<int> pages;
    if (!NotePages(fileNo, &pages)) return PFS_ERR_INCONSISTENT;
    const u8* n = Note(fileNo);
    state->file_size = (u32)pages.size() * kPage;
    state->game_code = Get32(n);
    state->company_code = Get16(n + 4);
    memcpy(state->ext_name, n + 12, 4);
    memcpy(state->game_name, n + 16, 16);
    return 0;
}

s32 osPfsFindFile(OSPfs* pfs, u16 companyCode, u32 gameCode, u8* gameName, u8* extName, s32* fileNo) {
    if (s32 err = Ready(pfs)) return err;
    if (companyCode == 0 || gameCode == 0) return PFS_ERR_INVALID;
    for (int i = 0; i < kNotes; i++)
        if (SameNote(i, companyCode, gameCode, gameName, extName)) {
            *fileNo = i;
            return 0;
        }
    return PFS_ERR_INVALID;
}

s32 osPfsAllocateFile(OSPfs* pfs, u16 companyCode, u32 gameCode, u8* gameName, u8* extName, int length,
                      s32* fileNo) {
    if (s32 err = Ready(pfs)) return err;
    if (companyCode == 0 || gameCode == 0 || length <= 0) return PFS_ERR_INVALID;
    for (int i = 0; i < kNotes; i++)
        if (SameNote(i, companyCode, gameCode, gameName, extName)) return PFS_ERR_EXIST;
    int need = (length + kPage - 1) / kPage;
    if (FreePages() < need) return PFS_DATA_FULL;
    int slot = -1;
    for (int i = 0; i < kNotes && slot < 0; i++)
        if (NoteEmpty(i)) slot = i;
    if (slot < 0) return PFS_DIR_FULL;
    // the first free pages, chained in order
    std::vector<int> pages;
    for (int p = kFirstData; p < kPages && (int)pages.size() < need; p++)
        if (Next(p) == PFS_PAGE_NOT_USED) pages.push_back(p);
    for (size_t k = 0; k < pages.size(); k++)
        SetNext(pages[k], k + 1 < pages.size() ? (u16)pages[k + 1] : (u16)PFS_EOF);
    SealTable();
    u8* n = Note(slot);
    memset(n, 0, 32);
    Put32(n, gameCode);
    Put16(n + 4, companyCode);
    Put16(n + 6, (u16)pages[0]);
    n[8] = kNoteOccupied;
    memcpy(n + 12, extName, 4);
    memcpy(n + 16, gameName, 16);
    if (!Save()) return PFS_ERR_CONTRFAIL;
    *fileNo = slot;
    return 0;
}

s32 osPfsDeleteFile(OSPfs* pfs, u16 companyCode, u32 gameCode, u8* gameName, u8* extName) {
    if (s32 err = Ready(pfs)) return err;
    if (companyCode == 0 || gameCode == 0) return PFS_ERR_INVALID;
    for (int i = 0; i < kNotes; i++) {
        if (!SameNote(i, companyCode, gameCode, gameName, extName)) continue;
        std::vector<int> pages;
        if (!NotePages(i, &pages)) return PFS_ERR_INCONSISTENT;
        for (int p : pages) SetNext(p, PFS_PAGE_NOT_USED);
        SealTable();
        memset(Note(i), 0, 32);
        return Save() ? 0 : PFS_ERR_CONTRFAIL;
    }
    return PFS_ERR_INVALID;
}

s32 osPfsReadWriteFile(OSPfs* pfs, s32 fileNo, u8 flag, int offset, int size, u8* data) {
    if (s32 err = Ready(pfs)) return err;
    if (fileNo < 0 || fileNo >= kNotes || NoteEmpty(fileNo)) return PFS_ERR_INVALID;
    if ((flag != PFS_READ && flag != PFS_WRITE) || offset < 0 || size < 0 || offset % BLOCKSIZE || size % BLOCKSIZE)
        return PFS_ERR_INVALID;
    std::vector<int> pages;
    if (!NotePages(fileNo, &pages)) return PFS_ERR_INCONSISTENT;
    if ((size_t)offset + size > pages.size() * kPage) return PFS_ERR_INVALID;
    for (int done = 0; done < size;) {
        int at = offset + done;
        int n = kPage - at % kPage;
        if (n > size - done) n = size - done;
        u8* page = Img() + pages[at / kPage] * kPage + at % kPage;
        if (flag == PFS_WRITE) memcpy(page, data + done, n);
        else memcpy(data + done, page, n);
        done += n;
    }
    if (flag == PFS_WRITE && !Save()) return PFS_ERR_CONTRFAIL;
    return 0;
}

std::string Port_ContPakPath(const std::string& exeDir, bool script) {
    std::filesystem::path path = std::filesystem::path(exeDir) / "saves" / (script ? "script-pak-1.mpk" : "controller-pak-1.mpk");
    if (script) {
        std::error_code ec;
        std::filesystem::remove(path, ec);   // (a missing file is a new, empty pak)
    }
    return path.string();
}
