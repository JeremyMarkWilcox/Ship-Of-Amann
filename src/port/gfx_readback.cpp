// PORT: what the game reads back of the picture it drew (stage A5 G6): see port/gfx_readback.h.

#include "port/gfx_readback.h"

#include <cstring>

namespace {
Port_PixelDepthFn sDepth = nullptr;
Port_LastFrameFn sLastFrame = nullptr;
}

void Port_GfxSetReadback(Port_PixelDepthFn depth, Port_LastFrameFn lastFrame) {
    sDepth = depth;
    sLastFrame = lastFrame;
}

u16 Port_GfxPixelDepth(float x, float y) {
    return sDepth ? sDepth(x, y) : 0xFFFC;
}

bool Port_GfxLastFrame(u16* rgba5551, u32 width, u32 height) {
    if (sLastFrame && sLastFrame(rgba5551, width, height)) return true;
    memset(rgba5551, 0, (size_t)width * height * sizeof(u16));
    return false;
}
