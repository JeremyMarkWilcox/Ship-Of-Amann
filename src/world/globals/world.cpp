// =============================================================================
// Global variables that used to be defined in world.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
// ROM: Rev 1 RAM addresses, read from the ROM's own instructions (for a variable in .data
// the ROM offset is RAM - 0x7FFFF400; .bss variables have no bytes in the ROM):
//   humidity_labels: 0x800E3060
//   timeofday_labels: 0x800E3064
//   moon_phase_labels: 0x800E3068
//   dark_storm_labels: 0x800E306C
//   weekday_labels: 0x800E3070
//   terrain_labels: 0x800E3074
//   precip_labels: 0x800E3078
//   TerrainPointer: 0x800E307C
// =============================================================================

#include "world/world.h"

char** humidity_labels=NULL;

char** timeofday_labels=NULL;

char** moon_phase_labels=NULL;

char** dark_storm_labels=NULL;

char** weekday_labels=NULL;

char** terrain_labels=NULL;

char** precip_labels=NULL;

TerrainStruct* TerrainPointer=NULL;
