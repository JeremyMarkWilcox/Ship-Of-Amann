// =============================================================================
// Global variables that used to be defined in combat/CombatCamera.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
// ROM: Rev 1 RAM addresses, read from the ROM's own instructions (for a variable in .data
// the ROM offset is RAM - 0x7FFFF400; .bss variables have no bytes in the ROM):
//   camera_PlayerData_A: 0x800E3290
//   camera_PlayerData_B: 0x800E3294
//   camera_PlayerData_flag: 0x800E3298
//   gCameraCombatStartFlag: 0x800E329A
//   (the others are not used by a finished file yet; their names keep the v1.0 addresses)
// =============================================================================

#include "combat/CombatCamera.h"

playerData* camera_PlayerData_A=NULL;

playerData* camera_PlayerData_B=NULL;

u16 camera_PlayerData_flag=false;

u16 gCameraCombatStartFlag=false;

u16 combatCameraFlag2=false;

float FLOAT_800f1de0=0;

s16 SHORT_800f1de4=-1;
