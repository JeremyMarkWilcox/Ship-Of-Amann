// =============================================================================
// Global variables that used to be defined in ZoneEngine.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
//
// System: world (the zone engine). Used by: world/ZoneEngine.cpp and its callers.
// ROM: none of its own; the values sit in the data block (not split yet).
// =============================================================================

#include "world/ZoneEngine.h"

s16 gPlayerRenderTimer=0;

s32 FreeZoneEngineTimestamp=-1;

s32 handeZoneEngineTimestamp=-2;

u16 engineZone_flag=1;

u16 gLoadOneZone=0; //Will force only the center map chunk to load.

u16 gSceneBoulder=0; // will replace "Scene" voxels with a boulder if set.

u16 voxel_index=0;

u16 voxel_counter=0;

u32 initZoneTimestamp=0;

u16 gZoneAudioReload=0;

u16 gFreeActorsCooldown=0;

u16 no_ExpPak_memcheck_flag=0;

u16 no_TP_vec3=0;

u16 gFreeZoneEngineTimer=0;

u16 gZoneMemCheckCooldown=0;

char** ground_labels=NULL;

u8 EnvPropBools[][2]={{0,0},{1,0},{1,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},
   {0,0},{0,0},{0,0},{0,0},{0,1},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},
   {0,0}};   // PORT (U6, sweep S-03): the 26th entry. InitEnvProps sets up 26 properties (collision triangles use
             // property 25) and the ROM's table had 25: the 26th read the next two bytes, 00 00 in the ROM, whatever
             // the compiler put there on PC
static_assert(sizeof(EnvPropBools) / sizeof(EnvPropBools[0]) == 26,
              "EnvPropBools: an entry for each of InitEnvProps' 26 properties (U6, B38: the ROM's table had 25)");

u16 voxel_index_number=0;

s16 voxel_index_timer=0;

voxelObject* voxel_index_pointer=NULL;

u16 retailTpFlag=0;

voxelObject bss_tele_obj;

vec3f vec3_800f5210;

voxelObject loadgame_tp_obj;
