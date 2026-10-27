// PORT (stage K11k): fixes to the game's map objects, applied when a map (Borg 9) file loads. Code:
// src/port/map_patch.cpp.
//
// Each fix names the map file, the object and the value it has in the ROM; an object that doesn't read so is left
// alone. Maps load as private copies (loadBorg9 sets the Borg flag), so the fixes are made on every load.

#pragma once

#include "typedefs.h"

struct Borg9Data;

// Apply the fixes for map file `index` to its loaded objects. Returns how many values it changed.
int Port_PatchMap(u32 index, Borg9Data* map);

// The event flags the fixes give out (taken from flags nothing else uses: the data check lists them), for the check.
int Port_MapPatchFlagCount();
u16 Port_MapPatchFlag(int i);
