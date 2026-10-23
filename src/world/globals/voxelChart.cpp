// =============================================================================
// Global variables that used to be defined in voxelChart.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
// ROM: Rev 1 RAM addresses, read from the ROM's own instructions (for a variable in .data
// the ROM offset is RAM - 0x7FFFF400; .bss variables have no bytes in the ROM):
//   voxelChartIndex: 0x800E0AB0
//   VoxelChartVar: 0x800E0AB2
//   voxelChart: 0x800E0AB4
//   voxelChartIndecies: 0x800E0B98
// =============================================================================

#include "world/voxelChart.h"

u8 voxelChartIndex=0;

u16 VoxelChartVar=0;

VoxelChartEntry voxelChart[VCHARTCOUNT]={0};

u8 voxelChartIndecies[VCHARTCOUNT]={0};
