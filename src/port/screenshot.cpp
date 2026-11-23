// PORT: screenshots of the game's picture (stage A5 G4): see port/screenshot.h.

#include "port/screenshot.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>
#include "port/port_log.h"

namespace {

std::string sFolder = "screens";
bool sAvailable = false;
bool sPending = false;
std::string sName;
std::string sLastSamples;   // the last shot's 64x48 samples
constexpr u32 kSampleW = 64, kSampleH = 48;

std::string CleanName(const std::string& name) {
    std::string out;
    for (char c : name)
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_')
            out += c;
    return out;
}

std::string TimeName() {
    static std::string lastBase;
    static int sameSecond = 0;
    std::time_t t = std::time(nullptr);
    std::tm* tm = std::localtime(&t);
    char base[48];
    snprintf(base, sizeof(base), "shot-%04d%02d%02d-%02d%02d%02d", tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
             tm->tm_hour, tm->tm_min, tm->tm_sec);
    if (lastBase == base) return std::string(base) + "-" + std::to_string(++sameSecond);
    lastBase = base;
    sameSecond = 0;
    return base;
}

// ---- PNG ----
u32 Crc32(const u8* data, size_t n, u32 crc = 0) {
    static u32 table[256];
    static bool made = false;
    if (!made) {
        for (u32 i = 0; i < 256; i++) {
            u32 c = i;
            for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        made = true;
    }
    crc = ~crc;
    for (size_t i = 0; i < n; i++) crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

void Put32(std::vector<u8>& out, u32 v) {
    out.push_back((u8)(v >> 24));
    out.push_back((u8)(v >> 16));
    out.push_back((u8)(v >> 8));
    out.push_back((u8)v);
}

void Chunk(std::vector<u8>& out, const char* type, const std::vector<u8>& data) {
    Put32(out, (u32)data.size());
    size_t start = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), data.begin(), data.end());
    Put32(out, Crc32(&out[start], out.size() - start));
}

} // namespace

