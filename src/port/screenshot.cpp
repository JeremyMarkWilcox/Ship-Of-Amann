// PORT: screenshots of the game's picture (stage A5 G4): see port/screenshot.h.

#include "port/screenshot.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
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
    if (!sPath.empty()) {   // (stage J): a report's shot
        path = sPath;
        sPath.clear();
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
    return true;
}
