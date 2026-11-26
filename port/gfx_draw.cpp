// The program's graphics handler (stage A5 G3): see gfx_draw.h.

#include "gfx_draw.h"

#include "fast/Fast3dWindow.h"
#include "fast/interpreter.h"
#include "engine/graphics.h"
#include "port/gfx_frame.h"
#include "port/gfx_readback.h"
#include "port/gfx_walk.h"
#include "port/port_log.h"
#include "port/sched.h"
#include "port/screenshot.h"
#include "port/report.h"
#include "port/tex_cache.h"
#include "port/image2d.h"
#include "port/picture.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>

#include <vector>

namespace {

std::shared_ptr<Fast::Fast3dWindow> sWindow;
bool sWalk = false;
bool sDrewThisRetrace = false;
u16 sNativeW = 0, sNativeH = 0;   // the size Fast3D was last given
Port_DrawCounts sCounts = {};
Gfx sEmptyFrame[] = { gsSPEndDisplayList() };
// The drawn frames are copied here (port/gfx_frame.h), at the render resolution: one buffer for each of the game's
// two frame buffers, as the game reads the one it draws next (port/gfx_readback.h). sDrawnFb: the last frame drawn.
int sLastFrameFbs[2] = {-1, -1};
int sDrawnFb = -1;
std::vector<u16> sThumb;   // the frame-time log's copy of the last frame drawn (80x60)

// Drop every cached texture whose pixels or palette lie in memory the game freed or changed since the last frame
// (port/tex_cache.h), before the frame that may use that memory again is drawn.
void DropChangedTextures() {
    std::vector<Port_TexRange> ranges = Port_TexTakeRanges();
    if (ranges.empty()) return;
    auto gfx = sWindow->GetInterpreterWeak().lock();
    if (!gfx) return;
    std::vector<const uint8_t*> drop;
    for (const auto& entry : gfx->mTextureCache.map) {
        const Fast::TextureCacheKey& key = entry.first;
        if (Port_TexInRanges(ranges, (uintptr_t)key.texture_addr) ||
            (key.palette_addrs[0] && Port_TexInRanges(ranges, (uintptr_t)key.palette_addrs[0])) ||
            (key.palette_addrs[1] && Port_TexInRanges(ranges, (uintptr_t)key.palette_addrs[1])))
            drop.push_back(key.texture_addr);
    }
    std::sort(drop.begin(), drop.end());
    drop.erase(std::unique(drop.begin(), drop.end()), drop.end());
    for (const uint8_t* addr : drop) gfx->TextureCacheDelete(addr);   // (every entry with that address)
    Port_TexNoteDropped((u32)drop.size());
}

// What the game reads back (port/gfx_readback.h). The depth of the frame just drawn, at a point of the game's screen
// (Fast3D maps it to the render resolution; the N64's 16-bit z: 0xFFFC is a cleared pixel).
u16 PixelDepth(float x, float y) {
    auto gfx = sWindow->GetInterpreterWeak().lock();
    return gfx ? gfx->GetPixelDepth(x, y) : 0xFFFC;
}

// A copy of one of the game's frame buffers (the frame last drawn into it), scaled to width x height.
bool LastFrame(u16* rgba5551, u32 width, u32 height, int buffer) {
    auto gfx = sWindow->GetInterpreterWeak().lock();
    int fb = sLastFrameFbs[buffer & 1];
    if (!gfx || gfx->mFrameBuffers.find(fb) == gfx->mFrameBuffers.end()) return false;
    // a wide frame (stage H2): the game's screen is the 4:3 centre of it, so the copy is read at its own shape and
    // the centre cut out (read scaled to the game's size, it would be squeezed)
    float factor = Port_PictureWideFactor();
    if (factor > 1.01f) {
        u32 wideW = (u32)((float)width * factor + 0.5f);
        std::vector<u16> wide((size_t)wideW * height);
        gfx->mRapi->ReadFramebufferToCPU(fb, wideW, height, wide.data());
        u32 x0 = (wideW - width) / 2;
        for (u32 y = 0; y < height; y++) memcpy(rgba5551 + (size_t)y * width, wide.data() + (size_t)y * wideW + x0, width * 2);
        return true;
    }
    gfx->mRapi->ReadFramebufferToCPU(fb, width, height, rgba5551);
    return true;
}

// U38: the pause snapshot kept at the render resolution (port/gfx_readback.h). A frame buffer of its own, of a fixed
// size (one that followed the window would be emptied by a resize while the menu is up: then it is made again at the
// new size at the next snapshot, and stretched until then); the copy is made on the GPU from the buffer the game read.
int sSnapshotFb = -1;
int sHeldFb = -1;   // U39: the last frame drawn, held for a frame that draws nothing (port/held_frame.h)

// Copy frame buffer `src` (one of the "last frame" copies) into `*fb`, a fixed-size one made or resized to match, and
// show that copy for `texture`. `what` names it in the log.
bool CopyAndShow(int* fb, int src, const void* texture, const char* what) {
    auto gfx = sWindow->GetInterpreterWeak().lock();
    if (!gfx) return false;
    auto it = gfx->mFrameBuffers.find(src);
    if (it == gfx->mFrameBuffers.end()) return false;
    u32 w = it->second.applied_width, h = it->second.applied_height;
    if (w == 0 || h == 0) return false;
    if (*fb < 0) {
        *fb = gfx->CreateFrameBuffer(w, h, w, h, false);
        Port_Log("draw: %s is kept in frame buffer %d (%ux%u)", what, *fb, w, h);
    } else {
        Fast::FBInfo& info = gfx->mFrameBuffers[*fb];
        if (info.applied_width != w || info.applied_height != h) {
            gfx->mRapi->UpdateFramebufferParameters(*fb, w, h, 1, true, true, true, true);
            info.orig_width = info.applied_width = info.native_width = w;
            info.orig_height = info.applied_height = info.native_height = h;
            Port_Log("draw: %s's frame buffer is now %ux%u", what, w, h);
        }
    }
    gfx->mRapi->CopyFramebuffer(*fb, src, 0, 0, (int)w, (int)h, 0, 0, (int)w, (int)h);
    gfx->RegisterFbTexture(texture, *fb);
    return true;
}

bool KeepFrame(const void* texture, int buffer) {
    return CopyAndShow(&sSnapshotFb, sLastFrameFbs[buffer & 1], texture, "the pause snapshot");
}

// U39: the frame drawn last (the game is building the next one), for a frame that draws nothing
bool HoldFrame(const void* texture) {
    return sDrawnFb >= 0 && CopyAndShow(&sHeldFb, sDrawnFb, texture, "the held frame");
}

void DropFrame(const void* texture) {
    if (auto gfx = sWindow->GetInterpreterWeak().lock()) gfx->UnregisterFbTexture(texture);
}

// A pending screenshot: read the last frame back (RGBA5551, top row first) and save it.
void TakeScreenshot() {
    auto gfx = sWindow->GetInterpreterWeak().lock();
    if (!gfx) return;
    // research knob (2026-11-02): AMANN_SHOT_DIRECT=1 reads the picture Fast3D drew into (its game frame buffer)
    // instead of the port's copy, to tell a copy that misses something from a frame that never had it
    static const bool direct = getenv("AMANN_SHOT_DIRECT") != nullptr;
    if (direct) {
        int fb = gfx->mRendersToFb ? gfx->mGameFb : 0;
        u32 w = gfx->mCurDimensions.width, h = gfx->mCurDimensions.height;
        std::vector<u16> pixels((size_t)w * h);
        gfx->mRapi->ReadFramebufferToCPU(fb, w, h, pixels.data());
        Port_Log("screenshot: read directly from frame buffer %d (renders to a frame buffer: %d)", fb, (int)gfx->mRendersToFb);
        Port_ScreenshotSave(pixels.data(), w, h);
        return;
    }
    auto it = gfx->mFrameBuffers.find(sDrawnFb);
    if (it == gfx->mFrameBuffers.end()) return;
    u32 w = it->second.applied_width, h = it->second.applied_height;
    std::vector<u16> pixels((size_t)w * h);
    gfx->mRapi->ReadFramebufferToCPU(sDrawnFb, w, h, pixels.data());
    Port_ScreenshotSave(pixels.data(), w, h);
}

// Fast3D maps the game's screen coordinates (viewport, scissor, rectangles) from the video mode's size:
// 320x240, or 512x240 in High Resolution (Graphics::SetGfxMode; the same 4:3 picture on a TV).
void FollowVideoMode() {
    u16 w = Graphics::GetHRes(), h = Graphics::GetVRes();
    if (w == sNativeW && h == sNativeH) return;
    if (auto gfx = sWindow->GetInterpreterWeak().lock()) {
        gfx->SetNativeDimensions(w, h);
        Port_Log("draw: the game's screen is %ux%u", w, h);
        sNativeW = w;
        sNativeH = h;
    }
}

// The frame's size over the game's screen's (stage F2: the sharp 2D copies pick their k from it); logged when it
// changes (the window resized, a script's `render`).
void FollowFrameScale() {
    auto gfx = sWindow->GetInterpreterWeak().lock();
    if (!gfx || sNativeW == 0 || sNativeH == 0) return;
    static u32 lastW = 0, lastH = 0, lastNativeW = 0, lastNativeH = 0;
    u32 w = gfx->mCurDimensions.width, h = gfx->mCurDimensions.height;
    if (w == lastW && h == lastH && sNativeW == lastNativeW && sNativeH == lastNativeH) return;
    lastW = w;
    lastH = h;
    lastNativeW = sNativeW;
    lastNativeH = sNativeH;
    // the 2D is drawn 4:3-centred whatever the frame's shape (Fast3D narrows it back), so its width is the 4:3
    // width inside the frame (stage H); the sharp copies pick their k from these
    float w43 = (float)h * 4.0f / 3.0f;
    if (w43 > (float)w) w43 = (float)w;
    Port_Image2DSetFrameScale(w43 / sNativeW, (float)h / sNativeH);
    Port_PictureSetFrame(w, h);
    Port_Log("draw: the frame is %ux%u (%.3f:1), the 2D %.3f x %.3f of the game's screen; picture %s, the camera's "
             "aspect x %.3f; window viewport %dx%d", w, h, (float)w / h, w43 / sNativeW, (float)h / sNativeH,
             Port_PictureIsWide() ? "wide" : "4:3", Port_PictureAspectFactor(), gfx->mGameWindowViewport.width,
             gfx->mGameWindowViewport.height);
}

} // namespace

