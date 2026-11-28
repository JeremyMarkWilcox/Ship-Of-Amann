// PORT (U69): the port's dark boxes as the game's ragged shadow picture. See include/port/shadow_plate.h.
#include "port/shadow_plate.h"
#include "borg/borg8.h"
#include "borg/Borgindecies.h"
#include "port/image2d.h"

namespace {
Borg8Header* sPlate = nullptr;   // loaded at the first use (after the mods: a painted one is theirs), kept
// where the picture's edge is half see-through, as a share of its size, side by side (measured on the picture: 17
// left, 20 right of 234; 11 top, 15 bottom of 214): the box's edge goes there, so its solid middle is centred on it
const float kEdgeL = 17.0f / 234.0f, kEdgeR = 20.0f / 234.0f, kEdgeT = 11.0f / 214.0f, kEdgeB = 15.0f / 214.0f;
}

Gfx* Port_ShadowPlate(Gfx* g, float x0, float y0, float x1, float y1, u8 alpha) {
    if (x1 <= x0 || y1 <= y0) return g;
    if (!sPlate) sPlate = loadBorg8(BORG8_ContPakBGShad);
    if (!sPlate || !sPlate->dat.Width || !sPlate->dat.Height) return g;
    float w = x1 - x0, h = y1 - y0;
    // the whole picture, so that its solid middle covers the box: the picture's size from the box's
    float pw = w / (1.0f - kEdgeL - kEdgeR), ph = h / (1.0f - kEdgeT - kEdgeB);
    Port_Image2DScope port2d(PORT_2D_MENU);
    // (Jeremy: "closer to black": drawn black, the picture's own grey (51) multiplied away; its soft edge stays, the
    // Controller Pak window draws #229 its own way and is untouched)
    return Borg8_DrawSimple(g, sPlate, x0 - pw * kEdgeL, y0 - ph * kEdgeT, pw / sPlate->dat.Width,
                            ph / sPlate->dat.Height, 0, 0, 0, alpha);
}
