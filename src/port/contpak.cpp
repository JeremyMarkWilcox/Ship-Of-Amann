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
//   N10 (Q20): the pak has FOUR BANKS (128 KB, the format's own way to a bigger pak): a page-table entry and a
//   note's first page are (bank << 8 | page); each bank keeps its own page table and backup at its pages 1 and 2
//   (its pages 0, 3 and 4 unused); the ID (banks = 4) and the directory sit in bank 0 only. 4 x 123 = 492 data pages:
//   16 saves of 28 pages, the directory's 16 notes. A 32 KB (one-bank) pak on disk is grown to four banks when opened
//   (its previous image kept as <pak>.bak).

#include "port/contpak.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <io.h>       // _commit
#else
#include <unistd.h>   // fsync
#endif
#include "port/os_extra.h"
#include "port/port_log.h"
#include "port/theatre.h"   // K4 (B06): the Theatre list beside the pak

namespace {

constexpr int kPage = 256;
constexpr int kPages = 128;                     // a bank's pages
constexpr int kBanks = kContPakBanks;           // N10: four
constexpr int kAllPages = kPages * kBanks;      // 512; a page number here is bank * 128 + page
constexpr int kTable = 1, kTableBackup = 2, kDir = 3;
constexpr int kFirstData = 5;        // the first page a note can use
constexpr int kNotes = 16;
constexpr u32 kIdCopies[4] = {0x20, 0x60, 0x80, 0xC0};
constexpr u8 kNoteOccupied = 2;

struct PakFile {
    bool present = false;
    bool onDisk = false;     // the file exists (else it's made on the first write)
    std::string path;
    std::vector<u8> bytes;   // the whole file: 128 KB (four banks; N10)
    std::vector<u8> disk;    // the image the file holds (empty: no file yet)
    std::filesystem::file_time_type when{};   // the file's time after our last read or write
    bool held = false, dirty = false;         // several changes as one write (Port_ContPakHold)
    int writes = 0;
};
// O2 (the autosave): two pak files, the player's (PORT_PAK_NORMAL) and the autosaves' (PORT_PAK_AUTO); the game's
// osPfs* calls (port 0) work on the selected one. The autosave never selects the player's pak for a write, and the
// Save page only ever runs on it: the two files never touch.
PakFile gPaks[2];
int gSelected = PORT_PAK_NORMAL;
#define gPak (gPaks[gSelected])   // (the code below reads and writes the selected one)

u8* Img() { return gPak.bytes.data(); }   // bank 0 is the file's first 32 KB
// N10: a page-table entry (bank << 8 | page) <-> a page number (bank * 128 + page)
u16 Enc(int g) { return (u16)(((g / kPages) << 8) | (g % kPages)); }
int Dec(u16 e) { return (e >> 8) * kPages + (e & 0xFF); }
bool DataPage(u16 e) { return (e >> 8) < kBanks && (e & 0xFF) >= kFirstData && (e & 0xFF) < kPages; }   // a usable page's entry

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
    id[0x1A] = kBanks;              // banks: four (128 KB; N10)
    id[0x1B] = 0;                   // version
    u16 sum, inv;
    IdSums(id, &sum, &inv);
    Put16(id + 0x1C, sum);
    Put16(id + 0x1E, inv);
    for (u32 at : kIdCopies) memcpy(Img() + at, id, 32);
}

