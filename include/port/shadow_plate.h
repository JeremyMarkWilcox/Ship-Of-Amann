// PORT (U69, Jeremy 2026-11-28: "you generate a clean square box sometimes when we could always use this png instead
// so it looks more interesting"): the port's own dark boxes behind its notes drawn as the game's soft, ragged shadow
// picture (BORG8_ContPakBGShad, #229: the Controller Pak window's shadow), stretched over the box with its soft edge
// around it, instead of a plain rectangle: the menus' BACK, "Autosaving", the conversation skip bar, the quest
// guide's hint on the map, the controls pop-up. A mod's painted #229 is drawn the same way (an HD picture).
#pragma once

#include "typedefs.h"

// The plate over (x0, y0)-(x1, y1) in the game's screen pixels (its solid middle there, the soft edge past it), in
// black (the picture's grey multiplied by black: U69b, Jeremy "closer to black") at `alpha` (0-255). Inside the caller's 2D drawing; the side scope moves it as any picture.
Gfx* Port_ShadowPlate(Gfx* g, float x0, float y0, float x1, float y1, u8 alpha);
// (U76) The same plate in a colour: drawn from a white copy of the picture (its see-through kept), so the colour shows
// as itself (TURN ORDER's rims: the party blue, enemies red).
Gfx* Port_ShadowPlateTinted(Gfx* g, float x0, float y0, float x1, float y1, u8 r, u8 gr, u8 b, u8 alpha);
