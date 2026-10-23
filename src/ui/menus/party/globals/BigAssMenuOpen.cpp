// =============================================================================
// Data of src/ui/menus/BigAssMenuOpen.cpp (pause menu fade callbacks)
//
// build_rom.sh can't place a file's .data yet, so BigAssMenuOpen.cpp only
// declares this. This file is not built yet.
// ROM (.data, Rev 1; rom = address - 0x80000400 + 0x1000):
//   gPauseFadeRestart at 0x800DEA20 (ROM 0xDF620)
// =============================================================================

#include "typedefs.h"

// When set, PauseMenuClose1 starts the fade from alpha 0 (was DAT_800ed540).
u32 gPauseFadeRestart = true;
