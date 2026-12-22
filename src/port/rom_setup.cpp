// PORT (2026-12-22): a first start on a player's PC. See include/port/rom_setup.h.

#include "port/rom_setup.h"
#include "port/rom.h"
#include "port/port_log.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>
#include <exception>
#include <fstream>
#include <system_error>
#include <thread>
#include <utility>

namespace fs = std::filesystem;

namespace {

constexpr size_t kHeaderBytes = 64;            // an N64 ROM's header
constexpr uint64_t kLargestRom = 0x4000000;    // 64 MiB
constexpr const char* kRomName = "baserom.us.z64";

std::string Lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

// A path in words. (Before Windows 10 1903, a name outside the PC's own code page can't be one: it throws.)
std::string Words(const fs::path& p) {
    try {
        return p.string();
    } catch (const std::exception&) {
        return "the file";
    }
}

bool NamedAidyn(const std::string& name) {
    return Lower(name).find("aidyn") != std::string::npos;
}

// ".z64", ".n64" or ".v64" at the end of a name
bool NamedAsRom(const std::string& name) {
    if (name.size() < 4) return false;
    std::string end = Lower(name.substr(name.size() - 4));
    return end == ".z64" || end == ".n64" || end == ".v64";
}

bool ReadAt(std::ifstream& in, uint64_t at, size_t size, std::vector<uint8_t>* out) {
    out->resize(size);
    in.clear();
    in.seekg((std::streamoff)at);
    in.read((char*)out->data(), (std::streamsize)size);
    return (size_t)in.gcount() == size;
}

uint32_t Le16(const uint8_t* p) { return p[0] | p[1] << 8; }
uint32_t Le32(const uint8_t* p) { return Le16(p) | Le16(p + 2) << 16; }

// ---- Inflate (RFC 1951), written for this project ----
class Inflater {
public:
    Inflater(const uint8_t* in, size_t size, size_t want, std::vector<uint8_t>* out)
        : mIn(in), mSize(size), mWant(want), mOut(out) {
        mOut->resize(want);
    }
    bool Run() {
        bool ok = true, last = false;
        while (ok && !last && mAt < mWant) {
            int ends = Bits(1), type = Bits(2);
            last = ends == 1;
            ok = type == 0 ? Stored() : type == 1 ? Fixed() : type == 2 && Dynamic();
        }
        mOut->resize(mAt);
        return ok;
    }

private:
    typedef std::vector<uint16_t> Table;   // by the next 15 bits: symbol << 4 | its code's length; 0: no such code

