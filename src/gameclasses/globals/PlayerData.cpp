// =============================================================================
// Global variables that used to be defined in PlayerData.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game classes. Globals: _bigw_flag, _balloon_flag, _flea_flag, ProcessPlayersTally, some_borg5, player_coords, map_shorts.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   _bigw_flag at 0x800DA4D0 (ROM 0xDB0D0)
//   _balloon_flag at 0x800DA4D4 (ROM 0xDB0D4)
//   _flea_flag at 0x800DA4D8 (ROM 0xDB0D8)
//   some_borg5 at 0x800DA4E0 (ROM 0xDB0E0)
//   player_coords at 0x800E6850 (zeroed memory, no bytes in the ROM)
//   map_shorts at 0x800E6868 (zeroed memory, no bytes in the ROM)
//   not used by our built code yet, so no address: ProcessPlayersTally
// =============================================================================

#include "gameclasses/PlayerData.h"

u32 _bigw_flag=0; //used for "!bigw" cheat

u32 _balloon_flag=0; //used for "!balloon" cheat

u32 _flea_flag=0;//used for "!flea" cheat

u16 ProcessPlayersTally=0;

u32 some_borg5= 0x25AA;

vec3f player_coords[2];

s16 map_shorts[2][2];