// ---- the page tables (one per bank; N10) ----
u8* Table(int bank) { return Img() + (bank * kPages + kTable) * kPage; }
u8* TableBackup(int bank) { return Img() + (bank * kPages + kTableBackup) * kPage; }
u16 Next(int g) { return Get16(Table(g / kPages) + 2 * (g % kPages)); }     // the raw entry: Enc(next), PFS_EOF or PFS_PAGE_NOT_USED
void SetNext(int g, u16 v) { Put16(Table(g / kPages) + 2 * (g % kPages), v); }
u8 TableSum(const u8* table) {
    u32 s = 0;
    for (int i = kFirstData * 2; i < kPage; i++) s += table[i];
    return (u8)s;
}
bool TableOk(const u8* table) { return table[1] == TableSum(table); }
// A table whose checksum is right and whose every entry means something: the end of a note, a free page or a page of a bank.
// (A page of zeros has a right checksum too: after a power cut, a part of the file that never reached the disk. Its pages
// then looked used, so no save fitted any more, and the notes that led into it could neither be read nor deleted.)
bool TableValid(const u8* table) {
    if (!TableOk(table)) return false;
    for (int i = kFirstData; i < kPages; i++) {
        u16 e = Get16(table + 2 * i);
        if (e != PFS_EOF && e != PFS_PAGE_NOT_USED && !DataPage(e)) return false;
    }
    return true;
}
// After a change: every bank's checksum, then its backup.
void SealTable() {
    for (int b = 0; b < kBanks; b++) {
        Table(b)[1] = TableSum(Table(b));
        memcpy(TableBackup(b), Table(b), kPage);
    }
}
// Every data page of every bank, in order.
template <class F> void EachDataPage(F f) {
    for (int b = 0; b < kBanks; b++)
        for (int p = kFirstData; p < kPages; p++) f(b * kPages + p);
}
int FreePages() {
    int n = 0;
    EachDataPage([&](int g) { n += Next(g) == PFS_PAGE_NOT_USED; });
    return n;
}

// ---- the directory ----
u8* Note(int i) { return Img() + kDir * kPage + 32 * i; }
bool NoteEmpty(int i) { return Get32(Note(i)) == 0 || Get16(Note(i) + 4) == 0; }
// The pages of note i, in order. False if the chain is broken (a page out of range, a loop, a free page).
bool NotePages(int i, std::vector<int>* pages) {
    pages->clear();
    u16 e = Get16(Note(i) + 6);
    while (e != PFS_EOF) {
        if (!DataPage(e) || (int)pages->size() >= kAllPages) return false;
        pages->push_back(Dec(e));
        e = Next(Dec(e));
    }
    return !pages->empty();
}
bool SameNote(int i, u16 company, u32 game, const u8* name, const u8* ext) {
    const u8* n = Note(i);
    return !NoteEmpty(i) && Get32(n) == game && Get16(n + 4) == company && memcmp(n + 12, ext, 4) == 0 &&
           memcmp(n + 16, name, 16) == 0;
}

// A new pak: the ID, empty page tables (and backups), an empty directory.
void Format() {
    gPak.bytes.assign(kContPakFileBytes, 0);
    WriteNewId();
    EachDataPage([](int g) { SetNext(g, PFS_PAGE_NOT_USED); });
    SealTable();
}

// N10: a one-bank (32 KB) pak becomes a four-bank one: three fresh banks, the ID's bank count (all four copies,
// resealed). The notes and bank 0's table are untouched (their entries are bank 0's: a page number under 128).
void GrowToBanks() {
    gPak.bytes.resize(kContPakFileBytes, 0);
    for (int b = 1; b < kBanks; b++)
        for (int p = kFirstData; p < kPages; p++) SetNext(b * kPages + p, PFS_PAGE_NOT_USED);
    for (u32 at : kIdCopies) {
        u8* id = Img() + at;
        if (!IdOk(id)) continue;   // (a damaged copy stays damaged: InitPak's business)
        id[0x1A] = kBanks;
        u16 sum, inv;
        IdSums(id, &sum, &inv);
        Put16(id + 0x1C, sum);
        Put16(id + 0x1E, inv);
    }
    SealTable();
}
// The bank count a good ID copy says (0: none good).
int ImageBanks(const u8* img) {
    for (u32 off : kIdCopies)
        if (IdOk(img + off)) return img[off + 0x1A];
    return 0;
}

