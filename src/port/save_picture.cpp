// PORT (U58): the save's picture, sharp: see port/save_picture.h.

#include "port/save_picture.h"
#include "port/gfx_readback.h"
#include "port/screenshot.h"
#include "port/rom_records.h"
#include "port/port_log.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <vector>

namespace {

std::string sFolder;
std::vector<u16> sKept;   // the capture (RGBA5551, native order), kSavePictureW x kSavePictureH; empty: none

u64 Hash(const void* data, u32 bytes) {   // FNV-1a 64
    const u8* p = (const u8*)data;
    u64 h = 1469598103934665603ull;
    for (u32 i = 0; i < bytes; i++) {
        h ^= p[i];
        h *= 1099511628211ull;
    }
    return h;
}

} // namespace

void Port_SavePictureSetFolder(const std::string& folder) { sFolder = folder; }
const std::string& Port_SavePictureFolder() { return sFolder; }

std::string Port_SavePicturePath(const void* thumb, u32 bytes) {
    char name[32];
    snprintf(name, sizeof name, "%016llx.png", (unsigned long long)Hash(thumb, bytes));
    return sFolder.empty() ? std::string() : (std::filesystem::path(sFolder) / name).string();
}

void Port_SavePictureCapture(int buffer) {
    std::vector<u16> px((size_t)kSavePictureW * kSavePictureH);
    if (!Port_GfxLastFrame(px.data(), kSavePictureW, kSavePictureH, buffer)) {
        sKept.clear();   // (no frames: the Linux checks; the save keeps only its small picture)
        return;
    }
    sKept.swap(px);
}

void Port_SavePictureSetCaptureForCheck(const u16* rgba5551) {
    sKept.assign(rgba5551, rgba5551 + (size_t)kSavePictureW * kSavePictureH);
}

void Port_SavePictureClear() { sKept.clear(); }

bool Port_SavePictureStore(const void* thumb, u32 bytes) {
    if (sKept.empty() || !thumb || !bytes) return false;
    std::string path = Port_SavePicturePath(thumb, bytes);
    if (path.empty()) return false;
    std::error_code ec;
    std::filesystem::create_directories(sFolder, ec);
    std::vector<u8> rgb((size_t)kSavePictureW * kSavePictureH * 3);
    for (size_t i = 0; i < sKept.size(); i++) {
        u16 p = sKept[i];
        u32 r = (p >> 11) & 0x1F, g = (p >> 6) & 0x1F, b = (p >> 1) & 0x1F;
        rgb[i * 3] = (u8)(r << 3 | r >> 2);
        rgb[i * 3 + 1] = (u8)(g << 3 | g >> 2);
        rgb[i * 3 + 2] = (u8)(b << 3 | b >> 2);
    }
    bool ok = Port_WritePng(path, rgb.data(), kSavePictureW, kSavePictureH);
    Port_Log("save picture: %s %s", ok ? "written" : "NOT written", path.c_str());
    return ok;
}

bool Port_SavePictureFind(const void* thumb, u32 bytes, u16* out) {
    if (!thumb || !bytes || !out) return false;
    std::string path = Port_SavePicturePath(thumb, bytes);
    std::error_code ec;
    if (path.empty() || !std::filesystem::exists(path, ec)) return false;
    std::vector<u8> rgb;
    u32 w = 0, h = 0;
    if (!Port_ReadPng(path, &rgb, &w, &h) || w != kSavePictureW || h != kSavePictureH) {
        Port_Log("save picture: %s can't be read (or isn't %ux%u): the small picture", path.c_str(), kSavePictureW, kSavePictureH);
        return false;
    }
    for (size_t i = 0; i < (size_t)w * h; i++) {
        u16 p = (u16)((rgb[i * 3] >> 3) << 11 | (rgb[i * 3 + 1] >> 3) << 6 | (rgb[i * 3 + 2] >> 3) << 1 | 1);
        out[i] = Port_Swap16(p);   // (the N64's byte order, as a Borg 8's pixels)
    }
    Port_Log("save picture: shown %s", path.c_str());
    return true;
}
