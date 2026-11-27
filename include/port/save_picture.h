// PORT (U58, Jeremy 2026-11-26): the save's picture, sharp. The game keeps a 64x32 picture of the middle of the screen
// in each save (QuestData::TakeSnapshot: 4,096 bytes, stretched over the Load page's 104x78 box: a blur). The save
// keeps it, unchanged (old saves, other builds and Eternal Chaos read the same files); beside the saves the port also
// writes the whole 4:3 screen at 416x312 (4x the box) as a PNG, named by a hash of the small picture's bytes
// (saves/pictures/<hash>.png), and the Load and Save pages show it in the box when there is one (a save copied,
// overwritten or deleted can't show another's: the name follows the bytes). Saves from before: the small picture.
// Code: src/port/save_picture.cpp.
#pragma once

#include "typedefs.h"
#include <string>

constexpr u32 kSavePictureW = 416, kSavePictureH = 312;   // the Load page's box (104x78) x 4

// Where the pictures go (main.cpp: <exe>/saves/pictures; made at the first one).
void Port_SavePictureSetFolder(const std::string& folder);
const std::string& Port_SavePictureFolder();
// QuestData::TakeSnapshot: the whole 4:3 screen of the frame the game read (`buffer`: gGfxManager.bufferChoice),
// kept for the next save. Nothing without the program (the Linux checks: no frames).
void Port_SavePictureCapture(int buffer);
// QuestData::FreeSnapshot.
void Port_SavePictureClear();
// A save was made with this small picture (its bytes as in the save): the kept one is written for it. False: none.
bool Port_SavePictureStore(const void* thumb, u32 bytes);
// The sharp picture of a save with this small picture: kSavePictureW x kSavePictureH RGBA5551 in the N64's byte order
// (a Borg 8 RGBA16's pixels) into `out`. False if there is none (or it can't be read).
bool Port_SavePictureFind(const void* thumb, u32 bytes, u16* out);
// The file a small picture's sharp one has (for the log and the data check).
std::string Port_SavePicturePath(const void* thumb, u32 bytes);
// The data check: a made-up capture in place of the frame's.
void Port_SavePictureSetCaptureForCheck(const u16* rgba5551);
