// PORT: what the game reads back of the picture it drew (stage A5 G6). Code: src/port/gfx_readback.cpp.
//
// On the N64 the game read its own frame and depth buffers; on PC Fast3D draws into the GPU's, so the game's are
// never drawn into. Two things read them:
//   - the lens flare: the depth at the sun's pixel (appProc, the task's done message): 0xFFFC, the cleared value,
//     means nothing is in front. Port_GfxPixelDepth asks Fast3D for the depth of the frame just drawn.
//   - Graphics::getGfxLastFrame (the pause background, the save's picture): the last frame. Port_GfxLastFrame reads
//     the copy the frame wrapper makes of each drawn frame (port/gfx_frame.h), scaled to the game's screen.
// The program (port/gfx_draw.cpp) supplies both. Without one (the Linux test program, the check mode): the depth is
// 0xFFFC (nothing in front) and the last frame is black.

#pragma once

#include "typedefs.h"

typedef u16 (*Port_PixelDepthFn)(float x, float y);
typedef bool (*Port_LastFrameFn)(u16* rgba5551, u32 width, u32 height, int buffer);
void Port_GfxSetReadback(Port_PixelDepthFn depth, Port_LastFrameFn lastFrame);

// The depth (the N64's 16-bit z value, 0xFFFC = cleared) at (x, y) in the game's screen pixels, in the frame drawn.
u16 Port_GfxPixelDepth(float x, float y);
// The last frame drawn, width x height, as RGBA5551 values (native order), top row first. False (and black) if
// there is none.
// `buffer`: which of the game's two frame buffers (0 or 1: gGfxManager.bufferChoice) it reads. The game reads the one
// it is about to draw into, i.e. the frame from two frames back, not the last one (A5 G8: the frame just before a
// pause is an empty, black one; the N64 read the one before it, with the map). The program keeps a copy of each.
// A buffer is read once and kept until the next frame is drawn (the pause background and the save picture are read
// in the same retrace).
bool Port_GfxLastFrame(u16* rgba5551, u32 width, u32 height, int buffer);

// A new frame was drawn: the kept last frame is out of date (port/gfx_draw.cpp, after each frame).
void Port_GfxReadbackNewFrame();
