// A first start's checks. See port/check_setup.h.

#include "check_setup.h"
#include "check_report.h"
#include "port/rom.h"
#include "port/rom_setup.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <thread>
#include <vector>

using namespace CheckReport;
namespace fs = std::filesystem;

namespace {

typedef std::vector<uint8_t> Bytes;

void Write(const fs::path& p, const Bytes& b) {
    std::ofstream(p, std::ios::binary | std::ios::trunc).write((const char*)b.data(), (std::streamsize)b.size());
}
Bytes Text(const char* s) { return Bytes(s, s + strlen(s)); }
// Moved or removed (on Windows a virus scanner may hold a new file for a moment)
template <typename F> void Retry(F&& body) {
    std::error_code ec;
    for (int tries = 0; body(ec), ec && tries < 40; tries++) std::this_thread::sleep_for(std::chrono::milliseconds(50));
}
void Move(const fs::path& from, const fs::path& to) {
    Retry([&](std::error_code& ec) { fs::rename(from, to, ec); });
}
void Remove(const fs::path& p) {   // (a folder: with what is in it)
    Retry([&](std::error_code& ec) { fs::remove_all(p, ec); });
}

// ---- packed data ----

// Words picked by a small generator: something to pack
Bytes Pattern(size_t n) {
    static const char* const kWords[8] = {"Alaron", " and ", "Brenna", "the First Mage", "Gwernia", ", ", "Oriana", "\n"};
    Bytes out;
    for (uint32_t x = 1; out.size() < n;) {
        x = (x * 1103515245u + 12345u) & 0x7FFFFFFFu;
        for (const char* w = kWords[x >> 16 & 7]; *w; w++) out.push_back((uint8_t)*w);
        if ((x >> 20 & 15) == 0) out.push_back((uint8_t)(x >> 8));
    }
    out.resize(n);
    return out;
}
// Pattern(900) and Pattern(120), packed by zlib with codes of its own and with the fixed ones
const uint8_t kDynamic[233] = {
    133, 82, 193, 13, 194, 48, 12, 252, 34, 11, 6, 224, 231, 1, 188, 1, 47, 120, 192, 11,
    117, 134, 72, 68, 80, 9, 5, 41, 84, 98, 5, 182, 96, 13, 54, 225, 213, 41, 88, 0,
    148, 75, 132, 211, 90, 244, 99, 199, 78, 124, 62, 159, 211, 196, 214, 5, 215, 36, 203, 46,
    28, 184, 59, 121, 222, 182, 241, 218, 241, 222, 29, 253, 191, 104, 19, 125, 8, 174, 206, 237,
    110, 62, 134, 54, 227, 9, 83, 142, 179, 75, 13, 40, 217, 30, 174, 81, 237, 129, 71, 15,
    34, 196, 120, 129, 236, 250, 236, 226, 37, 104, 24, 228, 241, 114, 154, 165, 112, 42, 170, 96,
    178, 251, 178, 164, 194, 215, 42, 133, 125, 141, 235, 173, 199, 122, 30, 240, 199, 204, 165, 133,
    197, 23, 160, 194, 194, 139, 49, 8, 50, 149, 172, 176, 90, 11, 201, 58, 146, 218, 35, 80,
    97, 235, 126, 164, 238, 133, 239, 229, 144, 178, 79, 115, 54, 97, 107, 215, 40, 84, 203, 176,
    133, 7, 167, 57, 149, 88, 207, 56, 155, 64, 76, 199, 85, 53, 176, 254, 15, 233, 186, 202,
    151, 69, 170, 207, 69, 90, 149, 66, 199, 248, 85, 82, 111, 151, 180, 192, 67, 57, 52, 252,
    82, 113, 129, 180, 239, 129, 222, 102, 245, 111, 235, 242, 1,
};
const uint8_t kFixed[59] = {
    243, 47, 202, 76, 204, 75, 244, 7, 147, 10, 137, 121, 41, 10, 37, 25, 169, 10, 110, 153,
    69, 197, 37, 10, 190, 137, 233, 169, 248, 120, 78, 69, 169, 121, 121, 137, 168, 98, 238, 229,
    169, 69, 121, 153, 80, 243, 116, 20, 184, 160, 124, 40, 5, 182, 128, 11, 76, 2, 0,
};

void CheckInflate() {
    Bytes out;
    bool ok = Port_Inflate(kDynamic, sizeof kDynamic, 900, &out) && out == Pattern(900);
    Bytes part;
    ok = ok && Port_Inflate(kDynamic, sizeof kDynamic, 64, &part) && part == Pattern(64);   // (a ROM's header only)
    ok = ok && Port_Inflate(kFixed, sizeof kFixed, 120, &out) && out == Pattern(120);
    Check(ok, "unpacking: zlib's own codes (900 bytes, and the first 64), the fixed ones (120)");
    // cut short, or a bit changed: refused, or something else comes out (the last two bytes only say that it ends)
    const size_t matter = sizeof kDynamic - 2;
    size_t cut = 0, changed = 0;
    for (size_t n = 0; n < matter; n++) {
        cut += !Port_Inflate(kDynamic, n, 900, &out);
        Bytes bad(kDynamic, kDynamic + sizeof kDynamic);
        bad[n] ^= 0x10;
        changed += !Port_Inflate(bad.data(), bad.size(), 900, &out) || out != Pattern(900);
    }
    Check(cut == matter && changed == matter, "damaged data: cut short at each byte, refused %zu of %zu times; a bit changed in each "
          "byte, not taken as good %zu times", cut, matter, changed);
}

// ---- files made for the checks ----

// A file as deflate's stored blocks (packed as far as a zip can tell: method 8)
Bytes Deflated(const Bytes& b) {
    Bytes out;
    for (size_t at = 0; at < b.size() || at == 0;) {
        size_t n = std::min<size_t>(b.size() - at, 0xFFFF);
        out.push_back(at + n == b.size());
        for (int v : {(int)n, (int)n ^ 0xFFFF}) {
            out.push_back((uint8_t)v);
            out.push_back((uint8_t)(v >> 8));
        }
        out.insert(out.end(), b.begin() + at, b.begin() + at + n);
        at += n;
        if (n == 0) break;
    }
    return out;
}
struct Zipped {
    const char* name;
    const Bytes* data;
    int method;   // 0 stored, 8 deflated; another: stored, but said to be packed that way
};
Bytes Zip(const std::vector<Zipped>& files) {
    Bytes out, dir;
    auto put = [](Bytes& b, uint32_t v, int bytes) {
        for (int i = 0; i < bytes; i++) b.push_back((uint8_t)(v >> 8 * i));
    };
    for (const Zipped& f : files) {
        Bytes packed = f.method == 8 ? Deflated(*f.data) : *f.data;
        uint32_t at = (uint32_t)out.size(), name = (uint32_t)strlen(f.name);
        put(out, 0x04034B50, 4);
        put(dir, 0x02014B50, 4);
        put(dir, 20, 2);
        for (Bytes* b : {&out, &dir}) {   // (the part both headers have; no CRC: it isn't looked at)
            put(*b, 20, 2), put(*b, 0, 2), put(*b, f.method, 2), put(*b, 0, 4), put(*b, 0, 4);
            put(*b, (uint32_t)packed.size(), 4), put(*b, (uint32_t)f.data->size(), 4), put(*b, name, 2), put(*b, 0, 2);
        }
        put(dir, 0, 4), put(dir, 0, 4), put(dir, 0, 2), put(dir, at, 4);
        dir.insert(dir.end(), f.name, f.name + name);
        out.insert(out.end(), f.name, f.name + name);
        out.insert(out.end(), packed.begin(), packed.end());
    }
    uint32_t dirAt = (uint32_t)out.size();
    out.insert(out.end(), dir.begin(), dir.end());
    put(out, 0x06054B50, 4), put(out, 0, 4), put(out, (uint32_t)files.size(), 2), put(out, (uint32_t)files.size(), 2);
    put(out, (uint32_t)dir.size(), 4), put(out, dirAt, 4), put(out, 0, 2);
    return out;
}

// The loaded ROM, its first bytes with another code and version, and other shapes of it
Bytes Whole() { return Bytes(Rom::Data(), Rom::Data() + Rom::Size()); }
Bytes Header(const char* code, uint8_t version, const char* name = nullptr) {
    Bytes b(Rom::Data(), Rom::Data() + 4096);
    memcpy(&b[0x3B], code, 4);
    b[0x3F] = version;
    if (name) snprintf((char*)&b[0x20], 21, "%-20s", name);
    return b;
}
Bytes Turned(Bytes b, int by) {   // by 2: .v64; by 4: .n64
    for (size_t i = 0; i + by <= b.size(); i += by) std::reverse(b.begin() + i, b.begin() + i + by);
    return b;
}

// ---- what a file is ----

void CheckKinds(const fs::path& dir) {
    typedef PortRomKind K;
    const Bytes rom = Whole(), us10 = Header("NAYE", 0), europe = Header("NAYP", 0), mario = Header("NSME", 0, "SUPER MARIO 64");
    Bytes cut(rom.begin(), rom.begin() + 0x100000), changed = rom, archive7 = Text("7z\xBC\xAF\x27\x1C and more"), readme = Text("read me");
    changed[changed.size() - 5] ^= 1;
    struct {
        const char* name;
        Bytes data;
        K kind;
        const char* says;   // (in the sentence for the player)
    } const files[] = {
        {"Aidyn Chronicles - The First Mage (USA) (Rev 1).z64", rom, K::Right, "is the right ROM"},
        {"aidyn.v64", Turned(rom, 2), K::Right, "is the right ROM"},
        {"AIDYN.N64", Turned(rom, 4), K::Right, "is the right ROM"},
        {"stored.zip", Zip({{"readme.txt", &readme, 0}, {"a/Aidyn (U) (V1.1).z64", &rom, 0}}), K::Right, "is the right ROM"},
        {"packed.zip", Zip({{"mario.z64", &mario, 8}, {"aidyn-10.z64", &us10, 8}, {"x.z64", &rom, 8}}), K::Right, "is the right ROM"},
        {"us10.z64", us10, K::Us10, "is the US version 1.0"},
        {"us10.v64", Turned(us10, 2), K::Us10, "is the US version 1.0"},
        {"us10.zip", Zip({{"mario.z64", &mario, 8}, {"Aidyn.z64", &us10, 8}}), K::Us10, "is the US version 1.0"},
        {"europe.z64", europe, K::Europe, "is the European version"},
        {"us12.z64", Header("NAYE", 2), K::OtherAidyn, "is another version of Aidyn"},
        {"cut.z64", cut, K::Changed, "has been changed or is damaged"},
        {"changed.z64", changed, K::Changed, "has been changed or is damaged"},
        {"mario.z64", mario, K::OtherGame, "is another game (SUPER MARIO 64)"},
        {"picture.z64", Text("GIF89a, by its first bytes, and long enough to have a header's 64 bytes in it"), K::NotRom, "isn't an N64 ROM"},
        {"empty.z64", {}, K::NotRom, "isn't an N64 ROM"},
        {"aidyn.7z", archive7, K::Packed, "Unpack it first"},
        {"aidyn.rar", Text("Rar!\x1A\x07 and more"), K::Packed, "Unpack it first"},
        {"lzma.zip", Zip({{"aidyn.z64", &us10, 14}}), K::Packed, "Unpack it first"},
        {"other.zip", Zip({{"readme.txt", &readme, 8}}), K::EmptyZip, "no N64 ROM in other.zip"},
    };
    int right = 0;
    for (const auto& f : files) {
        Write(dir / f.name, f.data);
        PortRomFile got = Port_RomIdentify(dir / f.name);
        std::string says = Port_RomExplain(got);
        bool ok = got.kind == f.kind && says.find(f.says) != std::string::npos && says.find(f.name) != std::string::npos &&
                  (got.kind == K::Right ? got.image == rom : got.image.empty());
        if (ok) right++;
        else Check(false, "%s: kind %d (expected %d): %s", f.name, (int)got.kind, (int)f.kind, says.c_str());
        Remove(dir / f.name);
    }
    Check(right == (int)std::size(files), "%d of %d files told apart: the ROM by any name, in any order and in zips; the versions "
          "that won't do; other games and files", right, (int)std::size(files));
    PortRomFile none = Port_RomIdentify(dir / "nothing.z64"), folder = Port_RomIdentify(dir);
    Check(none.kind == K::Unreadable && folder.kind == K::Unreadable, "a file that isn't there, and a folder: couldn't be read");
}

// ---- finding it ----

void CheckFinding(const fs::path& game, const fs::path& other) {
    const std::string dir = game.string();
    const Bytes rom = Whole(), us10 = Header("NAYE", 0), mario = Header("NSME", 0, "SUPER MARIO 64");
    std::string error;
    std::error_code ec;
    std::vector<std::string> boxes;      // what the player was shown
    std::vector<fs::path> picks;         // what they choose, in turn (empty: the picker closed); after them, Quit
    size_t next = 0;
    const PortRomAsk player{[&](const std::string& text) { return boxes.push_back(text), next < picks.size(); },
                            [&] { return picks[next++]; }};
    auto find = [&](const PortRomAsk* ask, const fs::path& dropped = {}) {
        boxes.clear();
        next = 0;
        return Port_RomFind("", dir, dropped, ask, &error);
    };
    auto says = [](const std::string& text, const char* what) { return text.find(what) != std::string::npos; };
    const fs::path kept = game / "baserom.us.z64";

    bool ok = !find(nullptr) && says(error, "No ROM found") && says(error, "Any file name will do");
    Write(game / "mario.z64", mario);
    ok = ok && !find(nullptr) && !says(error, "mario");
    Write(game / "Aidyn (U) (V1.0).z64", us10);
    ok = ok && !find(nullptr) && says(error, "Aidyn (U) (V1.0).z64 is the US version 1.0");
    Check(ok, "none in the folder, no one to ask: an error, with the first US version there named (not another game)");

    picks = {};
    ok = !find(&player) && error.empty() && boxes.size() == 1 && says(boxes[0], "is the US version 1.0");
    Check(ok, "the player asked, the wrong version there named, and Quit chosen: out with no error box");

    Write(other / "mine.zip", Zip({{"Aidyn.v64", &rom, 8}}));
    picks = {"", other / "nothing.z64", game / "mario.z64", other / "mine.zip"};
    ok = find(&player) && boxes.size() == 4 && says(boxes[1], "V1.0") && says(boxes[2], "couldn't be read") &&
         says(boxes[3], "another game (SUPER MARIO 64)") && fs::file_size(kept, ec) == Rom::kExpectedSize && !fs::exists(other / "baserom.us.z64", ec);
    Check(ok, "the picker closed, a wrong file, another game, then the ROM in a zip: %zu boxes, each saying why; a copy kept", boxes.size());
    ok = find(nullptr) && fs::path(Rom::Path()) == kept;
    Check(ok, "the next start finds the copy without asking (%s)", fs::path(Rom::Path()).filename().string().c_str());

    Move(kept, game / "whatever I called it.Z64");
    ok = find(&player) && boxes.empty() && says(Rom::Path(), "whatever I called it.Z64") && !fs::exists(kept, ec);
    Check(ok, "the ROM in the folder under any name: used where it is, nothing asked");
    Move(game / "whatever I called it.Z64", other / "dropped.z64");
    ok = find(&player, other / "dropped.z64") && boxes.empty() && fs::exists(kept, ec);
    Check(ok, "a ROM dropped on the exe: taken, a copy kept, nothing asked");

    // a wrong baserom.us.z64: never written over; the ROM chosen is kept under another name, and found from then on
    Remove(game / "Aidyn (U) (V1.0).z64");
    Write(kept, us10);
    picks = {other / "dropped.z64"};
    ok = find(&player) && boxes.size() == 1 && says(boxes[0], "baserom.us.z64 is the US version 1.0") && fs::file_size(kept, ec) == us10.size();
    ok = ok && find(&player) && boxes.empty() && says(Rom::Path(), "aidyn-rev1-2.z64");
    Check(ok, "a wrong baserom.us.z64: named, left alone, and the ROM chosen kept beside it (%s)",
          fs::path(Rom::Path()).filename().string().c_str());
    Remove(game / "aidyn-rev1-2.z64");
    Remove(kept);
    Move(other / "mine.zip", game / "mine.zip");
    ok = find(&player) && boxes.empty() && fs::file_size(kept, ec) == Rom::kExpectedSize;
    Check(ok, "a zip in the folder with the ROM in it: unpacked beside the exe, nothing asked");
    ok = !Port_RomFind((game / "mario.z64").string(), dir, {}, &player, &error) && says(error, "another game") &&
         !Port_RomFind("nowhere.z64", dir, {}, &player, &error) && error == "No ROM at nowhere.z64." && boxes.empty();
    Check(ok, "--rom with a wrong file, or none: an error, nothing asked");
}

void CheckFolder(const fs::path& game) {
    std::string why;
    bool ok = !Port_GameFolderReady(game.string(), &why) && why.find("unzip the whole folder first") != std::string::npos;
    Write(game / "f3d.o2r", Text("PK"));
    ok = ok && Port_GameFolderReady(game.string(), &why) && !fs::exists(game / "write-test-1.tmp");
    // (folders in the way of the files it tries to write)
    for (const char* name : {"write-test-1.tmp", "write-test-2.tmp"}) fs::create_directories(game / name / "in the way");
    ok = ok && Port_GameFolderReady(game.string(), &why);
    fs::create_directories(game / "write-test-3.tmp" / "in the way");
    ok = ok && !Port_GameFolderReady(game.string(), &why) && why.find("can't write to its own folder") != std::string::npos;
    Check(ok, "the game's folder: without f3d.o2r (started from inside the zip), as it should be, and one it can't write to");

    std::string text = "Ship Of Amann needs your own copy of the game.\n\nChoose your ROM of Aidyn Chronicles: The First Mage for "
                       "the N64: the US version 1.1.\n" + std::string(90, 'x') + " and on";
    std::string box = Port_BoxText(text);
    size_t longest = 0, line = 0;
    for (char c : box) {
        line = c == '\n' ? 0 : line + 1;
        if (c != 'x' && line > longest) longest = line;
    }
    ok = longest <= 72 && box.find("game.\n\nChoose") != std::string::npos && box.find("x\nand on") != std::string::npos;
    for (std::string* s : {&text, &box}) std::replace(s->begin(), s->end(), '\n', ' ');
    Check(ok && box == text, "a box's text: lines of at most 72 characters (%zu), a longer word on its own, nothing lost", longest);
}

}   // namespace

void CheckSetup(const std::string& exeDir) {
    Section("a first start (rom_setup)");
    CheckInflate();
    // Four folders deep, with the working folder in it: baserom.us.z64 is looked for in three folders above the game's and
    // in the working folder too, and the real one must not be found
    std::error_code ec;
    const fs::path here = fs::current_path(ec), rom = fs::absolute(Rom::Path());
    const fs::path base = fs::absolute(exeDir) / "logs" / "rom-setup", other = base / "other", game = base / "a" / "b" / "c" / "game";
    Remove(base);
    try {
        fs::create_directories(game);
        fs::create_directories(other);
        fs::current_path(game);
        CheckKinds(other);
        CheckFinding(game, other);
        CheckFolder(game);
    } catch (const std::exception& e) {   // (a disk that is full, a folder it can't write to)
        Check(false, "the check stopped: %s", e.what());
    }
    fs::current_path(here, ec);
    Remove(base);
    std::string error;
    bool back = Port_RomFind(rom.string(), "", {}, nullptr, &error);
    Check(back && !fs::exists(base, ec), "the check's files cleared away, the ROM as it was%s", error.c_str());
}
