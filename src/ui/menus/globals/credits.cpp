// =============================================================================
// Global variables of widget/credits (src/ui/menus/Credits.cpp)
//
// Credits.cpp only declares them (extern) because build_rom.sh can't place a
// file's .data/.bss yet. Move this definition there once it can.
// This file is not built yet.
// ROM: no code here; these variables live in the ROM's data block (.data/.bss).
// =============================================================================

#include "typedefs.h"

u32 creditsTheEndShown = false;   // "THE END" has been linked to the credits
