// =============================================================================
// Global variables that used to be defined in SaveEntity.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: save files. Globals: gSaveEntity.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gSaveEntity at 0x800DA520 (ROM 0xDB120)
// =============================================================================

#include "save/SaveEntity.h"

CharSheet** gSaveEntity=NULL;
