// PORT (U46f, the mouse's second round): Jeremy's pointer pictures. When `cursor.png` (and, if he draws one,
// `cursor-press.png`, shown while the left button is down) is found, the pointer in menus is that picture instead of the
// system's arrow: drawn at the game's pixel size (16 x 16 meant: each picture pixel as big as a game pixel, the
// window's height / 240, rounded, hard edges), clicking with its top-left corner. Without the file: the system's arrow,
// as before. Where: `cursor/` beside the exe (the testers' zip), else `assets/cursor/` under the folder the game was
// started from (the repo, while developing). The F2 panel keeps the system's arrow.
// The picture work here is plain C++ (the data check tests it); port/main.cpp reads the PNGs (stb_image, libultraship's)
// and makes the SDL cursors.
#pragma once

#include "typedefs.h"
#include <string>
#include <vector>

// Each pixel of an RGBA picture (w x h) made a factor x factor block (hard edges). False for a bad size.
bool Port_CursorScale(const u8* rgba, int w, int h, int factor, std::vector<u8>* out);
// The pointer pictures' pixel size in window pixels for a window this high: half the game pixel's (U62; at least 1)
int Port_CursorFactor(int windowHeight);
// (B133) Show or hide the pointer: brings Windows' count of the ShowCursor calls to exactly 0 (shown) or -1 (hidden).
// Each ShowCursor(true) adds one to it and each ShowCursor(false) takes one away, and Windows draws the pointer only
// at 0 or more, so hiding it again and again piles up. `show` is ShowCursor (it returns the count after the call). A
// pointer already as asked never changes on the way, so asking again doesn't make it blink. Returns the count reached:
// with no mouse Windows answers -1 whatever is asked, so it gives up after a while.
int Port_CursorCount(int (*show)(bool), bool visible);
// Where the picture `name` (cursor.png, cursor-press.png) is looked for, in order
std::vector<std::string> Port_CursorPaths(const std::string& exeDir, const std::string& name);
