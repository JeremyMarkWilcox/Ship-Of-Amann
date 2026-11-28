// PORT (U69): the port's dark boxes as the game's ragged shadow picture. See include/port/shadow_plate.h.
#include "port/shadow_plate.h"
#include "borg/borg8.h"
#include "borg/Borgindecies.h"
#include "port/image2d.h"
#include "port/port_log.h"
#include <cstring>
#include <vector>

namespace {
Borg8Header* sPlate = nullptr;   // loaded at the first use (after the mods: a painted one is theirs), kept
// where the picture's edge is half see-through, as a share of its size, side by side (measured on the picture: 17
// left, 20 right of 234; 11 top, 15 bottom of 214): the box's edge goes there, so its solid middle is centred on it
const float kEdgeL = 17.0f / 234.0f, kEdgeR = 20.0f / 234.0f, kEdgeT = 11.0f / 214.0f, kEdgeB = 15.0f / 214.0f;
// (U76) the white copy for a coloured plate: IA16, full intensity, the picture's alpha
Borg8Header sWhite;
std::vector<u8> sWhitePixels;
Borg8Header* sWhiteFrom = nullptr;
Borg8Header* WhitePlate() {
    if (sWhiteFrom == sPlate && !sWhitePixels.empty()) return &sWhite;
    std::vector<u8> rgba;
    int w = 0, h = 0;
    if (!Port_Image2DDecode(sPlate, &rgba, &w, &h) || w <= 0 || h <= 0) return nullptr;
    sWhitePixels.assign((size_t)w * h * 2, 255);
    for (size_t i = 0; i < (size_t)w * h; i++) sWhitePixels[i * 2 + 1] = rgba[i * 4 + 3];
    memset(&sWhite, 0, sizeof sWhite);
    sWhite.head.index = -1;
    sWhite.dat.format = BORG8_IA16;
    sWhite.dat.Width = sPlate->dat.Width;
    sWhite.dat.Height = sPlate->dat.Height;
    int k = Borg8_PortScale(&sPlate->dat);
    sWhite.dat.unk06 = k > 1 ? (u16)k : 0;
    sWhite.dat.offset = sWhitePixels.data();
    sWhiteFrom = sPlate;
    Port_Log("shadow plate: the white copy made (%d x %d, factor %d)", w, h, k);
    return &sWhite;
}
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

Gfx* Port_ShadowPlateTinted(Gfx* g, float x0, float y0, float x1, float y1, u8 r, u8 gr, u8 b, u8 alpha) {
    if (x1 <= x0 || y1 <= y0) return g;
    if (!sPlate) sPlate = loadBorg8(BORG8_ContPakBGShad);
    if (!sPlate || !sPlate->dat.Width || !sPlate->dat.Height) return g;
    Borg8Header* white = WhitePlate();
    if (!white) return g;
    float w = x1 - x0, h = y1 - y0;
    float pw = w / (1.0f - kEdgeL - kEdgeR), ph = h / (1.0f - kEdgeT - kEdgeB);
    Port_Image2DScope port2d(PORT_2D_MENU);
    return Borg8_DrawSimple(g, white, x0 - pw * kEdgeL, y0 - ph * kEdgeT, pw / white->dat.Width, ph / white->dat.Height,
                            r, gr, b, alpha);
}
