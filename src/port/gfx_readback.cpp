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

// (Q62, B132) The frames of the world alone: the game's frames are counted as their tasks are built
bool sBuildingWorld = false;              // the frame being built is of the world alone
u32 sBuilt = 0;                           // the frames built so far
struct BufferFrame {
    bool world = false;                   // of the world alone
    u32 number = 0;                       // which frame it is (sBuilt then)
};
BufferFrame sTask[2];                     // each buffer's last task
BufferFrame sDrawn[2];                    // each buffer's last drawn frame
bool sProgramDraws = false;               // the program draws the tasks (not the Linux checks)

// The buffer has one of the last `built` frames, and it is of the world alone
bool HasWorld(int buffer, u32 built) {
    return sDrawn[buffer].world && sBuilt - sDrawn[buffer].number < built;
}
// The buffer to read a picture from when the game asks for `asked`, the one of two frames back (B132: a frame that wasn't
// drawn leaves an older one there, minutes old on a PC that draws every other frame). For a menu's picture: the one with
// a frame of the world alone, while that is fresh (the longest wait for one, and a few more). Else the one asked for,
// unless its last frame wasn't drawn and the other's is newer.
int PictureBuffer(int asked) {
    const int other = asked ^ 1;
    const u32 fresh = kPortWorldFramesMax + 10;
    if (HasWorld(asked, fresh)) return asked;
    if (HasWorld(other, fresh)) return other;
    bool missed = sBuilt - sDrawn[asked].number > 1 && sDrawn[other].number > sDrawn[asked].number;
    return missed ? other : asked;
}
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
    buffer = PictureBuffer(buffer & 1);
    Kept& kept = sKept[buffer];
    sLastRead = buffer;
    if (kept.valid && width == kept.width && height == kept.height) {
        memcpy(rgba5551, kept.pixels.data(), count * sizeof(u16));
        return true;
    }
    if (sLastFrame && sLastFrame(rgba5551, width, height, buffer)) {
        kept.pixels.assign(rgba5551, rgba5551 + count);
        kept.width = width;
        kept.height = height;
        kept.valid = true;
        return true;
    }
    memset(rgba5551, 0, (size_t)width * height * sizeof(u16));
    return false;
}

int Port_GfxLastRead() { return sLastRead; }

void Port_GfxReadbackNewFrame() {
    sKept[0].valid = sKept[1].valid = false;
}

void Port_GfxWorldFrame() { sBuildingWorld = true; }

void Port_GfxTaskBuilt(int buffer) {
    sTask[buffer & 1] = {sBuildingWorld, ++sBuilt};
    sBuildingWorld = false;
}

void Port_GfxBufferDrawn(int buffer) {
    sProgramDraws = true;
    sDrawn[buffer & 1] = sTask[buffer & 1];
}

bool Port_GfxWorldFrameDrawn(int built) {
    return !sProgramDraws || HasWorld(0, (u32)built) || HasWorld(1, (u32)built);
}

void Port_GfxWorldResetForCheck() {
    sBuildingWorld = sProgramDraws = false;
    sBuilt = 0;
    for (int b = 0; b < 2; b++) sTask[b] = sDrawn[b] = BufferFrame();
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
