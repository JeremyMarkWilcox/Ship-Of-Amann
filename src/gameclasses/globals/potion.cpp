// =============================================================================
// Global variables that used to be defined in potion.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game classes. Globals: potion_names.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   potion_names at 0x800E2FF0 (ROM 0xE3BF0)
// =============================================================================

#include "gameclasses/potion.h"

char** potion_names=NULL; //names of Potions are Romcopied in.
