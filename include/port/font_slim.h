// PORT (U68, Jeremy 2026-11-28: "we could just do a x2 - x3 scale instead of x4 and it should fit"): the narrow
// font from the main one. The game draws its party lists, the portraits' names and numbers, an item's details,
// crafting, the save panels and the level-up lines in a second, narrower font sheet (BORG8_SlimFont), which the N64
// needed because it couldn't shrink letters well. When a mod has redrawn the main sheet (an HD picture) and not the
// narrow one, the narrow face is made from the main one at load: each letter of the main sheet shrunk evenly
// (width and height by the same amount: the narrow letters' widths over the main ones', A-Z and a-z: 314 / 384 in
// the ROM, x 0.818), standing on its cell's floor, in the narrow sheet's grid (both 12 x 9), at the main sheet's HD
// factor. Each letter's width is its main width times that amount, marked the way an HD
// sheet marks it (see-through white up to it, nothing after), so the text code measures it as it measures any HD
// sheet. Without such a mod nothing changes (the ROM's narrow sheet, as shipped).
#pragma once

#include "typedefs.h"
#include "borg/borg8.h"
#include <vector>

// The shrunk sheet, built from `main` (an HD picture, IA16 or RGBA32; `mainWidths` its letters' widths in the
// original's pixels, mainRows x mainCols cells) for a grid of cellW x cellH original pixels, rows x cols cells, each
// letter `scale` times its size (0 < scale <= 1). False (`out` untouched) when `main` isn't an HD sheet this can read,
// the grids don't fit or the scale is out of range.
struct Port_FontSlimSheet {
    Borg8Header header;
    std::vector<u8> pixels;
    float scale = 1.0f;   // how much the letters were shrunk
};
bool Port_FontSlimBuild(const Borg8Header* main, const u16* mainWidths, int mainRows, int mainCols, int cellW,
                        int cellH, int rows, int cols, float scale, Port_FontSlimSheet* out);

struct FontStruct;
// At start-up, after the faces are loaded (App.cpp): the narrow face made from the main one when the main one is an
// HD picture and the narrow one isn't. True when it was.
bool Port_FontSlimFromMain(FontStruct* font);
// The face's picture is the one made here (Font::Free must not free it as a Borg).
bool Port_FontSlimOwns(const Borg8Header* b8);
