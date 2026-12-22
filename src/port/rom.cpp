// PORT: the player's ROM, loaded into memory. See include/port/rom.h.

#include "port/rom.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::vector<uint8_t> gImage;
std::string gPath;
const char* gByteOrder = "z64";

// ---- SHA-1 (FIPS 180-4), written for this project ----
struct Sha1Ctx {
    uint32_t h[5] = { 0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u };
};

inline uint32_t Rol(uint32_t v, int n) {
    return (v << n) | (v >> (32 - n));
}

void Sha1Block(Sha1Ctx& c, const uint8_t* p) {
    uint32_t w[80];
    for (int i = 0; i < 16; i++) {
        w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    }
    for (int i = 16; i < 80; i++) w[i] = Rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = c.h[0], b = c.h[1], cc = c.h[2], d = c.h[3], e = c.h[4];
    for (int i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20) {
            f = (b & cc) | (~b & d);
            k = 0x5A827999u;
        } else if (i < 40) {
            f = b ^ cc ^ d;
            k = 0x6ED9EBA1u;
        } else if (i < 60) {
            f = (b & cc) | (b & d) | (cc & d);
            k = 0x8F1BBCDCu;
        } else {
            f = b ^ cc ^ d;
            k = 0xCA62C1D6u;
        }
        uint32_t t = Rol(a, 5) + f + e + k + w[i];
        e = d;
        d = cc;
        cc = Rol(b, 30);
        b = a;
        a = t;
    }
    c.h[0] += a;
    c.h[1] += b;
    c.h[2] += cc;
    c.h[3] += d;
    c.h[4] += e;
}

std::string Sha1Hex(const uint8_t* data, size_t len) {
    Sha1Ctx c;
    size_t full = len / 64 * 64;
    for (size_t i = 0; i < full; i += 64) Sha1Block(c, data + i);
    uint8_t tail[128] = {};
    size_t rest = len - full;
    memcpy(tail, data + full, rest);
    tail[rest] = 0x80;
    size_t tailLen = (rest + 9 <= 64) ? 64 : 128;
    uint64_t bits = (uint64_t)len * 8;
    for (int i = 0; i < 8; i++) tail[tailLen - 1 - i] = (uint8_t)(bits >> (8 * i));
    for (size_t i = 0; i < tailLen; i += 64) Sha1Block(c, tail + i);
    char out[41];
    for (int i = 0; i < 5; i++) snprintf(out + 8 * i, 9, "%08x", c.h[i]);
    return std::string(out, 40);
}

// Put the image in .z64 (big-endian) order. Returns the order it was stored in, or nullptr if the first
// word isn't an N64 ROM's.
const char* NormaliseByteOrder(std::vector<uint8_t>& img) {
    if (img.size() < 4) return nullptr;
    uint32_t w = (uint32_t)img[0] << 24 | (uint32_t)img[1] << 16 | (uint32_t)img[2] << 8 | img[3];
    if (w == 0x80371240u) return "z64";
    if (w == 0x37804012u) {   // .v64: each 16-bit pair swapped
        for (size_t i = 0; i + 1 < img.size(); i += 2) std::swap(img[i], img[i + 1]);
        return "v64";
    }
    if (w == 0x40123780u) {   // .n64: each 32-bit word reversed
        for (size_t i = 0; i + 3 < img.size(); i += 4) {
            std::swap(img[i], img[i + 3]);
            std::swap(img[i + 1], img[i + 2]);
        }
        return "n64";
    }
    return nullptr;
}

bool ReadFile(const fs::path& p, std::vector<uint8_t>& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    f.seekg(0, std::ios::end);
    std::streamoff n = f.tellg();
    if (n <= 0) return false;
    out.resize((size_t)n);
    f.seekg(0);
    f.read((char*)out.data(), n);
    return (bool)f;
}

} // namespace

namespace Rom {

bool Load(const std::string& explicitPath, const std::string& exeDir, std::string* error) {
    std::vector<fs::path> candidates;
    if (!explicitPath.empty()) {
        candidates.push_back(explicitPath);
    } else {
        fs::path dir = exeDir.empty() ? fs::current_path() : fs::path(exeDir);
        for (int up = 0; up <= 3 && !dir.empty(); up++) {
            candidates.push_back(dir / "baserom.us.z64");
            if (!dir.has_parent_path() || dir.parent_path() == dir) break;
            dir = dir.parent_path();
        }
        candidates.push_back(fs::current_path() / "baserom.us.z64");
    }

    for (const fs::path& p : candidates) {
        std::error_code ec;
        if (!fs::is_regular_file(p, ec)) continue;
        std::vector<uint8_t> img;
        if (!ReadFile(p, img)) {
            if (error) *error = "Couldn't read " + p.string() + ".";
            return false;
        }
        const char* order = NormaliseByteOrder(img);
        if (!order) {
            if (error) *error = p.string() + " isn't an N64 ROM.";
            return false;
        }
        std::string sha = Sha1Hex(img.data(), img.size());
        if (img.size() != kExpectedSize || sha != kExpectedSha1) {
            if (error) {
                *error = p.string() + " isn't the US Rev 1 (v1.1) ROM of Aidyn Chronicles: The First Mage.\n"
                         "  SHA-1 " + sha + "\n  expected " + kExpectedSha1;
            }
            return false;
        }
        gImage.swap(img);
        gPath = p.string();
        gByteOrder = order;
        return true;
    }

    if (error) {
        *error = explicitPath.empty()
                     ? "No ROM found. Put your US Rev 1 ROM of Aidyn Chronicles next to the game as "
                       "baserom.us.z64, or start it with --rom <path>."
                     : "No ROM at " + explicitPath + ".";
    }
    return false;
}

bool Use(std::vector<uint8_t>&& image, const std::string& path, const char* byteOrder) {
    if (image.size() != kExpectedSize || Sha1Hex(image.data(), image.size()) != kExpectedSha1) return false;
    gImage.swap(image);
    gPath = path;
    gByteOrder = byteOrder;
    return true;
}

const char* PutInOrder(std::vector<uint8_t>& image) {
    return NormaliseByteOrder(image);
}

bool IsLoaded() {
    return !gImage.empty();
}
const uint8_t* Data() {
    return gImage.data();
}
size_t Size() {
    return gImage.size();
}
const std::string& Path() {
    return gPath;
}
const char* ByteOrderName() {
    return gByteOrder;
}

std::string Sha1Of(const void* data, size_t len) {
    return Sha1Hex((const uint8_t*)data, len);
}

std::string Sha1() {
    return gImage.empty() ? std::string() : Sha1Hex(gImage.data(), gImage.size());
}

std::string InternalName() {
    if (gImage.size() < 0x34) return std::string();
    std::string s((const char*)gImage.data() + 0x20, 20);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\0')) s.pop_back();
    return s;
}

bool Read(void* dest, uintptr_t romOffset, size_t len) {
    if (romOffset > gImage.size() || len > gImage.size() - romOffset) return false;
    memcpy(dest, gImage.data() + romOffset, len);
    return true;
}

uint16_t Be16(uintptr_t o) {
    if (o + 2 > gImage.size()) return 0;
    return (uint16_t)(gImage[o] << 8 | gImage[o + 1]);
}

uint32_t Be32(uintptr_t o) {
    if (o + 4 > gImage.size()) return 0;
    return (uint32_t)gImage[o] << 24 | (uint32_t)gImage[o + 1] << 16 | (uint32_t)gImage[o + 2] << 8 | gImage[o + 3];
}

} // namespace Rom
