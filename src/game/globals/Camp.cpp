// =============================================================================
// Data of src/game/Camp.cpp (making camp)
//
// build_rom.sh can't place a file's .data yet, so Camp.cpp only declares
// these. Move them back into Camp.cpp once it can. Values from the debug
// build's pseudocode (check them against Rev 1 when this is built).
// System: game. Globals: campfireScenes, dialoug_voxel_flagAs.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   campfireScenes at 0x800D79F4 (ROM 0xD85F4)
//   dialoug_voxel_flagAs at 0x800D79E0 (ROM 0xD85E0)
// =============================================================================

#include "globals.h"
#include "borg/Borgindecies.h"
#include "game/Flagindecies.h"

// Borg13 dialogues that are campfire scenes, ends with -1.
s32 campfireScenes[10] = {0x03cc, 0x049c, 0x049d, 0x04a0, 0x04a1, 0x04aa, 0x04eb, 0x03d2,
                          BORG13_CampSafe, -1};

// Event flags of the camp dialogues placed on maps, ends with 0xFFFF.
u16 dialoug_voxel_flagAs[9] = {FLAG_5056, FLAG_5150, FLAG_5151, FLAG_5154, FLAG_5155, FLAG_5163,
                               FLAG_5191, FLAG_5011, 0xFFFF};
