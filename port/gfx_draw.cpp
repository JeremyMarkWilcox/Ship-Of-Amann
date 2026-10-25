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
#include "port/tex_cache.h"

#include <algorithm>

#include <vector>

namespace {

std::shared_ptr<Fast::Fast3dWindow> sWindow;
bool sWalk = false;
bool sDrewThisRetrace = false;
u16 sNativeW = 0, sNativeH = 0;   // the size Fast3D was last given
Port_DrawCounts sCounts = {};
Gfx sEmptyFrame[] = { gsSPEndDisplayList() };
int sLastFrameFb = -1;   // the drawn frame is copied here (port/gfx_frame.h), at the render resolution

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

// How much of a read-back picture is black (A5 G8: the game's reads came back all black on Windows; diagnosis).
double BlackPercent(const u16* p, size_t n) {
    size_t black = 0;
    for (size_t i = 0; i < n; i++) black += (p[i] >> 1) == 0;
    return n ? 100.0 * black / n : 0.0;
}

// The last frame drawn (the last-frame buffer), scaled to width x height.
bool LastFrame(u16* rgba5551, u32 width, u32 height) {
    auto gfx = sWindow->GetInterpreterWeak().lock();
    if (!gfx) {
        Port_Log("read-back: no Fast3D interpreter");
        return false;
    }
    auto it = gfx->mFrameBuffers.find(sLastFrameFb);
    if (it == gfx->mFrameBuffers.end()) {
        Port_Log("read-back: no last-frame buffer %d", sLastFrameFb);
        return false;
    }
    gfx->mRapi->ReadFramebufferToCPU(sLastFrameFb, width, height, rgba5551);
    // (diagnosis, A5 G8) the same buffer read at its own size, as a screenshot reads it
    u32 w = it->second.applied_width, h = it->second.applied_height;
    std::vector<u16> full((size_t)w * h);
    gfx->mRapi->ReadFramebufferToCPU(sLastFrameFb, w, h, full.data());
    Port_Log("read-back: buffer %d, %ux%u: at %ux%u %.1f%% black, at its own size %.1f%% black", sLastFrameFb, w, h,
             width, height, BlackPercent(rgba5551, (size_t)width * height), BlackPercent(full.data(), full.size()));
    return true;
}

// A pending screenshot: read the last frame back (RGBA5551, top row first) and save it.
void TakeScreenshot() {
    auto gfx = sWindow->GetInterpreterWeak().lock();
    if (!gfx) return;
    auto it = gfx->mFrameBuffers.find(sLastFrameFb);
    if (it == gfx->mFrameBuffers.end()) return;
    u32 w = it->second.applied_width, h = it->second.applied_height;
    std::vector<u16> pixels((size_t)w * h);
    gfx->mRapi->ReadFramebufferToCPU(sLastFrameFb, w, h, pixels.data());
    std::vector<u16> small(320 * 240);   // (diagnosis, A5 G8) a game-sized read right after drawing
    gfx->mRapi->ReadFramebufferToCPU(sLastFrameFb, 320, 240, small.data());
    Port_Log("read-back at a screenshot: buffer %d, %ux%u %.1f%% black, at 320x240 %.1f%% black", sLastFrameFb, w, h,
             BlackPercent(pixels.data(), pixels.size()), BlackPercent(small.data(), small.size()));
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

} // namespace

void Port_DrawStart(std::shared_ptr<Fast::Fast3dWindow> window, bool walk) {
    sWindow = std::move(window);
    sWalk = walk;
    // the "last frame" buffer: 320x240 scaled with the render resolution (resize), as the game's picture is
    if (auto gfx = sWindow->GetInterpreterWeak().lock()) {
        sLastFrameFb = gfx->CreateFrameBuffer(320, 240, 320, 240, true);
        Port_GfxSetLastFrameBuffer(sLastFrameFb);
        Port_ScreenshotSetAvailable(true);
        Port_TexSetTaken(true);   // freed and changed texture memory is dropped from the cache each frame
        Port_GfxSetReadback(PixelDepth, LastFrame);
        Port_Log("draw: the last frame is copied to frame buffer %d", sLastFrameFb);
    }
}

void Port_DrawTask(OSScTask* task) {
    Gfx* frame = Port_GfxWrapFrame((Gfx*)task->list.t.data_ptr);
    if (sWalk) Port_GfxWalkFrame(task, frame);
    if (sDrewThisRetrace) {
        if (sCounts.twice++ < 10) Port_Log("draw: a second game frame in one retrace");
    }
    FollowVideoMode();
    Port_SetPhase("dropping changed textures (port/gfx_draw.cpp)");
    DropChangedTextures();
    Port_SetPhase("drawing a game frame (Fast3D)");
    if (sWindow->DrawAndRunGraphicsCommands(frame, {})) {
        sCounts.drawn++;
        Port_GfxReadbackNewFrame();   // the kept last frame is out of date (port/gfx_readback.h)
        Port_SetPhase("taking a screenshot");
        if (Port_ScreenshotPending()) TakeScreenshot();
    } else {
        sCounts.dropped++;
    }
    Port_SetPhase("the game's retrace");
    sDrewThisRetrace = true;
}

void Port_DrawEndRetrace(u32 retrace) {
    if (!sDrewThisRetrace) {
        if (sCounts.guiOnly++ < 10) Port_Log("retrace %u: no game frame (GUI only)", retrace);
        Port_SetPhase("drawing the GUI only (Fast3D)");
        sWindow->DrawAndRunGraphicsCommands(sEmptyFrame, {});
    }
    sDrewThisRetrace = false;
}

Port_DrawCounts Port_GetDrawCounts() { return sCounts; }
