// PORT: what the game reads back of the picture it drew (stage A5 G6): see port/gfx_readback.h.

#include "port/gfx_readback.h"

#include <cstring>
#include <vector>

namespace {
Port_PixelDepthFn sDepth = nullptr;
Port_LastFrameFn sLastFrame = nullptr;
// the last frame as read, kept until the next frame is drawn (A5 G8)
std::vector<u16> sKept;
u32 sKeptWidth = 0, sKeptHeight = 0;
bool sKeptValid = false;
}

void Port_GfxSetReadback(Port_PixelDepthFn depth, Port_LastFrameFn lastFrame) {
    sDepth = depth;
    sLastFrame = lastFrame;
}

u16 Port_GfxPixelDepth(float x, float y) {
    return sDepth ? sDepth(x, y) : 0xFFFC;
}

bool Port_GfxLastFrame(u16* rgba5551, u32 width, u32 height) {
    size_t count = (size_t)width * height;
    if (sKeptValid && width == sKeptWidth && height == sKeptHeight) {
        memcpy(rgba5551, sKept.data(), count * sizeof(u16));
        return true;
    }
    if (sLastFrame && sLastFrame(rgba5551, width, height)) {
        sKept.assign(rgba5551, rgba5551 + count);
        sKeptWidth = width;
        sKeptHeight = height;
        sKeptValid = true;
        return true;
    }
    memset(rgba5551, 0, (size_t)width * height * sizeof(u16));
    return false;
}

void Port_GfxReadbackNewFrame() {
    sKeptValid = false;
}
