// =============================================================================
// Global variables that used to be defined in entity.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game classes. Globals: Spell_error_labels.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   Spell_error_labels at 0x800E2C40 (ROM 0xE3840)
// =============================================================================

#include "gameclasses/entity.h"

char** Spell_error_labels=NULL;
