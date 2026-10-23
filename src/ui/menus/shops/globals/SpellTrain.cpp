// =============================================================================
// Data of src/ui/menus/SpellTrain.cpp (the spell trainer)
//
// build_rom.sh can't place a file's .data yet, so SpellTrain.cpp only declares
// these. Move them back into SpellTrain.cpp once it can. Values from the
// pseudocode (WidgetSpellTrain::Confirm also sets them before each use).
// This file is not built yet.
// ROM (.data, Rev 1; rom = address - 0x80000400 + 0x1000):
//   gold_magic_price at 0x800DEA80 (ROM 0xDF680)
//   exp_magic_price at 0x800DEA84 (ROM 0xDF684)
// =============================================================================

#include "globals.h"

// The price of the lesson being confirmed (set by Confirm, paid by Purchase).
u32 exp_magic_price = 0;
u32 gold_magic_price = 0;
