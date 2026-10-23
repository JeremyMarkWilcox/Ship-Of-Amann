// =============================================================================
// Global variables that used to be defined in spells.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game classes. Globals: aspect_labels, magic_school_labels.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   aspect_labels at 0x800E3010 (ROM 0xE3C10)
//   magic_school_labels at 0x800E3014 (ROM 0xE3C14)
// =============================================================================

#include "gameclasses/spells.h"

char** aspect_labels=NULL;

char** magic_school_labels=NULL;