bool Port_WritePng(const std::string& path, const u8* rgb, u32 width, u32 height) {
    std::vector<u8> png = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    std::vector<u8> ihdr;
    Put32(ihdr, width);
    Put32(ihdr, height);
    ihdr.insert(ihdr.end(), { 8, 2, 0, 0, 0 });   // 8 bits, RGB, deflate, no filter method, no interlace
    Chunk(png, "IHDR", ihdr);
    // the image data: each row is a filter byte (0: none) and its pixels, in stored (uncompressed) deflate blocks
    std::vector<u8> raw;
    raw.reserve((size_t)(width * 3 + 1) * height);
    for (u32 y = 0; y < height; y++) {
        raw.push_back(0);
        raw.insert(raw.end(), rgb + (size_t)y * width * 3, rgb + (size_t)(y + 1) * width * 3);
    }
    std::vector<u8> z = { 0x78, 0x01 };
    size_t pos = 0;
    do {
        size_t n = raw.size() - pos < 65535 ? raw.size() - pos : 65535;
        z.push_back(pos + n == raw.size() ? 1 : 0);   // the last block?
        z.push_back((u8)n);
        z.push_back((u8)(n >> 8));
        z.push_back((u8)~n);
        z.push_back((u8)(~n >> 8));
        z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
        pos += n;
    } while (pos < raw.size());
    u32 a = 1, b = 0;   // Adler-32 of the raw data
    for (u8 c : raw) {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    Put32(z, (b << 16) | a);
    Chunk(png, "IDAT", z);
    Chunk(png, "IEND", {});
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(png.data(), 1, png.size(), f) == png.size();
    ok = (fclose(f) == 0) && ok;
    return ok;
}

bool Port_ReadPng(const std::string& path, std::vector<u8>* rgb, u32* width, u32* height) {
    std::ifstream f(path, std::ios::binary);
    std::vector<u8> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    static const u8 kSig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    if (d.size() < 8 + 25 || memcmp(d.data(), kSig, 8) != 0) return false;
    auto be32 = [&](size_t at) { return ((u32)d[at] << 24) | ((u32)d[at + 1] << 16) | ((u32)d[at + 2] << 8) | d[at + 3]; };
    std::vector<u8> z;
    u32 w = 0, h = 0;
    for (size_t at = 8; at + 12 <= d.size();) {
        u32 len = be32(at);
        if (at + 12 + (size_t)len > d.size()) return false;
        if (memcmp(&d[at + 4], "IHDR", 4) == 0) {
            if (len != 13 || d[at + 16] != 8 || d[at + 17] != 2 || d[at + 20] != 0) return false;   // 8-bit RGB, not interlaced
            w = be32(at + 8);
            h = be32(at + 12);
        } else if (memcmp(&d[at + 4], "IDAT", 4) == 0) z.insert(z.end(), d.begin() + at + 8, d.begin() + at + 8 + len);
        at += 12 + (size_t)len;
    }
    if (!w || !h || w > 16384 || h > 16384 || z.size() < 6) return false;
    std::vector<u8> raw;   // the stored blocks, one after another (a compressed block: not ours)
    for (size_t at = 2; at + 5 <= z.size();) {
        u8 head = z[at];
        if (head & 6) return false;
        size_t n = z[at + 1] | ((size_t)z[at + 2] << 8);
        if (at + 5 + n > z.size()) return false;
        raw.insert(raw.end(), z.begin() + at + 5, z.begin() + at + 5 + n);
        at += 5 + n;
        if (head & 1) break;
    }
    if (raw.size() != ((size_t)w * 3 + 1) * h) return false;
    rgb->resize((size_t)w * h * 3);
    for (u32 y = 0; y < h; y++) {
        const u8* row = &raw[(size_t)y * (w * 3 + 1)];
        if (row[0] != 0) return false;   // (a filtered row: not ours)
        memcpy(&(*rgb)[(size_t)y * w * 3], row + 1, (size_t)w * 3);
    }
    *width = w;
    *height = h;
    return true;
}

Port_ImageCompare Port_CompareImages(const u8* a, u32 aw, u32 ah, const u8* b, u32 bw, u32 bh, std::vector<u8>* diffRgb) {
    Port_ImageCompare r;
    if (aw != bw || ah != bh || !aw || !ah) {
        r.sameSize = false;
        r.changed = true;
        r.percent = 100.0f;
        r.worst = 255;
        return r;
    }
    const int kTolerance = 12;           // (one step of the 5-bit read-back is 8)
    const float kPercent = 0.05f;        // of the pixels
    size_t n = (size_t)aw * ah, changed = 0;
    if (diffRgb) diffRgb->resize(n * 3);
    for (size_t i = 0; i < n; i++) {
        int worst = 0;
        for (int c = 0; c < 3; c++) {
            int d = abs((int)a[i * 3 + c] - (int)b[i * 3 + c]);
            if (d > worst) worst = d;
        }
        if (worst > r.worst) r.worst = worst;
        bool differs = worst > kTolerance;
        if (differs) changed++;
        if (diffRgb) {   // the new picture dimmed to a third; a changed pixel red
            (*diffRgb)[i * 3 + 0] = differs ? 255 : (u8)(b[i * 3 + 0] / 3);
            (*diffRgb)[i * 3 + 1] = differs ? 0 : (u8)(b[i * 3 + 1] / 3);
            (*diffRgb)[i * 3 + 2] = differs ? 0 : (u8)(b[i * 3 + 2] / 3);
        }
    }
    r.percent = 100.0f * changed / n;
    r.changed = r.percent > kPercent;
    return r;
}

namespace {
int sChangedCount = 0;
// compare.txt: name -> its line's rest ("same 0.000 0 1920x1080"), read, one name set, written again
void SetCompareLine(const std::string& name, const std::string& line) {
    std::filesystem::path file = std::filesystem::path(sFolder) / "compare.txt";
    std::map<std::string, std::string> lines;
    std::ifstream in(file);
    std::string row;
    while (std::getline(in, row)) {
        std::istringstream w(row);
        std::string status, n;
        if (row.empty() || row[0] == '#' || !(w >> status >> n)) continue;
        lines[n] = row;
    }
    in.close();
    if (line.empty()) lines.erase(name);
    else lines[name] = line;
    std::ofstream out(file, std::ios::trunc);
    out << "# The scripts' screenshots against their approved copies (docs/SCREENSHOTS.md): status name percent worst size\n";
    for (auto& [n, l] : lines) out << l << "\n";
}
// A named shot just written: compared with its approved copy.
void CompareShot(const std::string& name, const u8* rgb, u32 width, u32 height) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path approved = fs::path(sFolder) / "approved" / (name + ".png");
    fs::path diffFile = fs::path(sFolder) / "changed" / (name + ".png");
    char line[160];
    std::vector<u8> old, diff;
    u32 ow = 0, oh = 0;
    if (!fs::exists(approved, ec)) {
        snprintf(line, sizeof line, "new %s 0.000 0 %ux%u", name.c_str(), width, height);
        SetCompareLine(name, line);
        Port_Log("screenshot %s: no approved copy yet (ship-of-amann --approve-screens %s)", name.c_str(), name.c_str());
        return;
    }
    if (!Port_ReadPng(approved.string(), &old, &ow, &oh)) {
        Port_Log("screenshot %s: the approved copy can't be read (%s)", name.c_str(), approved.string().c_str());
        return;
    }
    Port_ImageCompare r = Port_CompareImages(old.data(), ow, oh, rgb, width, height, &diff);
    snprintf(line, sizeof line, "%s %s %.3f %d %ux%u", !r.sameSize ? "size" : r.changed ? "CHANGED" : "same", name.c_str(),
             r.percent, r.worst, width, height);
    SetCompareLine(name, line);
    if (!r.changed) {
        fs::remove(diffFile, ec);
        Port_Log("screenshot %s: the same as its approved copy (%.3f%% of the pixels differ, at most by %d)", name.c_str(), r.percent, r.worst);
        return;
    }
    sChangedCount++;
    if (!r.sameSize) {
        Port_Log("screenshot %s: CHANGED from its approved copy: %ux%u, the approved one is %ux%u (another window size: approve again)",
                 name.c_str(), width, height, ow, oh);
        return;
    }
    fs::create_directories(diffFile.parent_path(), ec);
    Port_WritePng(diffFile.string(), diff.data(), width, height);
    Port_Log("screenshot %s: CHANGED from its approved copy: %.2f%% of the picture (at most by %d); the difference: %s", name.c_str(),
             r.percent, r.worst, diffFile.string().c_str());
}
} // namespace

