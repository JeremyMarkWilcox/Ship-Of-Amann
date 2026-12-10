// PORT (U58): the save's picture, sharp: see port/save_picture.h.

#include "port/save_picture.h"
#include "port/gfx_readback.h"
#include "port/screenshot.h"
#include "port/rom_records.h"
#include "port/port_log.h"
#include "port/contpak.h"      // (U107) both paks
#include "port/save_order.h"   // (U107) a save read as the Load page reads it
#include "engine/Controller.h"
#include "save/QuestData.h"
#include "save/savefiles.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <initializer_list>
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

// ---- U107 (sweep 5 S5-E2): a save's picture goes with the save ----

namespace {

// Save file `file` of the selected pak, if it is one of the game's: read whole, in memory's byte order (as the Load page
// reads it: ContPakData.cpp), into `save`
bool ReadSave(u8 file, SaveDatStruct* save) {
    fileState_aidyn f;
    memset(&f, 0, sizeof f);
    u8 err;
    Pfs2xCheck(err, Controller::GetPakSaveState(&f, file, 0));
    if (err || f.comp_code != THQCompCode || f.game_code != AidynGameCode) return false;
    Pfs2xCheck(err, Controller::ReadPakSave((u8*)save, file, 0, sizeof(SaveDatStruct), 0));
    if (err) return false;
    Port_SaveSwapOrder(save);
    return true;
}

// The small pictures of every save on both paks but file `skipFile` of pak `skipPak` (the selection kept)
std::vector<std::vector<u8>> OtherThumbs(int skipPak, int skipFile) {
    static SaveDatStruct save;   // (too big for the stack)
    std::vector<std::vector<u8>> thumbs;
    int here = Port_ContPakSelected();
    for (int pak : {PORT_PAK_NORMAL, PORT_PAK_AUTO}) {
        Port_ContPakSelect(pak);
        if (!Port_ContPakPresent()) continue;
        for (int i = 0; i < 16; i++)
            if (!(pak == skipPak && i == skipFile) && ReadSave((u8)i, &save))
                thumbs.emplace_back(save.screenshot, save.screenshot + sizeof save.screenshot);
    }
    Port_ContPakSelect(here);
    return thumbs;
}

bool ForgetAgainst(const void* thumb, const void* newThumb, int skipPak, int skipFile) {
    std::string path = Port_SavePicturePath(thumb, SNAPSHOT_SIZE);
    std::error_code ec;
    if (path.empty() || !std::filesystem::exists(path, ec)) return false;   // (none: a save from before U58, or Linux)
    std::vector<std::vector<u8>> thumbs = OtherThumbs(skipPak, skipFile);
    std::vector<const void*> others;
    for (const std::vector<u8>& t : thumbs) others.push_back(t.data());
    return Port_SavePictureForget(thumb, SNAPSHOT_SIZE, newThumb, others.data(), (int)others.size());
}

} // namespace

bool Port_SavePictureForget(const void* thumb, u32 bytes, const void* newThumb, const void* const* others, int count) {
    if (!thumb || !bytes) return false;
    std::string path = Port_SavePicturePath(thumb, bytes);
    if (newThumb && memcmp(newThumb, thumb, bytes) == 0) {
        Port_Log("save picture: kept %s (the new save is the same picture)", path.c_str());
        return false;
    }
    for (int i = 0; i < count; i++)
        if (others[i] && memcmp(others[i], thumb, bytes) == 0) {
            Port_Log("save picture: kept %s (another save shows it)", path.c_str());
            return false;
        }
    std::error_code ec;
    if (path.empty() || !std::filesystem::exists(path, ec)) return false;
    bool removed = std::filesystem::remove(path, ec);
    Port_Log("save picture: %s %s (its save written over or deleted)", removed ? "removed" : "NOT removed", path.c_str());
    return removed;
}

void Port_SavePictureForgetFile(u8 file, const void* newThumb) {
    if (sFolder.empty()) return;
    static SaveDatStruct old;
    if (!ReadSave(file, &old)) return;
    ForgetAgainst(old.screenshot, newThumb, Port_ContPakSelected(), file);
}

void Port_SavePictureForgetUnsaved(const void* thumb) {
    if (sFolder.empty() || !thumb) return;
    ForgetAgainst(thumb, nullptr, -1, -1);
}
