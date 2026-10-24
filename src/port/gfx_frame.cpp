// PORT: the frame the port gives Fast3D (stage A5 G3): see port/gfx_frame.h.

#include "port/gfx_frame.h"

namespace {
Gfx sFrame[8];   // the wrapper (grows with G5 and G6)
}

Gfx* Port_GfxWrapFrame(Gfx* gameList) {
    Gfx* g = sFrame;
    gSPDisplayList(g++, gameList);
    gSPEndDisplayList(g++);
    return sFrame;
}