int Port_ScreenshotChanged() { return sChangedCount; }

int Port_ScreenshotApprove(const std::vector<std::string>& names, std::string* why) {
    namespace fs = std::filesystem;
    std::error_code ec;
    std::vector<std::string> list;
    bool all = names.size() == 1 && names[0] == "all";
    if (all) {   // every shot the compare list knows
        std::ifstream in(fs::path(sFolder) / "compare.txt");
        std::string row;
        while (std::getline(in, row)) {
            std::istringstream w(row);
            std::string status, n;
            if (!row.empty() && row[0] != '#' && (w >> status >> n)) list.push_back(n);
        }
    } else list = names;
    int done = 0;
    fs::create_directories(fs::path(sFolder) / "approved", ec);
    for (const std::string& raw : list) {
        std::string name = CleanName(raw);
        fs::path shot = fs::path(sFolder) / (name + ".png");
        std::vector<u8> rgb;
        u32 w = 0, h = 0;
        if (name.empty() || !Port_ReadPng(shot.string(), &rgb, &w, &h)) {
            if (why) *why += (why->empty() ? "" : "; ") + ("no shot " + shot.string());
            continue;
        }
        fs::copy_file(shot, fs::path(sFolder) / "approved" / (name + ".png"), fs::copy_options::overwrite_existing, ec);
        if (ec) {
            if (why) *why += (why->empty() ? "" : "; ") + ("couldn't write the approved copy of " + name);
            continue;
        }
        fs::remove(fs::path(sFolder) / "changed" / (name + ".png"), ec);
        char line[160];
        snprintf(line, sizeof line, "same %s 0.000 0 %ux%u", name.c_str(), w, h);
        SetCompareLine(name, line);
        done++;
    }
    return done;
}

