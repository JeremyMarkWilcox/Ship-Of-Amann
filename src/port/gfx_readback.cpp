// PORT: what the game reads back of the picture it drew (stage A5 G6): see port/gfx_readback.h.

#include "port/gfx_readback.h"

#include <cstring>
#include <vector>

namespace {
Port_PixelDepthFn sDepth = nullptr;
Port_LastFrameFn sLastFrame = nullptr;
// each frame buffer as read, kept until the next frame is drawn (A5 G8)
struct Kept {
    std::vector<u16> pixels;
    u32 width = 0, height = 0;
    bool valid = false;
};
Kept sKept[2];
}

void Port_GfxSetReadback(Port_PixelDepthFn depth, Port_LastFrameFn lastFrame) {
    sDepth = depth;
    sLastFrame = lastFrame;
}

u16 Port_GfxPixelDepth(float x, float y) {
    return sDepth ? sDepth(x, y) : 0xFFFC;
}

bool Port_GfxLastFrame(u16* rgba5551, u32 width, u32 height, int buffer) {
    size_t count = (size_t)width * height;
    Kept& kept = sKept[buffer & 1];
    if (kept.valid && width == kept.width && height == kept.height) {
        memcpy(rgba5551, kept.pixels.data(), count * sizeof(u16));
        return true;
    }
    if (sLastFrame && sLastFrame(rgba5551, width, height, buffer & 1)) {
        kept.pixels.assign(rgba5551, rgba5551 + count);
        kept.width = width;
        kept.height = height;
        kept.valid = true;
        return true;
    }
    memset(rgba5551, 0, (size_t)width * height * sizeof(u16));
    return false;
}

void Port_GfxReadbackNewFrame() {
    sKept[0].valid = sKept[1].valid = false;
}
