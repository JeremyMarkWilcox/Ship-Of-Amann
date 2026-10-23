// =============================================================================
// Global variables that used to be defined in CharStats.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game classes. Globals: Stat_labels, base_stat_cap, modded_stat_cap, stat_multiplier.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   Stat_labels at 0x800E3020 (ROM 0xE3C20)
//   base_stat_cap at 0x800E3024 (ROM 0xE3C24)
//   modded_stat_cap at 0x800E3040 (ROM 0xE3C40)
//   not used by our built code yet, so no address: stat_multiplier
// =============================================================================

#include "gameclasses/CharStats.h"

char** Stat_labels=NULL;

s32 base_stat_cap[STATCOUNT] = {30,30,30,40,30,90,40};

s32 modded_stat_cap[STATCOUNT] = {40,40,40,50,40,120,40};

s32 stat_multiplier[STATCOUNT] = {12,12,24,12,12,4,500};//by (stat+1)^2*stat_multiplier
