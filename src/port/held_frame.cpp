// PORT (stage U39): a game frame that draws nothing keeps the last picture: see port/held_frame.h.

#include "port/held_frame.h"

#include "globals.h"
#include "engine/graphics.h"
#include "borg/borg8.h"
#include "port/gfx_readback.h"
#include "port/image2d.h"
#include "port/picture.h"

Gfx* gPortStartDisplayEnd = NULL;

namespace {
// The held picture as the game draws pictures: a 320x240 RGBA16 image whose pixels are only its address (the program
// shows its GPU copy of the last frame for them, at the frame's own resolution).
u16 sHeldPixels[SCREEN_WIDTH * SCREEN_HEIGHT];
Borg8Header sHeld;
}

Gfx* Port_KeepPictureIfEmpty(Gfx* start, Gfx* g) {
    if (g != start && g != gPortStartDisplayEnd) return g;   // the frame drew something
    if (!Port_GfxHoldFrame(sHeldPixels)) return g;            // no program (the Linux checks): as before
    sHeld.dat.format = BORG8_RGBA16;
    sHeld.dat.Width = SCREEN_WIDTH;
    sHeld.dat.Height = SCREEN_HEIGHT;
    sHeld.dat.palette = NULL;
    sHeld.dat.offset = sHeldPixels;
    Port_PictureMarkHeld(&sHeld);   // drawn as the pause snapshot is: smooth, across a wide window
    if (g == start) g = Graphics::StartDisplay(g, FULL_SCREENSPACE);
    Port_Image2DScope port2d(PORT_2D_PICTURE);
    RSPFUNC5(g);
    g = Borg8_DrawSimple(g, &sHeld, 0.0f, 0.0f, 1.0f, 1.0f, 255, 255, 255, 255);
    return g;
}