Port_ImageStats Port_ImageStatsOf(const u8* rgb, u32 width, u32 height, std::string* last) {
    Port_ImageStats s = {};
    s.width = width;
    s.height = height;
    s.changed = -1;
    if (width == 0 || height == 0) return s;
    u64 sum[3] = {};
    u64 black = 0;
    size_t n = (size_t)width * height;
    for (size_t i = 0; i < n; i++) {
        const u8* p = rgb + i * 3;
        sum[0] += p[0];
        sum[1] += p[1];
        sum[2] += p[2];
        if (p[0] < 16 && p[1] < 16 && p[2] < 16) black++;
    }
    s.meanR = (u8)(sum[0] / n);
    s.meanG = (u8)(sum[1] / n);
    s.meanB = (u8)(sum[2] / n);
    s.blackPercent = 100.0f * black / n;
    if (last) {
        std::string samples(kSampleW * kSampleH * 3, '\0');
        for (u32 y = 0; y < kSampleH; y++)
            for (u32 x = 0; x < kSampleW; x++) {
                const u8* p = rgb + ((size_t)(y * height / kSampleH) * width + x * width / kSampleW) * 3;
                for (int c = 0; c < 3; c++) samples[(y * kSampleW + x) * 3 + c] = (char)p[c];
            }
        if (last->size() == samples.size()) {
            u64 diff = 0;
            for (size_t i = 0; i < samples.size(); i++) diff += abs((int)(u8)samples[i] - (int)(u8)(*last)[i]);
            s.changed = (float)diff / samples.size();
        }
        *last = samples;
    }
    return s;
}

void Port_ScreenshotSetFolder(const std::string& folder) { sFolder = folder; }
void Port_ScreenshotSetAvailable(bool available) { sAvailable = available; }
bool Port_ScreenshotAvailable() { return sAvailable; }

void Port_ScreenshotRequest(const std::string& name) {
    std::string clean = CleanName(name);
    if (clean.empty()) clean = TimeName();
    if (!sAvailable) {
        Port_Log("screenshot %s: not taken (nothing is drawn here)", clean.c_str());
        return;
    }
    if (sPending) Port_Log("screenshot %s: replaces %s, not taken yet", clean.c_str(), sName.c_str());
    sName = clean;
    sPending = true;
}

static std::string sPath;   // (stage J): a full path for the next shot, instead of the folder and the name
void Port_ScreenshotRequestPath(const std::string& path) {
    if (!sAvailable) {
        Port_Log("screenshot %s: not taken (nothing is drawn here)", path.c_str());
        return;
    }
    sPath = path;
    sName = "report";
    sPending = true;
}

bool Port_ScreenshotPending() { return sPending; }

bool Port_ScreenshotSave(const u16* pixels, u32 width, u32 height) {
    if (!sPending) return false;
    sPending = false;
    std::vector<u8> rgb((size_t)width * height * 3);
    for (size_t i = 0; i < (size_t)width * height; i++) {   // RGBA5551 to 8-bit RGB
        u16 p = pixels[i];
        u8 r = (p >> 11) & 0x1F, g = (p >> 6) & 0x1F, b = (p >> 1) & 0x1F;
        rgb[i * 3 + 0] = (u8)((r << 3) | (r >> 2));
        rgb[i * 3 + 1] = (u8)((g << 3) | (g >> 2));
        rgb[i * 3 + 2] = (u8)((b << 3) | (b >> 2));
    }
    std::error_code ec;
    std::filesystem::create_directories(sFolder, ec);
    std::string path = (std::filesystem::path(sFolder) / (sName + ".png")).string();
    bool compare = sName.rfind("shot-", 0) != 0;   // (M25: a script's named shot; not F12's)
    if (!sPath.empty()) {   // (stage J): a report's shot
        path = sPath;
        sPath.clear();
        compare = false;
    }
    if (!Port_WritePng(path, rgb.data(), width, height)) {
        Port_Log("screenshot %s: couldn't write %s", sName.c_str(), path.c_str());
        return false;
    }
    Port_ImageStats s = Port_ImageStatsOf(rgb.data(), width, height, &sLastSamples);
    char changed[48];
    if (s.changed < 0) snprintf(changed, sizeof(changed), "the first shot");
    else snprintf(changed, sizeof(changed), "changed %.1f from the last shot", s.changed);
    Port_Log("screenshot %s: %s, %ux%u, mean colour (%u, %u, %u), black %.1f%%, %s", sName.c_str(), path.c_str(),
             width, height, s.meanR, s.meanG, s.meanB, s.blackPercent, changed);
    if (compare) CompareShot(sName, rgb.data(), width, height);
    return true;
}
