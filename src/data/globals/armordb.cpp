// =============================================================================
// Global variables that used to be defined in armordb.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game databases. Globals: gArmorDBp.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gArmorDBp at 0x800E0C80 (ROM 0xE1880)
// =============================================================================

#include "data/armordb.h"

ArmorDB* gArmorDBp=NULL;
