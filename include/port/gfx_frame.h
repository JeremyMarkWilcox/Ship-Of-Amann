// PORT: the frame the port gives Fast3D (stage A5 G3). Code: src/port/gfx_frame.cpp.
//
// Each frame Fast3D is given a small list of the port's own around the game's display list:
//   G_INVALTEXCACHE 0: the whole texture cache dropped, only with the debug switch (port/tex_cache.h)
//   gSPDisplayList(the game's list)
//   gDPCopyFB(the "last frame" buffer, the game's picture): when the program has made that buffer (G4: screenshots
//            are read from it; G6: what the game reads back of its last frame). A copy on the GPU, made before
//            libultraship draws its menus over the picture.
//   gSPEndDisplayList
// It is built here, in portable code, so the walker (port/gfx_walk.h) checks exactly what Fast3D runs, on Linux too.
// The program draws it (port/gfx_draw.cpp, Windows).

#pragma once

#include "typedefs.h"

// The wrapper for this frame's game list. Valid until the next call (one frame is drawn at a time).
Gfx* Port_GfxWrapFrame(Gfx* gameList);
// The Fast3D frame buffer the drawn frame is copied to (made by the program); -1 (the start): no copy. The program
// sets it before each frame: one buffer for each of the game's two frame buffers (port/gfx_readback.h).
void Port_GfxSetLastFrameBuffer(int fb);
