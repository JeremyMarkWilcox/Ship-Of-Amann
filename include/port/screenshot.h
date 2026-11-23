// PORT: screenshots of the game's picture (stage A5 G4). Code: src/port/screenshot.cpp.
//
// A screenshot is asked for by a script (`screenshot <name>`, port/script.h) or with F12 during play (the debug
// window, port/debug_window.cpp), and taken from the next frame drawn: the program (port/gfx_draw.cpp) reads the
// game's picture back (without libultraship's menus or the debug panel) and hands it to Port_ScreenshotSave, which
// writes <folder>/<name>.png and logs the file with a few numbers about the picture, so a log shows a black or
// unchanged frame without anyone looking at it. libultraship reads frames back as RGBA5551 (16-bit colour, like
// the N64's frame buffers), so that is the precision of a shot.
// On Linux nothing is drawn: a request is logged and skipped.

#pragma once

#include <string>
#include "typedefs.h"

void Port_ScreenshotSetFolder(const std::string& folder);   // the exe's screens/ (made on the first shot)
void Port_ScreenshotSetAvailable(bool available);           // the program can read frames back
bool Port_ScreenshotAvailable();
// Ask for a shot of the next frame drawn. An empty name: shot-<date>-<time>. Names keep A-Z a-z 0-9 - _.
void Port_ScreenshotRequest(const std::string& name);
void Port_ScreenshotRequestPath(const std::string& path);   // (stage J): saved at this path instead of screens/
bool Port_ScreenshotPending();
// Save the frame read back (RGBA5551 values, top row first) as the pending shot. False if it couldn't be written.
bool Port_ScreenshotSave(const u16* pixels, u32 width, u32 height);

// Numbers about a picture, for the log.
struct Port_ImageStats {
    u32 width, height;
    u8 meanR, meanG, meanB;
    float blackPercent;    // pixels with every channel below 16
    float changed;         // mean difference (0-255) from the last shot, on 64x48 samples; -1 for the first
};
// `last`: the last shot's 64x48 RGB samples (updated); NULL to leave them out.
Port_ImageStats Port_ImageStatsOf(const u8* rgb, u32 width, u32 height, std::string* last);
// A PNG file (8-bit RGB, uncompressed deflate: no library needed).
bool Port_WritePng(const std::string& path, const u8* rgb, u32 width, u32 height);
