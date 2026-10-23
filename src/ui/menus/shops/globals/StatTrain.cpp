// =============================================================================
// Data of src/ui/menus/StatTrain.cpp (stat training)
//
// build_rom.sh can't place a file's .data yet, so StatTrain.cpp only declares
// it. Move it back into StatTrain.cpp once it can. This file is not built yet.
// ROM (.data, Rev 1; rom = address - 0x80000400 + 0x1000):
//   stat_EXP_price at 0x800DEA90 (ROM 0xDF690)
// =============================================================================

#include "globals.h"

// The XP price of the stat being confirmed (set by Confirm, paid by Purchase).
u32 stat_EXP_price = 0;
