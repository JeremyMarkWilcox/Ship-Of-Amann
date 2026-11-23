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
#include <vector>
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
// A PNG file this port wrote, read back (only that kind: 8-bit RGB in stored deflate blocks); false for any other.
bool Port_ReadPng(const std::string& path, std::vector<u8>* rgb, u32* width, u32* height);

// M25 (docs/SCREENSHOTS.md; the tooling round's item 9): a script's shot compared with its approved copy.
// <folder>/approved/<name>.png is the picture as it should be (made by approving a shot). Each named shot a script
// takes (not F12's, not a report's) is compared with it: a pixel counts as changed when a colour channel differs by
// more than 12 of 255 (the frame is read back in 5 bits a channel: one step is 8), and the picture as CHANGED when
// more than 0.05 percent of its pixels do, or its size is another. A changed shot gets a difference picture,
// <folder>/changed/<name>.png (the new shot dimmed, the changed pixels red), and every result is kept in
// <folder>/compare.txt, a line per name: `<same|CHANGED|size|new> <name> <percent changed> <worst difference>
// <width>x<height>` (new: no approved copy yet). A run's count of changed shots: Port_ScreenshotChanged().
struct Port_ImageCompare {
    bool sameSize = true;
    float percent = 0.0f;   // of the pixels, changed
    int worst = 0;          // the largest channel difference (0-255)
    bool changed = false;
};
Port_ImageCompare Port_CompareImages(const u8* a, u32 aw, u32 ah, const u8* b, u32 bw, u32 bh, std::vector<u8>* diffRgb);
int Port_ScreenshotChanged();
// `ship-of-amann --approve-screens <name>... | all`: the shots as they are now become the approved copies (and their
// lines `same`, their difference pictures gone). Returns how many; why: what couldn't be done.
int Port_ScreenshotApprove(const std::vector<std::string>& names, std::string* why);
