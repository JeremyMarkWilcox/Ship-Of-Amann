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
// (B132) When the program didn't draw the frame asked for (Windows skipped it), the buffer has an older one: the other
// buffer is read then; and for a menu's picture the one that has the world alone (below).
bool Port_GfxLastFrame(u16* rgba5551, u32 width, u32 height, int buffer);
int Port_GfxLastRead();   // the buffer it read last

// PORT (stage U38): the pause snapshot at the render resolution. The game's snapshot (GetSnapshot_) is the last frame
// read back at 320x240 in 16-bit colour and stretched over the window behind the pause menu, a shop, a trainer and
// the battle results: the world went soft and banded the moment one opened. The program keeps a copy of the same
// frame on the GPU, at the resolution it was drawn at (in a wide window the whole wide frame), and the snapshot's
// draw shows that copy in its place (src/borg/Image.cpp); the 320x240 picture is still made (the dimming, the
// fallback). `texture`: the snapshot's pixels, the address its draws load. Kept: the frame the game read last
// (Port_GfxLastFrame's buffer). False (and nothing kept) without the program (the Linux checks) or with
// AMANN_SNAPSHOT_320=1 (the game's own picture, to compare).
typedef bool (*Port_KeepFrameFn)(const void* texture, int buffer);
typedef void (*Port_DropFrameFn)(const void* texture);
void Port_GfxSetKeepFrame(Port_KeepFrameFn keep, Port_DropFrameFn drop);
bool Port_GfxKeepFrame(const void* texture);
// Before the snapshot's pixels are freed (their memory may become another texture).
void Port_GfxDropFrame(const void* texture);
// The snapshot's draw: is there a kept copy for these pixels (the snapshot's, or the held frame's)?
bool Port_GfxIsKeptFrame(const void* texture);

// PORT (stage U39): the last frame drawn, held for a frame that draws nothing (port/held_frame.h): the program
// copies it on the GPU and shows that copy for `texture`. False without the program.
typedef bool (*Port_HoldFrameFn)(const void* texture);
void Port_GfxSetHoldFrame(Port_HoldFrameFn hold);
bool Port_GfxHoldFrame(const void* texture);

// A new frame was drawn: the kept last frame is out of date (port/gfx_draw.cpp, after each frame).
void Port_GfxReadbackNewFrame();

// PORT (Q62, Q64, 2026-11-25): the frames of the world alone drawn before a menu's picture. The game marks the frame
// it builds as one (Port_GfxWorldFrame), the frame's task notes it for its buffer (Port_GfxTaskBuilt, in
// Graphics::CreateTask) and the program, when it has drawn the task, keeps it as that buffer's state
// (Port_GfxBufferDrawn). A frame the program doesn't draw leaves its buffer's older frame there.
// (B132, 2026-12-22) Port_GfxWorldFrameDrawn: one of the last `built` frames, all of the world alone, has been drawn,
// whichever buffer it went to; the picture is then read from that one (Port_GfxLastFrame: the buffer asked for if it
// has one, else the other). The game draws at least two and goes on until there is one, kPortWorldFramesMax at most
// (half a second). At first both buffers had to have one, six frames were the most, and the picture was read from the
// buffer asked for whatever was in it: when Windows skips frames in a row (catching up after a slow one, such as the
// graphics driver's first use of something) or every other one (a PC that can't draw 60 a second: one buffer then
// gets them all), the HUD showed round the menu, or an older picture. Without the program (the Linux checks) always
// true.
const int kPortWorldFramesMax = 30;
void Port_GfxWorldFrame();
void Port_GfxTaskBuilt(int buffer);
void Port_GfxBufferDrawn(int buffer);
bool Port_GfxWorldFrameDrawn(int built);
void Port_GfxWorldResetForCheck();   // (the data check: nothing built or drawn yet)