// K3 (B02): can this image (`size` bytes: one bank, or four since N10) be used as a pak as it is: a good ID copy
// whose bank count fits the size, every bank's page table or backup good, and every note's page chain whole? (What
// osPfsInitPak and osPfsFileState would accept; *why says what's wrong.)
bool ImageUsable(const u8* img, size_t size, std::string* why) {
    int banks = ImageBanks(img);
    if (banks == 0) { *why = "all four ID copies are damaged"; return false; }
    if (banks != 1 && banks != kBanks) { *why = "the pak says it has " + std::to_string(banks) + " banks"; return false; }
    if (size < (size_t)banks * kContPakBytes) { *why = "the file is too short for " + std::to_string(banks) + " bank(s)"; return false; }
    const u8* tables[kBanks] = {};
    for (int b = 0; b < banks; b++) {
        const u8* t = img + (b * kPages + kTable) * kPage;
        const u8* bk = img + (b * kPages + kTableBackup) * kPage;
        if (!TableValid(t) && !TableValid(bk)) { *why = "bank " + std::to_string(b) + "'s page table and its backup are damaged"; return false; }
        tables[b] = TableValid(t) ? t : bk;
    }
    for (int i = 0; i < kNotes; i++) {
        const u8* n = img + kDir * kPage + 32 * i;
        if (Get32(n) == 0 || Get16(n + 4) == 0) continue;
        u16 e = Get16(n + 6);
        int count = 0;
        while (e != PFS_EOF) {
            if ((e >> 8) >= banks || !DataPage(e) || ++count > banks * (kPages - kFirstData)) { *why = "note " + std::to_string(i) + "'s page chain is broken"; return false; }
            e = Get16(tables[e >> 8] + 2 * (e & 0xFF));
        }
        if (count == 0) { *why = "note " + std::to_string(i) + " has no pages"; return false; }
    }
    return true;
}
std::string BackupPath(const std::string& path) { return path + ".bak"; }

// The whole image into file `to`, on the disk itself before it is given the pak's name: after a power cut a file that was only
// handed to the system can be there under its new name, the right length and all zeros.
bool WriteWhole(const std::filesystem::path& to, const std::vector<u8>& image) {
#ifdef _WIN32
    FILE* f = _wfopen(to.c_str(), L"wb");
#else
    FILE* f = fopen(to.c_str(), "wb");
#endif
    if (!f) return false;
    bool ok = fwrite(image.data(), 1, image.size(), f) == image.size() && fflush(f) == 0;
#ifdef _WIN32
    ok = ok && _commit(_fileno(f)) == 0;
#else
    ok = ok && fsync(fileno(f)) == 0;
#endif
    return fclose(f) == 0 && ok;
}
// A rename, tried again for a moment: a virus scanner or a backup program may hold a file that was just written.
bool Rename(const std::filesystem::path& from, const std::filesystem::path& to, std::error_code& ec) {
    for (int i = 0; i < 8; i++) {
        if (i > 0) std::this_thread::sleep_for(std::chrono::milliseconds(20));
        ec.clear();
        std::filesystem::rename(from, to, ec);
        if (!ec) return true;
    }
    return false;
}
void Format();
// A write that failed: the pak in memory goes back to what the file holds, so the menus never show a save that isn't there.
bool Undo() {
    if (gPak.disk.empty()) Format();
    else gPak.bytes = gPak.disk;
    return false;
}

