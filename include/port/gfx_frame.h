// PORT: the frame the port gives Fast3D (stage A5 G3). Code: src/port/gfx_frame.cpp.
//
// Each frame Fast3D is given a small list of the port's own around the game's display list:
//   (G5: the pending texture cache invalidations)
//   gSPDisplayList(the game's list)
//   (G6: a copy of the drawn frame into the "last frame" buffer, which the game reads back)
//   gSPEndDisplayList
// It is built here, in portable code, so the walker (port/gfx_walk.h) checks exactly what Fast3D runs, on Linux too.
// The program draws it (port/gfx_draw.cpp, Windows).

#pragma once

#include "typedefs.h"

// The wrapper for this frame's game list. Valid until the next call (one frame is drawn at a time).
Gfx* Port_GfxWrapFrame(Gfx* gameList);
