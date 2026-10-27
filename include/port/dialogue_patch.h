// PORT (stage K11f): fixes to the game's dialogue data, applied when a dialogue file loads. Code: src/port/dialogue_patch.cpp.
//
// Each fix names the file and line it changes and what the line holds in the ROM; a line that doesn't hold that is left
// alone (another release of the data, or the fix already made: a loaded file can be handed out again from the cache).

#pragma once

#include "typedefs.h"

struct Borg13Data;

// Apply the fixes for dialogue file `index` to its loaded script. Returns how many lines it changed.
int Port_PatchDialogue(u32 index, Borg13Data* dat);