// Write the file: a temporary file next to it, then it replaces the pak (so a failed write leaves the old one).
// K3 (B02): the pak it replaces becomes <pak>.bak, the previous image, always one restore away.
bool Save() {
    namespace fs = std::filesystem;
    if (gPak.held) {   // (one write at the end: Port_ContPakHold)
        gPak.dirty = true;
        return true;
    }
    std::error_code ec;
    fs::path path(gPak.path);
    if (path.has_parent_path()) fs::create_directories(path.parent_path(), ec);
    fs::path tmp = path;
    tmp += ".tmp";
    if (!WriteWhole(tmp, gPak.bytes)) {
        Port_Log("Controller Pak: can't write %s", tmp.string().c_str());
        return Undo();
    }
    if (gPak.onDisk && !Rename(path, BackupPath(gPak.path), ec))   // the previous image (a failure here is logged, not fatal)
        Port_Log("Controller Pak: couldn't keep the previous pak as %s: %s", BackupPath(gPak.path).c_str(), ec.message().c_str());
    if (!Rename(tmp, path, ec)) {
        Port_Log("Controller Pak: can't replace %s: %s", path.string().c_str(), ec.message().c_str());
        std::error_code e;
        if (gPak.onDisk && !fs::exists(path, e)) Rename(BackupPath(gPak.path), path, e);   // (never left without a pak)
        return Undo();
    }
    if (!gPak.onDisk) Port_Log("Controller Pak: made %s", path.string().c_str());
    gPak.onDisk = true;
    gPak.disk = gPak.bytes;
    gPak.when = fs::last_write_time(path, ec);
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

// The image of file `path` when it can be used as it is and holds at least one note, else empty.
static std::vector<u8> ImageWithNotes(const std::string& path) {
    std::vector<u8> b;
    {
        std::ifstream in(path, std::ios::binary);
        b.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    std::string why;
    bool notes = false;
    if ((b.size() == kContPakBytes || b.size() == kContPakFileBytes) && ImageUsable(b.data(), b.size(), &why))
        for (int i = 0; i < kNotes; i++) {
            const u8* n = b.data() + kDir * kPage + 32 * i;
            notes |= Get32(n) != 0 && Get16(n + 4) != 0;
        }
    if (!notes) b.clear();
    return b;
}
// File `path` moved out of the way under a name that is free: <path>.bad, .bad2 ... (the last is written over).
static std::string KeepBad(const std::string& path) {
    std::error_code ec;
    std::string kept = path + ".bad";
    for (int i = 2; i < 10 && std::filesystem::exists(kept, ec); i++) kept = path + ".bad" + std::to_string(i);
    std::filesystem::rename(path, kept, ec);
    return kept;
}

static bool sHeldForCheck = false;   // (check mode) the file can't be opened, as when another program holds it
void Port_ContPakHeldForCheck(bool held) { sHeldForCheck = held; }

static bool OpenPak(int which, const std::string& path, std::string* why) {
    int before = gSelected;
    gSelected = which;
    gPak = PakFile();
    gPak.path = path;
    if (which == PORT_PAK_NORMAL) Port_TheatreInit(path);   // K4 (B06): the Theatre's unlocks live beside the player's pak
    bool ok = [&]() {
    std::error_code ec;
    std::vector<u8> bytes;
    if (std::filesystem::exists(path, ec)) {
        // (a virus scanner or a sync program may hold the file for a moment: up to a second is waited; one that stays closed to
        // us is left as it is, and the game sees no Controller Pak, rather than taken for a new, empty pak)
        bool opened = false;
        for (int tries = 0; tries < 20 && !opened && !sHeldForCheck; tries++) {
            std::ifstream in(path, std::ios::binary);   // (closed before the file may be renamed below: Windows refuses to rename an open file)
            if (in) {
                bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
                opened = true;
            } else std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        if (!opened) {
            if (why) *why = path + " can't be opened (another program is using it?). It is left as it is, and the game sees no Controller Pak.";
            return false;
        }
    }
    // No pak, an empty one or one of zeros: a new pak, unless the previous one is there with notes in it. (The game ended between
    // the two renames of a write, or the power went before the file was on the disk: the notes were gone, and the next writes put
    // the new pak over the backup too.)
    bool nothing = true;
    for (size_t i = 0; i < bytes.size() && i < kContPakBytes && nothing; i++) nothing = bytes[i] == 0;
    if (nothing) {
        std::vector<u8> previous = ImageWithNotes(BackupPath(path));
        if (!previous.empty()) {
            Port_Log("Controller Pak: %s is %s; the previous pak %s has notes and is used instead", path.c_str(),
                     bytes.empty() ? "missing or empty" : "all zeros", BackupPath(path).c_str());
            std::filesystem::copy_file(BackupPath(path), path, std::filesystem::copy_options::overwrite_existing, ec);
            bytes = std::move(previous);
        } else if (bytes.empty()) {
            Format();   // a new pak, written when the game first writes to it
            gPak.present = true;
            return true;
        }
    }
    // K3 (B02): a file that isn't a usable pak, with a backup that is: the backup is used and the bad file kept
    std::string bad;
    bool sized = bytes.size() == kContPakBytes || bytes.size() == kContPakFileBytes;
    bool blankFile = sized;
    for (size_t i = 0; i < kContPakBytes && blankFile; i++) blankFile = bytes[i] == 0;
    if (!sized) bad = "it is " + std::to_string(bytes.size()) + " bytes";
    else if (!blankFile && !ImageUsable(bytes.data(), bytes.size(), &bad)) {}
    else bad.clear();
    if (!bad.empty()) {
        std::vector<u8> backup;
        {
            std::ifstream inBak(BackupPath(path), std::ios::binary);
            backup.assign(std::istreambuf_iterator<char>(inBak), std::istreambuf_iterator<char>());
        }
        std::string bakWhy;
        if ((backup.size() == kContPakBytes || backup.size() == kContPakFileBytes) && ImageUsable(backup.data(), backup.size(), &bakWhy)) {
            std::string kept = KeepBad(path);
            std::filesystem::copy_file(BackupPath(path), path, std::filesystem::copy_options::overwrite_existing, ec);
            Port_Log("Controller Pak: %s can't be used (%s); the previous pak %s is used instead, the bad file kept as %s",
                     path.c_str(), bad.c_str(), BackupPath(path).c_str(), kept.c_str());
            bytes = std::move(backup);
            sized = true;
        } else if (which == PORT_PAK_AUTO) {   // (nobody offers a repair for the autosaves' pak: it would never be written again)
            std::string kept = KeepBad(path);
            Port_Log("Autosave Pak: %s can't be used (%s) and there is no good backup: a new one is begun, the bad file kept as %s",
                     path.c_str(), bad.c_str(), kept.c_str());
            Format();
            gPak.present = true;
            return true;
        } else if (!sized) {
            if (why) *why = path + " is " + std::to_string(bytes.size()) + " bytes; a Controller Pak file is 128 KB (four banks) "
                            "or 32 KB (one). It is left as it is, and the game sees no Controller Pak.";
            return false;
        } else {
            Port_Log("Controller Pak: %s can't be used as it is (%s) and there is no good backup: the game will offer its repair", path.c_str(), bad.c_str());
        }
    }
    gPak.bytes = std::move(bytes);
    gPak.disk = gPak.bytes;
    gPak.when = std::filesystem::last_write_time(path, ec);
    gPak.onDisk = true;
    gPak.present = true;
    // An all-zero pak (some emulators make new paks that way) is a pak that was never formatted: a new pak.
    bool blank = true;
    for (size_t i = 0; i < kContPakBytes && blank; i++) blank = Img()[i] == 0;
    if (blank) {
        Format();
        gPak.disk = gPak.bytes;   // (what a failed write goes back to: the new pak, not the file's zeros, which no save fits in)
        return true;
    }
    // N10: a one-bank pak (the port's own before N10, or an emulator's 32 KB pak, or an emulator's 128 KB
    // four-pak file whose first pak is one bank) is grown to four banks now and written back (the previous image
    // kept as <pak>.bak). An unusable one-bank pak (no good ID: the game's repair) is grown when repaired.
    int banks = ImageBanks(Img());
    if (banks == 1) {
        bool fourPaks = gPak.bytes.size() == kContPakFileBytes;
        gPak.bytes.resize(kContPakBytes);
        GrowToBanks();
        Port_Log("Controller Pak: %s had one bank (%d free pages): grown to four banks (16 saves); the previous file is %s%s",
                 path.c_str(), FreePages() - 3 * (kPages - kFirstData), BackupPath(path).c_str(),
                 fourPaks ? " (it held four paks: only the first is kept)" : "");
        gPak.disk = gPak.bytes;   // (a folder it can't write to: the grown pak stays in memory)
        Save();
    } else if (gPak.bytes.size() == kContPakBytes) {   // (the image always has four banks' room: the calls below read all four)
        if (banks == kBanks) GrowToBanks();   // a four-bank pak cut to its first 32 KB: the notes that are whole stay
        else gPak.bytes.resize(kContPakFileBytes, 0);   // room for the repair's four banks
        gPak.disk = gPak.bytes;
    }
    return true;
    }();
    gSelected = before;
    return ok;
}
bool Port_ContPakOpen(const std::string& path, std::string* why) { return OpenPak(PORT_PAK_NORMAL, path, why); }
bool Port_ContPakOpenAuto(const std::string& path, std::string* why) { return OpenPak(PORT_PAK_AUTO, path, why); }   // O2

void Port_ContPakSelect(int which) { gSelected = which == PORT_PAK_AUTO ? PORT_PAK_AUTO : PORT_PAK_NORMAL; }   // O2
int Port_ContPakSelected() { return gSelected; }
u8 Port_ContPakLabelByte(int i) { return gPak.present && i >= 0 && i < 32 ? Img()[i] : 0; }   // O2: the label (page 0's first 32 bytes, unused by libultra)
bool Port_ContPakSetLabelByte(int i, u8 v) {
    if (!gPak.present || i < 0 || i >= 32) return false;
    Img()[i] = v;
    return Save();
}

bool Port_ContPakHold(bool on) {
    if (on) {
        gPak.held = true;
        gPak.dirty = false;
        return true;
    }
    gPak.held = false;
    bool ok = !gPak.dirty || Save();
    gPak.dirty = false;
    return ok;
}
// The file was changed since we read or wrote it (a second copy of the game saved, a backup was put back): read again, so the next
// write adds to what is there instead of putting our older image over it.
void Port_ContPakRefresh() {
    if (!gPak.present || !gPak.onDisk || gPak.held) return;
    std::error_code ec;
    auto when = std::filesystem::last_write_time(gPak.path, ec);
    if (ec || when == gPak.when) return;
    int writes = gPak.writes;
    std::string path = gPak.path, why;
    Port_Log("Controller Pak: %s was changed by another program: read again", path.c_str());
    PakFile was = gPak;
    if (!OpenPak(gSelected, path, &why)) {
        // the program that changed it still holds it (a sync or backup program, a virus scanner): the pak in memory stays, and
        // the next look reads the file again. (Without it the pak was gone until the game was started again: no autosave, and
        // no Controller Pak on the save pages.)
        Port_Log("Controller Pak: %s can't be read now (another program is using it?): the pak in memory is kept, and the file is read again at the next look", path.c_str());
        gPak = was;
    }
    gPak.writes = writes;
}

void Port_ContPakClose() { gPaks[0] = PakFile(); gPaks[1] = PakFile(); gSelected = PORT_PAK_NORMAL; }
bool Port_ContPakPresent() { return gPak.present; }
const u8* Port_ContPakImage() { return gPak.present ? Img() : nullptr; }
u8* Port_ContPakImageForCheck() { return gPak.present ? Img() : nullptr; }
int Port_ContPakWrites() { return gPak.writes; }
int Port_ContPakFreePages() { return gPak.present ? FreePages() : 0; }   // N10: for the pak manager (past a u8)

// ---- libultra's Controller Pak calls (declared in port/os_extra.h) ----

s32 osPfsIsPlug(OSMesgQueue* mq, u8* pattern) {
    *pattern = gPak.present ? 1 : 0;   // one bit per port
    return 0;
}

s32 osPfsInitPak(OSMesgQueue* mq, OSPfs* pfs, int channel) {
    memset(pfs, 0, sizeof(*pfs));
    pfs->queue = mq;
    pfs->channel = channel;
    if (channel == 0) Port_ContPakRefresh();   // (each save page begins here)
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
    if (id[0x1A] != kBanks) {   // (Port_ContPakOpen grows a one-bank pak: anything else is not this format)
        Port_Log("Controller Pak: the pak says it has %u banks; this port's paks have %d", id[0x1A], kBanks);
        pfs->status = PFS_ID_BROKEN;
        return PFS_ERR_ID_FATAL;
    }
    memcpy(pfs->id, id, 32);
    memcpy(pfs->label, Img(), 32);
    pfs->version = id[0x1B];
    pfs->banks = kBanks;
    pfs->activebank = 0;
    pfs->dir_size = kNotes;
    pfs->inode_table = kTable * PFS_ONE_PAGE;          // in blocks
    pfs->minode_table = kTableBackup * PFS_ONE_PAGE;
    pfs->dir_table = kDir * PFS_ONE_PAGE;
    pfs->inodeStartPage = kFirstData;
    pfs->status = PFS_INITIALIZED;
    // the page tables: a bank's from its backup if the first is damaged
    bool restored = false;
    for (int b = 0; b < kBanks; b++) {
        if (TableValid(Table(b))) continue;
        if (!TableValid(TableBackup(b))) return PFS_ERR_INCONSISTENT;
        memcpy(Table(b), TableBackup(b), kPage);
        restored = true;
    }
    if (restored && !Save()) return PFS_ERR_CONTRFAIL;
    return 0;
}

s32 osPfsRepairId(OSPfs* pfs) {
    if (!gPak.present || pfs->channel != 0) return PFS_ERR_NOPACK;
    Port_Log("Controller Pak: repair: a new ID block is written (the notes are kept; the previous pak is in %s)", BackupPath(gPak.path).c_str());   // K3
    if (gPak.bytes.size() < kContPakFileBytes) gPak.bytes.resize(kContPakFileBytes, 0);
    WriteNewId();   // (banks: four)
    for (int b = 0; b < kBanks; b++) {   // N10: a repaired one-bank pak gets its three new banks' tables; a damaged bank's is begun again
        if (TableValid(Table(b))) continue;
        if (TableValid(TableBackup(b))) { memcpy(Table(b), TableBackup(b), kPage); continue; }
        for (int p = kFirstData; p < kPages; p++) SetNext(b * kPages + p, PFS_PAGE_NOT_USED);
        Port_Log("Controller Pak: repair: bank %d's page table and its backup are damaged: the bank is empty again", b);
    }
    SealTable();
    // A note whose pages were in such a bank can't be read or deleted any more: it goes, so the pak is whole again (its pages
    // would else be given to a new save while it still claimed them). What it had in a whole bank is free again.
    std::vector<bool> led(kAllPages, false);   // pages a note leads to
    for (int i = 0; i < kNotes; i++) {
        std::vector<int> pages;
        if (NoteEmpty(i)) continue;
        if (NotePages(i, &pages)) {
            for (int g : pages) led[g] = true;
            continue;
        }
        Port_Log("Controller Pak: repair: note %d's pages are gone: the note is erased", i);
        memset(Note(i), 0, 32);
    }
    EachDataPage([&](int g) { if (!led[g]) SetNext(g, PFS_PAGE_NOT_USED); });
    SealTable();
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
    EachDataPage([&](int g) { if ((int)pages.size() < need && Next(g) == PFS_PAGE_NOT_USED) pages.push_back(g); });
    for (size_t k = 0; k < pages.size(); k++)
        SetNext(pages[k], k + 1 < pages.size() ? Enc(pages[k + 1]) : (u16)PFS_EOF);
    SealTable();
    u8* n = Note(slot);
    memset(n, 0, 32);
    Put32(n, gameCode);
    Put16(n + 4, companyCode);
    Put16(n + 6, Enc(pages[0]));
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
        Port_Log("Controller Pak: note %d (%zu pages) erased (the previous pak is in %s)", i, pages.size(), BackupPath(gPak.path).c_str());   // K3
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
        std::filesystem::remove(path.string() + ".bak", ec);   // K3: and its backup
        std::filesystem::remove(path.string() + ".bad", ec);
        std::filesystem::remove(Port_TheatrePath(path.string()), ec);   // K4: and its Theatre list
    }
    return path.string();
}
// U28: the kept script paks (port/contpak.h), in the folder of the pak opened for the run.
bool Port_ContPakUseKept(bool fresh, std::string* why) {
    if (gPaks[PORT_PAK_NORMAL].path.empty()) {
        *why = "no pak open";
        return false;
    }
    std::filesystem::path dir = std::filesystem::path(gPaks[PORT_PAK_NORMAL].path).parent_path();
    std::string pak = (dir / "script-keep-pak-1.mpk").string();
    std::string autoPak = (dir / "script-keep-autosave-pak.mpk").string();
    if (fresh) {
        std::error_code ec;
        for (const std::string& p : {pak, autoPak}) {
            std::filesystem::remove(p, ec);
            std::filesystem::remove(p + ".bak", ec);
            std::filesystem::remove(p + ".bad", ec);
        }
        std::filesystem::remove(Port_TheatrePath(pak), ec);
    }
    int before = gSelected;
    bool ok = Port_ContPakOpen(pak, why) && Port_ContPakOpenAuto(autoPak, why);
    gSelected = before;
    Port_Log("Controller Pak: kept (%s) %s and %s", fresh ? "new" : "as left", pak.c_str(), autoPak.c_str());
    return ok;
}
// O2: the autosaves' pak, beside the player's; a script's is emptied per run as the saves' is.
std::string Port_ContPakAutoPath(const std::string& exeDir, bool script) {
    std::filesystem::path path = std::filesystem::path(exeDir) / "saves" / (script ? "script-autosave-pak.mpk" : "autosave-pak.mpk");
    if (script) {
        std::error_code ec;
        std::filesystem::remove(path, ec);
        std::filesystem::remove(path.string() + ".bak", ec);
        std::filesystem::remove(path.string() + ".bad", ec);
    }
    return path.string();
}
