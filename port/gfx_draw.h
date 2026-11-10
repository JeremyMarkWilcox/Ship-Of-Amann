// The program's graphics handler (stage A5 G3; Windows, libultraship). Code: port/gfx_draw.cpp.
//
// The scheduler calls Port_DrawTask for each graphics task the game sends (Port_SchedSetHandlers), inside the
// retrace: the frame is drawn there and then, before the task's done message goes back to the game, as on the N64
// (the game reads its depth buffer in that message: the lens flare, G6). One game frame is one window frame.

#pragma once

#include <memory>
#include <vector>
#include "typedefs.h"

namespace Fast {
class Fast3dWindow;
}

// walk: also walk each frame's display list (scripted runs; port/gfx_walk.h).
void Port_DrawStart(std::shared_ptr<Fast::Fast3dWindow> window, bool walk);
// The scheduler's graphics handler: wrap the game's list (port/gfx_frame.h), walk it if asked, give Fast3D the
// game's screen size for the current video mode, draw.
void Port_DrawTask(OSScTask* task);
// After each retrace: if the game sent no frame, draw libultraship's GUI over an empty frame so the window
// (and the debug panel) keep going. Rare (the game sends a frame every retrace); counted and logged.
void Port_DrawEndRetrace(u32 retrace);
void Port_DrawSetSkip(bool skip);   // T1 turbo: the next game frames are not drawn (port/tools.h)

struct Port_DrawCounts {
    u32 drawn;     // game frames drawn
    u32 dropped;   // game frames libultraship skipped (its frame wasn't ready)
    u32 guiOnly;   // retraces with no game frame (GUI over an empty frame)
    u32 twice;     // retraces with more than one game frame
    u32 skipped;   // game frames not drawn under turbo (stage T1)
    float lastDrawMs;   // the last game frame's DrawAndRunGraphicsCommands, in ms (with the present; the frame log)
};
Port_DrawCounts Port_GetDrawCounts();
// The frame-time log (AMANN_FRAME_LOG, port/main.cpp): each drawn game frame read back at 80x60 (RGBA5551, top row
// first) from the port's copy of it; empty until a frame is drawn with the log on.
constexpr int kPortThumbW = 80, kPortThumbH = 60;
const std::vector<u16>& Port_DrawThumb();
