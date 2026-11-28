// PORT (U69): the port's dark boxes as the game's ragged shadow picture. See include/port/shadow_plate.h.
#include "port/shadow_plate.h"
#include "borg/borg8.h"
#include "borg/Borgindecies.h"
#include "port/image2d.h"

namespace {
Borg8Header* sPlate = nullptr;   // loaded at the first use (after the mods: a painted one is theirs), kept
// where the picture's edge is half see-through, as a share of its size (measured: 17 of 234 across, 12 of 214 down;
// solid from 23 and 16): the box's edge goes there
const float kEdgeX = 17.0f / 234.0f, kEdgeY = 12.0f / 214.0f;
}

Gfx* Port_ShadowPlate(Gfx* g, float x0, float y0, float x1, float y1, u8 alpha) {
    if (x1 <= x0 || y1 <= y0) return g;
    if (!sPlate) sPlate = loadBorg8(BORG8_ContPakBGShad);
    if (!sPlate || !sPlate->dat.Width || !sPlate->dat.Height) return g;
    float w = x1 - x0, h = y1 - y0;
    // the whole picture, so that its solid middle covers the box: the picture's size from the box's
    float pw = w / (1.0f - 2.0f * kEdgeX), ph = h / (1.0f - 2.0f * kEdgeY);
    Port_Image2DScope port2d(PORT_2D_MENU);
    return Borg8_DrawSimple(g, sPlate, x0 - pw * kEdgeX, y0 - ph * kEdgeY, pw / sPlate->dat.Width,
                            ph / sPlate->dat.Height, 255, 255, 255, alpha);
}
