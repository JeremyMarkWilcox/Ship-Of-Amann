// =============================================================================
// Global variables that used to be defined in itemDB.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game databases. Globals: gItemDBp.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gItemDBp at 0x800E29C0 (ROM 0xE35C0)
// =============================================================================

#include "data/itemDB.h"

ItemDB* gItemDBp=NULL;
