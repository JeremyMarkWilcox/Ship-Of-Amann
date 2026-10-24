// The program's graphics handler (stage A5 G3): see gfx_draw.h.

#include "gfx_draw.h"

#include "fast/Fast3dWindow.h"
#include "fast/interpreter.h"
#include "engine/graphics.h"
#include "port/gfx_frame.h"
#include "port/gfx_walk.h"
#include "port/port_log.h"
#include "port/sched.h"
#include "port/screenshot.h"

#include <vector>

namespace {

std::shared_ptr<Fast::Fast3dWindow> sWindow;
bool sWalk = false;
bool sDrewThisRetrace = false;
u16 sNativeW = 0, sNativeH = 0;   // the size Fast3D was last given
Port_DrawCounts sCounts = {};
Gfx sEmptyFrame[] = { gsSPEndDisplayList() };
int sLastFrameFb = -1;   // the drawn frame is copied here (port/gfx_frame.h), at the render resolution

// A pending screenshot: read the last frame back (RGBA5551, top row first) and save it.
void TakeScreenshot() {
    auto gfx = sWindow->GetInterpreterWeak().lock();
    if (!gfx) return;
    auto it = gfx->mFrameBuffers.find(sLastFrameFb);
    if (it == gfx->mFrameBuffers.end()) return;
    u32 w = it->second.applied_width, h = it->second.applied_height;
    std::vector<u16> pixels((size_t)w * h);
    gfx->mRapi->ReadFramebufferToCPU(sLastFrameFb, w, h, pixels.data());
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
    if (sWindow->DrawAndRunGraphicsCommands(frame, {})) {
        sCounts.drawn++;
        if (Port_ScreenshotPending()) TakeScreenshot();
    } else {
        sCounts.dropped++;
    }
    sDrewThisRetrace = true;
}

void Port_DrawEndRetrace(u32 retrace) {
    if (!sDrewThisRetrace) {
        if (sCounts.guiOnly++ < 10) Port_Log("retrace %u: no game frame (GUI only)", retrace);
        sWindow->DrawAndRunGraphicsCommands(sEmptyFrame, {});
    }
    sDrewThisRetrace = false;
}

Port_DrawCounts Port_GetDrawCounts() { return sCounts; }
