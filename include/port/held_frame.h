// PORT (stage U39): a game frame that draws nothing keeps the last picture, as on the N64. Code:
// src/port/held_frame.cpp.
//
// The N64 never cleared its frame buffers: Graphics::StartDisplay clears only the depth buffer, and a frame that
// drew nothing left the buffer's last picture on the TV. Fast3D clears each frame to black, so every frame the game
// draws nothing in showed black. The game has such frames between its states: the map's last two before a menu
// (taking the picture: trek states 5-8) and the pause menu's last two (the window closed, leaving). Before and after
// every menu (the pause menu, a shop, the trainer, a chest, the battle results) the screen went black for two frames
// after the dim: a strobe (Jeremy, 2026-11-10; AMANN_FRAME_LOG's 80x60 copy of every frame showed the black ones).
// The game loop (Game.cpp) asks after each state's frame; the picture held is the last frame drawn, kept on the GPU
// by the program (port/gfx_readback.h).

#pragma once

#include "typedefs.h"

// Set by Graphics::StartDisplay: where its commands end (the game loop clears it before each state's frame).
extern Gfx* gPortStartDisplayEnd;

// After a state's frame: `start` is where its commands began, `g` where they end. When nothing was drawn (nothing,
// or only StartDisplay's depth clear), the last frame drawn is drawn again; returns the new end.
Gfx* Port_KeepPictureIfEmpty(Gfx* start, Gfx* g);
