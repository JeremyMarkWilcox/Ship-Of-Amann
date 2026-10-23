// =============================================================================
// Global variables that used to be defined in ContPakInit.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: save files. Globals: contCheckSwitch, init_controller_data, controller_romstring, init_controller_flag.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   contCheckSwitch at 0x800E3150 (ROM 0xE3D50)
//   init_controller_data at 0x800E3154 (ROM 0xE3D54)
//   controller_romstring at 0x800E3158 (ROM 0xE3D58)
//   init_controller_flag at 0x800E315C (ROM 0xE3D5C)
// =============================================================================

#include "save/contpak/ContPakInit.h"

s32 contCheckSwitch=0;

u32 init_controller_data=3;

char** controller_romstring=NULL; //TODO: create enums and macro Id'ing strings.

u8 init_controller_flag=0;