    void Fill() {
        for (; mHave <= 48 && mPos < mSize; mHave += 8) mBits |= (uint64_t)mIn[mPos++] << mHave;
    }
    int Bits(int n) {   // (-1: the data ended)
        Fill();
        if (mHave < n) return -1;
        int v = (int)(mBits & ((1u << n) - 1));
        mBits >>= n;
        mHave -= n;
        return v;
    }
    int Symbol(const Table& t) {
        Fill();
        int entry = t[mBits & 0x7FFF], length = entry & 15;
        if (length == 0 || length > mHave) return -1;
        mBits >>= length;
        mHave -= length;
        return entry >> 4;
    }
    // The codes made from their lengths (3.2.2): counted up from the shortest, sent highest bit first
    static bool Make(const uint8_t* lengths, int n, Table* t) {
        int count[16] = {0}, next[16] = {0}, code = 0, room = 1 << 15;
        for (int i = 0; i < n; i++) count[lengths[i]]++;
        count[0] = 0;
        for (int l = 1; l < 16; l++) {
            code = (code + count[l - 1]) << 1;
            next[l] = code;
            room -= count[l] << (15 - l);
        }
        if (room < 0) return false;
        t->assign(1 << 15, 0);
        for (int i = 0; i < n; i++) {
            int l = lengths[i], turned = 0;
            if (l == 0) continue;
            for (int c = next[l]++, b = 0; b < l; b++) turned |= (c >> b & 1) << (l - 1 - b);
            for (int at = turned; at < 1 << 15; at += 1 << l) (*t)[at] = (uint16_t)(i << 4 | l);
        }
        return true;
    }
    bool Stored() {
        int skip = mHave & 7;   // (to the next whole byte)
        mBits >>= skip;
        mHave -= skip;
        int length = Bits(16), check = Bits(16);
        if (length < 0 || check < 0 || (length ^ 0xFFFF) != check) return false;
        uint8_t* o = mOut->data();
        for (; length > 0 && mAt < mWant; length--) {
            int b = Bits(8);
            if (b < 0) return false;
            o[mAt++] = (uint8_t)b;
        }
        return true;
    }
    bool Fixed() {
        uint8_t l[288], d[32];
        for (int i = 0; i < 288; i++) l[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
        std::memset(d, 5, sizeof d);
        Table lit, dist;
        return Make(l, 288, &lit) && Make(d, 32, &dist) && Codes(lit, dist);
    }
    bool Dynamic() {
        static const uint8_t kOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
        int lits = Bits(5), dists = Bits(5), lens = Bits(4);
        if (lits < 0 || dists < 0 || lens < 0) return false;
        lits += 257, dists += 1, lens += 4;
        uint8_t l[320] = {0};
        for (int i = 0; i < lens; i++) {
            int b = Bits(3);
            if (b < 0) return false;
            l[kOrder[i]] = (uint8_t)b;
        }
        Table lengths, lit, dist;
        if (lits > 286 || dists > 30 || !Make(l, 19, &lengths)) return false;
        std::memset(l, 0, sizeof l);
        for (int i = 0; i < lits + dists;) {
            int s = Symbol(lengths);
            if (s < 0) return false;
            if (s < 16) {
                l[i++] = (uint8_t)s;
                continue;
            }
            if (s == 16 && i == 0) return false;
            int again = s == 16 ? Bits(2) : s == 17 ? Bits(3) : Bits(7);
            if (again < 0) return false;
            again += s == 18 ? 11 : 3;
            if (i + again > lits + dists) return false;
            uint8_t value = s == 16 ? l[i - 1] : 0;
            for (; again > 0; again--) l[i++] = value;
        }
        return l[256] != 0 && Make(l, lits, &lit) && Make(l + lits, dists, &dist) && Codes(lit, dist);
    }
    bool Codes(const Table& lit, const Table& dist) {
        static const uint16_t kLength[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                             31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
        static const uint8_t kLengthBits[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
        static const uint16_t kDistance[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                               193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
        static const uint8_t kDistanceBits[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                                  6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
        uint8_t* o = mOut->data();
        while (mAt < mWant) {
            int s = Symbol(lit);
            if (s < 0) return false;
            if (s < 256) {
                o[mAt++] = (uint8_t)s;
                continue;
            }
            if (s == 256) return true;
            s -= 257;
            if (s >= 29) return false;
            int more = Bits(kLengthBits[s]), d = Symbol(dist);
            if (more < 0 || d < 0 || d >= 30) return false;
            int length = kLength[s] + more, rest = Bits(kDistanceBits[d]);
            if (rest < 0) return false;
            size_t back = (size_t)kDistance[d] + rest;
            if (back > mAt) return false;
            for (; length > 0 && mAt < mWant; length--, mAt++) o[mAt] = o[mAt - back];
        }
        return true;
    }

    const uint8_t* mIn;
    size_t mSize, mPos = 0, mWant, mAt = 0;
    std::vector<uint8_t>* mOut;
    uint64_t mBits = 0;
    int mHave = 0;
};

// ---- what a ROM is ----

// By its header (in .z64 order): 0x20 its name, 20 characters; 0x3B-0x3E the cartridge's code, the last letter its
// country; 0x3F its version. Right: the version only, its bytes still to be checked.
PortRomKind KindOfHeader(const std::vector<uint8_t>& h, std::string* game) {
    if (h.size() < kHeaderBytes) return PortRomKind::NotRom;
    std::string name;
    for (int i = 0x20; i < 0x34; i++) name += h[i] >= ' ' && h[i] < 0x7F ? (char)h[i] : ' ';
    while (!name.empty() && name.back() == ' ') name.pop_back();
    if (std::memcmp(&h[0x3B], "NAYE", 4) == 0)
        return h[0x3F] == 1 ? PortRomKind::Right : h[0x3F] == 0 ? PortRomKind::Us10 : PortRomKind::OtherAidyn;
    if (std::memcmp(&h[0x3B], "NAYP", 4) == 0) return PortRomKind::Europe;
    if (std::memcmp(&h[0x3B], "NAY", 3) == 0 || NamedAidyn(name)) return PortRomKind::OtherAidyn;
    *game = name;
    return PortRomKind::OtherGame;
}

// The whole ROM read or unpacked: `f`'s kind, and the image kept when it's the right one
void TakeImage(std::vector<uint8_t>&& image, PortRomFile* f) {
    const char* order = Rom::PutInOrder(image);
    if (!order) {
        f->kind = PortRomKind::NotRom;
        return;
    }
    f->order = order;
    f->kind = KindOfHeader(image, &f->game);
    if (f->kind != PortRomKind::Right) return;
    if (image.size() == Rom::kExpectedSize && Rom::Sha1Of(image.data(), image.size()) == Rom::kExpectedSha1)
        f->image = std::move(image);
    else f->kind = PortRomKind::Changed;
}

// ---- a zip ----
struct ZipFile {
    std::string name;
    uint32_t method, packed, size, at;
    bool locked;   // (a password)
};

// The N64 ROMs a zip holds, those with "aidyn" in their name first. False: not a zip this can read.
bool ZipRoms(std::ifstream& in, uint64_t bytes, std::vector<ZipFile>* roms) {
    // the end record: 22 bytes and a comment of up to 65,535 at the very end
    size_t tail = (size_t)std::min<uint64_t>(bytes, 22 + 65535);
    std::vector<uint8_t> end, dir;
    if (tail < 22 || !ReadAt(in, bytes - tail, tail, &end)) return false;
    size_t e = tail - 22;
    while (Le32(&end[e]) != 0x06054B50u || e + 22 + Le16(&end[e + 20]) > tail) {   // (not its mark inside the comment)
        if (e == 0) return false;
        e--;
    }
    uint32_t files = Le16(&end[e + 10]), dirBytes = Le32(&end[e + 12]), dirAt = Le32(&end[e + 16]);
    if ((uint64_t)dirAt + dirBytes > bytes || !ReadAt(in, dirAt, dirBytes, &dir)) return false;
    for (size_t p = 0; files > 0; files--) {
        if (p + 46 > dir.size() || Le32(&dir[p]) != 0x02014B50u) return false;
        size_t name = Le16(&dir[p + 28]), next = p + 46 + name + Le16(&dir[p + 30]) + Le16(&dir[p + 32]);
        if (next > dir.size()) return false;
        ZipFile z{std::string((const char*)&dir[p] + 46, name), Le16(&dir[p + 10]), Le32(&dir[p + 20]), Le32(&dir[p + 24]),
                  Le32(&dir[p + 42]), (dir[p + 8] & 1) != 0};
        if (NamedAsRom(z.name)) roms->push_back(z);
        p = next;
    }
    std::stable_partition(roms->begin(), roms->end(), [](const ZipFile& z) { return NamedAidyn(z.name); });
    return true;
}

// The first `want` bytes of a file in the zip
bool Unpack(std::ifstream& in, uint64_t bytes, const ZipFile& z, size_t want, std::vector<uint8_t>* out) {
    std::vector<uint8_t> head, packed;
    if (z.locked || (uint64_t)z.at + 30 > bytes || !ReadAt(in, z.at, 30, &head) || Le32(&head[0]) != 0x04034B50u) return false;
    uint64_t from = (uint64_t)z.at + 30 + Le16(&head[26]) + Le16(&head[28]);
    if (from + z.packed > bytes) return false;
    want = std::min<size_t>(want, z.size);
    if (z.method == 0) return ReadAt(in, from, std::min<size_t>(want, z.packed), out) && out->size() == want;
    if (z.method != 8) return false;
    size_t take = want < z.size ? std::min<size_t>(z.packed, 0x20000) : z.packed;   // (a header needs only the beginning)
    return ReadAt(in, from, take, &packed) && Port_Inflate(packed.data(), packed.size(), want, out) && out->size() == want;
}

void LookInZip(std::ifstream& in, uint64_t bytes, PortRomFile* f) {
    std::vector<ZipFile> roms;
    f->zipped = true;
    f->kind = PortRomKind::Packed;
    if (!ZipRoms(in, bytes, &roms)) return;
    if (roms.empty()) {
        f->kind = PortRomKind::EmptyZip;
        return;
    }
    bool said = false;   // (the first ROM that could be read: what the zip is, when none is the right one)
    for (const ZipFile& z : roms) {
        PortRomFile one;
        std::vector<uint8_t> data;
        if (z.size > kLargestRom || !Unpack(in, bytes, z, kHeaderBytes, &data)) continue;
        one.kind = Rom::PutInOrder(data) ? KindOfHeader(data, &one.game) : PortRomKind::NotRom;
        if (one.kind == PortRomKind::Right) {
            if (!Unpack(in, bytes, z, z.size, &data)) one.kind = PortRomKind::Changed;
            else TakeImage(std::move(data), &one);
        }
        if (said && one.kind != PortRomKind::Right) continue;
        said = true;
        f->kind = one.kind;
        f->game = one.game;
        f->order = one.order;
        f->image = std::move(one.image);
        if (f->kind == PortRomKind::Right) return;
    }
}

// ---- finding it ----

// The right ROM under any name in the exe's folder. None: *wrong is a file there worth telling the player about.
bool FindInFolder(const std::string& exeDir, PortRomFile* found, PortRomFile* wrong) {
    std::vector<fs::path> files;
    std::error_code ec;
    for (fs::directory_iterator it(exeDir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        std::string name = Words(it->path().filename());
        if (it->is_regular_file(e2) && (NamedAsRom(name) || Lower(Words(it->path().extension())) == ".zip")) files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());
    // (those named for the game first: the folder may be someone's whole collection)
    std::stable_partition(files.begin(), files.end(), [](const fs::path& p) { return NamedAidyn(Words(p.filename())); });
    for (const fs::path& p : files) {
        PortRomFile f = Port_RomIdentify(p);
        if (f.kind == PortRomKind::Right) {
            *found = std::move(f);
            return true;
        }
        bool aidyn = f.kind == PortRomKind::Us10 || f.kind == PortRomKind::Europe || f.kind == PortRomKind::OtherAidyn ||
                     f.kind == PortRomKind::Changed;
        if (wrong->path.empty() && (aidyn || Lower(Words(p.filename())) == kRomName)) *wrong = std::move(f);
    }
    return false;
}

// A copy kept beside the exe, so the next start finds it. Never over a file that is there: the first name not taken (any
// name does). Written as .part and renamed, so a start cut short leaves no half ROM.
void KeepCopy(const PortRomFile& f, const std::string& exeDir) {
    std::error_code ec;
    fs::path dir(exeDir), to = dir / kRomName;
    for (int n = 2; fs::exists(to, ec) && n < 100; n++) to = dir / ("aidyn-rev1-" + std::to_string(n) + ".z64");
    fs::path part = to;
    part += ".part";
    bool ok;
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out.write((const char*)f.image.data(), (std::streamsize)f.image.size());
        out.close();
        ok = !out.fail();
    }
    for (int tries = 0; ok; tries++) {   // (a virus scanner may hold the new file for a moment)
        fs::rename(part, to, ec);
        if (!ec) break;
        ok = tries < 20;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    if (!ok) fs::remove(part, ec);
    Port_Log("rom: %s %s", ok ? "a copy kept as" : "NO copy could be kept as", Words(to).c_str());
}

bool TakeRom(PortRomFile& f) {
    return Rom::Use(std::move(f.image), Words(f.path), f.order);
}

}   // namespace

std::string Port_BoxText(const std::string& text, size_t width) {
    std::string out;
    size_t line = 0;   // (where the line began in `out`)
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find_first_of(" \n", at);
        std::string word = text.substr(at, end == std::string::npos ? end : end - at);
        if (out.size() > line && out.size() - line + 1 + word.size() > width) {
            out += '\n';
            line = out.size();
        } else if (out.size() > line) {
            out += ' ';
        }
        out += word;
        if (end == std::string::npos) break;
        if (text[end] == '\n') {
            out += '\n';
            line = out.size();
        }
        at = end + 1;
    }
    return out;
}

bool Port_Inflate(const uint8_t* in, size_t size, size_t want, std::vector<uint8_t>* out) {
    return Inflater(in, size, want, out).Run();
}

PortRomFile Port_RomIdentify(const fs::path& file) {
    PortRomFile f;
    f.path = file;
    std::error_code ec;
    uint64_t bytes = fs::file_size(file, ec);
    if (ec) return f;
    std::ifstream in(file, std::ios::binary);
    std::vector<uint8_t> data;
    if (!in || !ReadAt(in, 0, (size_t)std::min<uint64_t>(bytes, kHeaderBytes), &data)) return f;
    f.kind = PortRomKind::NotRom;
    if (data.size() < 4) return f;
    if (std::memcmp(data.data(), "PK\3\4", 4) == 0 || std::memcmp(data.data(), "PK\5\6", 4) == 0) {
        LookInZip(in, bytes, &f);
        return f;
    }
    if (std::memcmp(data.data(), "7z\xBC\xAF", 4) == 0 || std::memcmp(data.data(), "Rar!", 4) == 0) {
        f.kind = PortRomKind::Packed;
        return f;
    }
    if (!Rom::PutInOrder(data)) return f;
    f.kind = KindOfHeader(data, &f.game);
    if (f.kind != PortRomKind::Right) return f;
    f.kind = PortRomKind::Changed;
    if (bytes > kLargestRom) return f;
    if (!ReadAt(in, 0, (size_t)bytes, &data)) f.kind = PortRomKind::Unreadable;
    else TakeImage(std::move(data), &f);
    return f;
}

std::string Port_RomExplain(const PortRomFile& f) {
    const std::string name = Words(f.path.filename());
    const std::string needs = " Ship Of Amann needs the US version 1.1, often labelled \"Rev 1\".";
    const std::string look = " Look for a file ending in .z64, .n64 or .v64, or a .zip with one in it.";
    switch (f.kind) {
        case PortRomKind::Right: return name + " is the right ROM.";
        case PortRomKind::Us10: return name + " is the US version 1.0, the first release." + needs;
        case PortRomKind::Europe: return name + " is the European version." + needs;
        case PortRomKind::OtherAidyn: return name + " is another version of Aidyn Chronicles." + needs;
        case PortRomKind::Changed:
            return name + " is the US version 1.1, but the file has been changed or is damaged. Ship Of Amann needs an unchanged copy.";
        case PortRomKind::OtherGame:
            return name + " is another game" + (f.game.empty() ? "" : " (" + f.game + ")") +
                   ". Ship Of Amann needs Aidyn Chronicles: The First Mage, the US version 1.1, often labelled \"Rev 1\".";
        case PortRomKind::NotRom: return name + " isn't an N64 ROM." + look;
        case PortRomKind::Packed: return name + " is packed in a way the game can't open. Unpack it first, then choose the ROM that was in it.";
        case PortRomKind::EmptyZip: return "There's no N64 ROM in " + name + "." + look;
        case PortRomKind::Unreadable: break;
    }
    return name + " couldn't be read.";
}

bool Port_RomFind(const std::string& explicitPath, const std::string& exeDir, const fs::path& chosen, const PortRomAsk* ask,
                  std::string* error) {
    if (!explicitPath.empty()) {   // --rom
        PortRomFile f = Port_RomIdentify(explicitPath);
        if (f.kind == PortRomKind::Right && TakeRom(f)) return true;
        *error = f.kind == PortRomKind::Unreadable ? "No ROM at " + explicitPath + "." : Port_RomExplain(f);
        return false;
    }
    std::string why;
    if (Rom::Load("", exeDir, &why)) return true;
    PortRomFile found, wrong;
    if (FindInFolder(exeDir, &found, &wrong)) {
        Port_Log("rom: %s is the ROM%s", Words(found.path).c_str(), found.zipped ? " (in a zip)" : "");
        if (found.zipped) KeepCopy(found, exeDir);   // (so the next start needn't unpack it)
        return TakeRom(found);
    }
    Port_Log("rom: %s", why.c_str());
    const std::string again = "\n\nChoose the right file. The game keeps a copy in its own folder, so it only asks once.";
    std::string text = "Ship Of Amann needs your own copy of the game.\n\nChoose your ROM of Aidyn Chronicles: The First Mage. It has "
                       "to be the US version 1.1, often labelled \"Rev 1\", as a .z64, .n64, .v64 or .zip file.\n\n"
                       "The game keeps a copy in its own folder, so it only asks once.";
    fs::path next = chosen;   // (dropped on the exe: chosen already)
    if (next.empty() && !wrong.path.empty()) text = Port_RomExplain(wrong) + again;
    if (!ask) {
        *error = "No ROM found. Put your ROM of Aidyn Chronicles: The First Mage (the US version 1.1, often labelled \"Rev 1\") in "
                 "the game's folder. Any file name will do.";
        if (!wrong.path.empty()) *error += "\n\n" + Port_RomExplain(wrong);
        return false;
    }
    for (;;) {
        if (next.empty()) {
            if (!ask->box(text)) {
                Port_Log("rom: none, and none chosen");
                error->clear();
                return false;
            }
            next = ask->pick();
            if (next.empty()) continue;   // (the picker closed: the box again)
        }
        PortRomFile f = Port_RomIdentify(next);
        Port_Log("rom: chosen: %s", Port_RomExplain(f).c_str());
        if (f.kind == PortRomKind::Right) {
            KeepCopy(f, exeDir);
            return TakeRom(f);
        }
        text = Port_RomExplain(f) + again;
        next.clear();
    }
}

bool Port_GameFolderReady(const std::string& exeDir, std::string* why) {
    std::error_code ec;
    fs::path dir(exeDir);
    if (!fs::exists(dir / "f3d.o2r", ec)) {
        *why = "Some of the game's files are missing: f3d.o2r isn't beside ship-of-amann.exe.\n\nIf you started the game from "
               "inside the zip, unzip the whole folder first, then start it from there.";
        return false;
    }
    for (const char* name : {"write-test-1.tmp", "write-test-2.tmp", "write-test-3.tmp"}) {   // (one may be held from the last start)
        std::ofstream out(dir / name, std::ios::binary | std::ios::trunc);
        out << "ship-of-amann";
        out.close();
        bool ok = !out.fail();
        fs::remove(dir / name, ec);
        if (ok) return true;
    }
    *why = "The game can't write to its own folder, so it couldn't save your progress:\n\n" + exeDir +
           "\n\nMove the whole folder somewhere else, such as Documents (not Program Files), and start it from there. If it's "
           "there already, your antivirus may be blocking the game.";
    return false;
}
