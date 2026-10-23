// =============================================================================
// Data of src/ui/menus/SkillTrain.cpp (the skill trainer)
//
// build_rom.sh can't place a file's .data yet, so SkillTrain.cpp only declares
// these. Move them back into SkillTrain.cpp once it can. Values from the
// pseudocode (WidgetSkillTrain::Confirm also sets them before each use).
// This file is not built yet.
// ROM (.data, Rev 1; rom = address - 0x80000400 + 0x1000):
//   gold_train_price at 0x800DEA70 (ROM 0xDF670)
//   exp_train_price at 0x800DEA74 (ROM 0xDF674)
// =============================================================================

#include "globals.h"

// The price of the lesson being confirmed (set by Confirm, paid by Purchase).
u32 gold_train_price = 200;
u32 exp_train_price = 0;
