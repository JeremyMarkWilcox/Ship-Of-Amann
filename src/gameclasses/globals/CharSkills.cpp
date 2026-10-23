// =============================================================================
// Global variables that used to be defined in CharSkills.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game classes. Globals: skill_strings, weapon_strings.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   skill_strings at 0x800E3000 (ROM 0xE3C00)
//   weapon_strings at 0x800E3004 (ROM 0xE3C04)
// =============================================================================

#include "gameclasses/CharSkills.h"

char** skill_strings;

char** weapon_strings;
