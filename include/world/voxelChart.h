// The voxel chart: remembered results (dice rolls, skill levels) for map objects.
// Code: src/world/VoxelChart.cpp

#pragma once

#include "typedefs.h"

struct VoxelChartEntry {
    u16 id;         // the object's id (u16: the ROM compares it after lhu)
    u8 used;        // this entry holds an object
    s8 framesLeft;  // frames until it is forgotten (s8: the ROM tests it as a signed byte)
    u8 MapDatA;
    u8 MapShortA;
    u8 MapShortB;
    u8 type; /* VOBJECT */
    union{ // a remembered result for this voxel: a random roll or a skill level
        f32 savedFloat;
        u32 savedInt;
    };
};
#define VCHARTCOUNT 19
extern u8 voxelChartIndex;
extern u16 VoxelChartVar;
extern VoxelChartEntry voxelChart[VCHARTCOUNT];
extern u8 voxelChartIndecies[VCHARTCOUNT];

void voxelChart_sub(u8 *x,u8 *y,u8 BCD);
VoxelChartEntry * WriteTo_VoxelChart(u16 id,u8 mapDatA,u8 mapShortA,u8 mapShortB,u8 BCD,u8 type,s8 frames);
VoxelChartEntry * passto_WriteTo_VoxelChart(u16 id,u8 mapDatA,u8 mapShortA,u8 mapShortB,u8 BCD,u8 type,s8 frames); // s8: loaded with lb
void memset_voxelChart();
void memset_voxelChart_entries();
bool some_monsterparty_checker(u16 id,u8 mapDatA,u8 mapShortA,u8 mapShortB,u8 BCD,u8 type);
VoxelChartEntry * some_ref_obj_lookup_func(u16 id,u8 mapDatA,u8 mapShortA,u8 mapShortB,u8 BCD,u8 type);
bool RemoveFromVoxelChart(u16 id,u8 mapDatA,u8 mapShortA,u8 mapShortB,u8 BCD,u8 type);
void clear_VoxelChart_entry_Vobject(u8 type);