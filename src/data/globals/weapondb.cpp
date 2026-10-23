// =============================================================================
// Global variables that used to be defined in weapondb.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game databases. Globals: gWeaponsDB.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gWeaponsDB at 0x800E2BC0 (ROM 0xE37C0)
// =============================================================================

#include "data/weapondb.h"

WeaponDB* gWeaponsDB=NULL;
