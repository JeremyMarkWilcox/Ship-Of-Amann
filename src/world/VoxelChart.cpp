// =============================================================================
// World: the voxel chart ("voxelChart")
//
// A small table (19 entries) that remembers which map objects ("voxel
// objects": monster parties, wander nodes, dialogue triggers...) were used,
// by object id, map and map grid cell, for a few frames. It stops the same
// object from triggering again right away. An entry's position is the map
// cell plus a step given as a "BCD" byte (high nibble: x step + 1, low bits:
// y step + 1).
//
// Used by: the zone engine and the voxel object code (monster parties,
// wandering, dialogue, chests).
//
// ROM: 0x57240-0x57940 (Rev 1)
// BUILD: voxelChart 57240
// =============================================================================

#include "globals.h"
#include "world/voxelChart.h"

// Move a map cell (x, y) by the step stored in a BCD byte.
void voxelChart_sub(u8* x, u8* y, u8 BCD) {
    int dx = (BCD >> 4) - 1;
    int dy = (BCD & 3) - 1;
    dx += *x;
    *x = dx;
    dy += *y;
    *y = dy;
}

// Clear the whole chart.
void memset_voxelChart(void) {
    for (s16 i = 0; i < VCHARTCOUNT; i++) {
        CLEAR(&voxelChart[i]);
        voxelChartIndecies[i] = i;
    }
    voxelChartIndex = 0;
}

// Remember an object for `frames` frames. When the chart is full, make room
// (first by dropping monster parties, then dialogue triggers, then everything)
// and try again.
VoxelChartEntry* WriteTo_VoxelChart(u16 id, u8 mapDatA, u8 mapShortA, u8 mapShortB, u8 BCD, u8 type,
                                    s8 frames) {
    VoxelChartVar++;
    if (voxelChartIndex >= VCHARTCOUNT) {
        // full: make room, then try again
        // (written this way to match the original: the retry written in both branches; GCC merges the two
        // calls again, but the extra uses rank id and BCD's registers like the ROM)
        if (VoxelChartVar < 3) {
            if (VoxelChartVar == 1) clear_VoxelChart_entry_Vobject(VOXEL_MonsterParty);
            if (VoxelChartVar == 2) clear_VoxelChart_entry_Vobject(VOXEL_Dialouge);
            return WriteTo_VoxelChart(id, mapDatA, mapShortA, mapShortB, BCD, type, frames);
        } else {
            memset_voxelChart();
            return WriteTo_VoxelChart(id, mapDatA, mapShortA, mapShortB, BCD, type, frames);
        }
    }
    voxelChart_sub(&mapShortA, &mapShortB, BCD);
    VoxelChartVar = 0;
    VoxelChartEntry* entry = &voxelChart[voxelChartIndecies[voxelChartIndex++]];
    entry->id = id;
    entry->used = true;
    entry->framesLeft = frames;
    entry->MapDatA = mapDatA;
    entry->type = type;
    entry->MapShortA = mapShortA;
    entry->MapShortB = mapShortB;
    return entry;
}

// Calls WriteTo_VoxelChart.
VoxelChartEntry* passto_WriteTo_VoxelChart(u16 id, u8 mapDatA, u8 mapShortA, u8 mapShortB, u8 BCD, u8 type,
                                           s8 frames) {
    return WriteTo_VoxelChart(id, mapDatA, mapShortA, mapShortB, BCD, type, frames);
}

// One frame passes: free the entries whose time is up.
void memset_voxelChart_entries(void) {
    for (s16 i = 0; i < VCHARTCOUNT; i++) {
        VoxelChartEntry* entry = &voxelChart[i];
        if (entry->used && --entry->framesLeft <= 0) {
            CLEAR(entry);
            voxelChartIndecies[--voxelChartIndex] = i;
        }
    }
}

// About `volatile int BCD, volatile int type` (here and below): the two arguments that come on
// the stack are u8 for the callers (voxelChart.h). The ROM's compiler read them as whole words and
// masked them (lw + andi 0xFF); GCC 2.95 would load just the byte (lbu). `volatile int` makes it
// read the word, as in the ROM; the u8 locals then do the mask. Only needed to match.
// Is this object (id, map, cell + step, type) in the chart?
// PORT: BCD and type are u8, as voxelChart.h declares them (the callers pass u8 values; the volatile ints were
// only there to match the N64 code).
bool some_monsterparty_checker(u16 id, u8 mapDatA, u8 mapShortA, u8 mapShortB, u8 BCD, u8 type) {
    u8 t = type;
    u8 cell[2] = {mapShortA, mapShortB};
    voxelChart_sub(&cell[0], &cell[1], BCD);
    for (u16 i = 0; i < VCHARTCOUNT; i++) {
        if (voxelChart[i].used && voxelChart[i].id == id && voxelChart[i].MapDatA == mapDatA &&
            voxelChart[i].MapShortA == cell[0] && voxelChart[i].MapShortB == cell[1] && voxelChart[i].type == t)
            return true;
    }
    return false;
}

// Find this object's chart entry (NULL when it isn't in the chart). Stack arguments: see above.
VoxelChartEntry* some_ref_obj_lookup_func(u16 id, u8 mapDatA, u8 mapShortA, u8 mapShortB, u8 BCD, u8 type) {   // PORT: u8, as above
    u8 t = type;
    u8 cell[2] = {mapShortA, mapShortB};
    voxelChart_sub(&cell[0], &cell[1], BCD);
    for (u16 i = 0; i < VCHARTCOUNT; i++) {
        if (voxelChart[i].used && voxelChart[i].id == id && voxelChart[i].MapDatA == mapDatA &&
            voxelChart[i].MapShortA == cell[0] && voxelChart[i].MapShortB == cell[1] && voxelChart[i].type == t)
            return &voxelChart[i];
    }
    return NULL;
}

// Remove this object from the chart (unused). True when it was there. Stack arguments: see above
// (here the ROM reads them after setting up the cell, so both get their u8 local there).
bool RemoveFromVoxelChart(u16 id, u8 mapDatA, u8 mapShortA, u8 mapShortB, volatile int BCD, volatile int type) {
    u8 cell[2] = {mapShortA, mapShortB};
    u8 step = BCD;
    u8 t = type;
    voxelChart_sub(&cell[0], &cell[1], step);
    for (u16 i = 0; i < VCHARTCOUNT; i++) {
        if (voxelChart[i].used && voxelChart[i].id == id && voxelChart[i].MapDatA == mapDatA &&
            voxelChart[i].MapShortA == cell[0] && voxelChart[i].MapShortB == cell[1] && voxelChart[i].type == t) {
            CLEAR(&voxelChart[i]);
            voxelChartIndecies[--voxelChartIndex] = i;
            return true;
        }
    }
    return false;
}

// Remove every entry of one object type.
void clear_VoxelChart_entry_Vobject(u8 type) {
    for (s16 i = 0; i < VCHARTCOUNT; i++) {
        VoxelChartEntry* entry = &voxelChart[i];
        if (entry->used && entry->type == type) {
            CLEAR(entry);
            voxelChartIndecies[--voxelChartIndex] = i;
        }
    }
}
