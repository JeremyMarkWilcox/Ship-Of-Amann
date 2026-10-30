// =============================================================================
// Global variables that used to be defined in vobjects.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
// ROM: Rev 1 RAM addresses, read from the ROM's own instructions (for a variable in .data
// the ROM offset is RAM - 0x7FFFF400; .bss variables have no bytes in the ROM):
//   gVoxelUseFuncs: 0x800DA430
//   gVoxelProxFuncs: 0x800DA464
//   gVoxelFuncs2: 0x800DA498
//   teleportTimestamp: 0x800DA4CC
//   RangerIngredientFloat: 0x800DA510
//   only_TP_active: 0x800DA518
// =============================================================================

#include "world/vobjects.h"

// PORT (N2): 13 entries as the ROM's (0x800DA430-0x800DA464 holds 13 words), one per object kind: the decomp's table
// had 11, without the teleporter (7) and the camera (8), so using a door through it (the trap menu going on with a
// disarmed door, the `use` tool) ran the dialogue function on a teleporter and crashed.
VoxelUse gVoxelUseFuncs[]={
  Voxel_func_NOOP,         // 0 scene
  loot_func,               // 1 container
  Voxel_func_NOOP,         // 2 light
  Voxel_func_NOOP,         // 3 audio
  Voxel_func_NOOP,         // 4 wander node
  monsterpary_func,        // 5 monster party
  Voxel_func_NOOP,         // 6 reference point
  teleporter_func,         // 7 teleporter
  Voxel_func_NOOP,         // 8 camera
  dialouge_vobject_func,   // 9 dialogue
  trigger_vobject_func,    // 10 trigger
  savepoint_func,          // 11 save point
  Voxel_func_NOOP          // 12 code
};

VoxelProx gVoxelProxFuncs[]={
  VoxelObj_Ret0,
  container_obj_check,
  VoxelObj_Ret0,
  VoxelObj_Ret0,
  VoxelObj_Ret0,
  monsterparty_obj_check,
  VoxelObj_Ret0,
  teleporter_obj_check,
  VoxelObj_Ret0,
  dialoug_obj_check,
  trigger_obj_check,
  savepoint_prox_check,
  VoxelObj_Ret0
};

VoxelFunc2 gVoxelFuncs2[]={
  scene_object_check,
  exploding_container_check,
  check_reference_object,
  check_reference_object,
  check_reference_object,
  some_monster_check,
  check_reference_object,
  TP_lock_secret_check,
  check_reference_object,
  some_dialouge_trigger_check,
  some_trigger_check,
  savepoint_appear_check,
  check_reference_object
};

float RangerIngredientFloat=0;

u32 pad800e8f04=0; //4 bytes between global vars. unused.

u32 only_TP_active=false; //disables any non-teleporting map objects if set. still in retail game

u32 teleportTimestamp;
