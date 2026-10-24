// PORT: the frame the port gives Fast3D (stage A5 G3): see port/gfx_frame.h.

#include "port/gfx_frame.h"
#include "port/tex_cache.h"

namespace {
Gfx sFrame[8];          // the wrapper
int sLastFrameFb = -1;  // the "last frame" buffer
}

Gfx* Port_GfxWrapFrame(Gfx* gameList) {
    Gfx* g = sFrame;
    if (Port_TexClearEveryFrame()) __gSPInvalidateTexCache(g++, 0);   // the debug switch: drop the whole cache
    gSPDisplayList(g++, gameList);
    if (sLastFrameFb >= 0) gDPCopyFB(g++, sLastFrameFb, 0, false, NULL);   // 0: the game's picture
    gSPEndDisplayList(g++);
    return sFrame;
}

void Port_GfxSetLastFrameBuffer(int fb) { sLastFrameFb = fb; }