void Port_DrawStart(std::shared_ptr<Fast::Fast3dWindow> window, bool walk) {
    sWindow = std::move(window);
    sWalk = walk;
    // the "last frame" buffers: 320x240 scaled with the render resolution (resize), as the game's picture is
    if (auto gfx = sWindow->GetInterpreterWeak().lock()) {
        sLastFrameFbs[0] = gfx->CreateFrameBuffer(320, 240, 320, 240, true);
        sLastFrameFbs[1] = gfx->CreateFrameBuffer(320, 240, 320, 240, true);
        Port_GfxSetLastFrameBuffer(sLastFrameFbs[0]);
        Port_ScreenshotSetAvailable(true);
        Port_TexSetTaken(true);   // freed and changed texture memory is dropped from the cache each frame
        Port_GfxSetReadback(PixelDepth, LastFrame);
        Port_GfxSetKeepFrame(KeepFrame, DropFrame);   // U38
        Port_GfxSetHoldFrame(HoldFrame);              // U39
        Port_Log("draw: the frames are copied to frame buffers %d and %d", sLastFrameFbs[0], sLastFrameFbs[1]);
    }
}

static bool sSkip = false;   // T1 turbo (port/tools.h)

void Port_DrawTask(OSScTask* task) {
    // the copy goes to the buffer that stands for the game's frame buffer this frame draws into
    int buffer = task->framebuffer == Graphics::GetFrameBuffer(1) ? 1 : 0;
    if (sLastFrameFbs[buffer] >= 0) Port_GfxSetLastFrameBuffer(sLastFrameFbs[buffer]);
    Gfx* frame = Port_GfxWrapFrame((Gfx*)task->list.t.data_ptr);
    if (sWalk) Port_GfxWalkFrame(task, frame);
    if (sDrewThisRetrace) {
        if (sCounts.twice++ < 10) Port_Log("draw: a second game frame in one retrace");
    }
    FollowVideoMode();
    Port_SetPhase("dropping changed textures (port/gfx_draw.cpp)");
    DropChangedTextures();
    if (sSkip) {   // T1 turbo: this retrace's frame is not drawn (the last of the frame's retraces is)
        sCounts.skipped++;
        Port_SetPhase("the game's retrace");
        sDrewThisRetrace = true;
        return;
    }
    Port_SetPhase("drawing a game frame (Fast3D)");
    auto drawStart = std::chrono::steady_clock::now();
    bool drawn = sWindow->DrawAndRunGraphicsCommands(frame, {});
    sCounts.lastDrawMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - drawStart).count();
    if (drawn) {
        sCounts.drawn++;
        sDrawnFb = sLastFrameFbs[buffer];
        Port_GfxBufferDrawn(buffer);   // (Q62: a world-only frame drawn, port/gfx_readback.h)
        static const bool snapLog = getenv("AMANN_SNAPSHOT_LOG") != nullptr;   // (Q62: which frame went where)
        if (snapLog) Port_Log("snapshot log: a frame drawn into buffer %d (draw %u)", buffer, (unsigned)sCounts.drawn);
        static const bool thumbs = getenv("AMANN_FRAME_LOG") != nullptr;
        if (thumbs) {
            if (auto gfx = sWindow->GetInterpreterWeak().lock()) {
                if (gfx->mFrameBuffers.find(sDrawnFb) != gfx->mFrameBuffers.end()) {
                    sThumb.resize(kPortThumbW * kPortThumbH);
                    gfx->mRapi->ReadFramebufferToCPU(sDrawnFb, kPortThumbW, kPortThumbH, sThumb.data());
                }
            }
        }
        FollowFrameScale();
        Port_GfxReadbackNewFrame();   // the kept last frame is out of date (port/gfx_readback.h)
        Port_SetPhase("taking a screenshot");
        Port_ReportTakePending();   // (stage J: F11's report, its screenshot asked for here)
        if (Port_ScreenshotPending()) TakeScreenshot();
    } else {
        sCounts.dropped++;
    }
    Port_SetPhase("the game's retrace");
    sDrewThisRetrace = true;
}

void Port_DrawSetSkip(bool skip) {
    sSkip = skip;
}

void Port_DrawEndRetrace(u32 retrace) {
    if (sSkip) {   // (turbo: no GUI-only frame either)
        sDrewThisRetrace = false;
        return;
    }
    if (!sDrewThisRetrace) {
        if (sCounts.guiOnly++ < 10) Port_Log("retrace %u: no game frame (GUI only)", retrace);
        Port_SetPhase("drawing the GUI only (Fast3D)");
        sWindow->DrawAndRunGraphicsCommands(sEmptyFrame, {});
    }
    sDrewThisRetrace = false;
}

Port_DrawCounts Port_GetDrawCounts() { return sCounts; }
const std::vector<u16>& Port_DrawThumb() { return sThumb; }
