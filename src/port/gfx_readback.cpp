// PORT: what the game reads back of the picture it drew (stage A5 G6): see port/gfx_readback.h.

#include "port/gfx_readback.h"

#include <cstdlib>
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
int sLastRead = 0;   // the buffer the game read last (U38: the one its snapshot is)
Port_KeepFrameFn sKeep = nullptr;
Port_DropFrameFn sDrop = nullptr;
const void* sKeptTexture = nullptr;   // U38: the snapshot's pixels with a copy kept on the GPU
Port_HoldFrameFn sHold = nullptr;
const void* sHeldTexture = nullptr;   // U39: the held frame's pixels (port/held_frame.h)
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
    sLastRead = buffer & 1;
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

namespace {
bool sBuildingWorld = false;              // (Q62) the frame being built is of the world alone
bool sTaskWorld[2] = {false, false};      // each buffer's last task: of the world alone
bool sDrawnWorld[2] = {false, false};     // each buffer's last drawn frame: of the world alone
bool sProgramDraws = false;               // the program draws the tasks (not the Linux checks)
}

void Port_GfxWorldFrame() { sBuildingWorld = true; }

void Port_GfxTaskBuilt(int buffer) {
    sTaskWorld[buffer & 1] = sBuildingWorld;
    sBuildingWorld = false;
}

void Port_GfxBufferDrawn(int buffer) {
    sProgramDraws = true;
    sDrawnWorld[buffer & 1] = sTaskWorld[buffer & 1];
}

bool Port_GfxWorldFramesDrawn() {
    return !sProgramDraws || (sDrawnWorld[0] && sDrawnWorld[1]);
}

void Port_GfxSetKeepFrame(Port_KeepFrameFn keep, Port_DropFrameFn drop) {
    sKeep = keep;
    sDrop = drop;
}

bool Port_GfxKeepFrame(const void* texture) {
    static const bool off = getenv("AMANN_SNAPSHOT_320") != nullptr;
    if (sKeptTexture && sKeptTexture != texture) Port_GfxDropFrame(sKeptTexture);
    if (!texture || off || !sKeep || !sKeep(texture, sLastRead)) {
        if (sKeptTexture) Port_GfxDropFrame(sKeptTexture);
        return false;
    }
    sKeptTexture = texture;
    return true;
}

void Port_GfxDropFrame(const void* texture) {
    if (!texture || texture != sKeptTexture) return;
    if (sDrop) sDrop(texture);
    sKeptTexture = nullptr;
}

bool Port_GfxIsKeptFrame(const void* texture) {
    return texture && (texture == sKeptTexture || texture == sHeldTexture);
}

void Port_GfxSetHoldFrame(Port_HoldFrameFn hold) {
    sHold = hold;
}

bool Port_GfxHoldFrame(const void* texture) {
    if (!texture || !sHold || !sHold(texture)) return false;
    sHeldTexture = texture;
    return true;
}
