// =============================================================================
// Global variables that used to be defined in dialougEnt.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game databases. Globals: gDialogEntityDBp.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gDialogEntityDBp at 0x800E0D30 (ROM 0xE1930)
// =============================================================================

#include "data/dialougEnt.h"

DialogEntityDB* gDialogEntityDBp;
