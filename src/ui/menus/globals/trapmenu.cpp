// =============================================================================
// Data of src/ui/menus/TrapMenu.cpp (the trap menu)
//
// build_rom.sh can't place a file's .data/.bss yet, so TrapMenu.cpp only
// declares this. Move it back into TrapMenu.cpp once it can.
// System: user interface. Globals: gCurrentTrapVoxel.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gCurrentTrapVoxel at 0x800E0AA0 (ROM 0xE16A0)
// =============================================================================

#include "ui/menus/trapMenu.h"

voxelObject* gCurrentTrapVoxel = NULL;   // the trapped object the menu is about
