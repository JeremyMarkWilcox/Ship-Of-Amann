// =============================================================================
// World: showing or hiding the map objects (voxels)
//
// When a map part loads, VoxelObjects_Activate decides for each map object
// (chest, teleporter, scene, ...) whether it is active: its own test
// (run_voxelFuncs2), whether it needs or excludes the Expansion Pak, and for
// scenes whether the voxel chart says it was already used. It also works out
// the party's harvesting skill, which decides what herb and spice "chests" give.
// (The original file name was probably ./src/voxObjects.cpp.)
//
// Used by: the zone engine (map loading), event flags.
//
// ROM: 0x18520-0x187B0 (Rev 1); yaml name "voxObjects"
// BUILD: voxObjects 18520
// (VoxelObjectIsVisible's shape was found with decomp-permuter.)
// Data: RangerIngredientFloat and only_TP_active (vobjects.h) belong to this file.
// =============================================================================

#include "globals.h"
#include "world/vobjects.h"
#include "game/eventFlag.h"
#include "world/voxelChart.h"

// Remember the party's harvesting skill (for herb and spice chests).
void set_ranger_float(void) {
    RangerIngredientFloat = PARTY->HarvestSkill();
}

// Should this map object be visible? Its own flag (bit 7) may be flipped by
// an event flag (flagC; 1 = always flipped), and its own test must pass too.
u8 VoxelObjectIsVisible(voxelObject* vox, Borg9Data* map) {
    u16 flag = vox->header.flagC;
    u16 visible = (vox->header.Bitfeild >> 7) & 1;
    if (flag) {
        if (flag == 1) visible = !visible;
        else {
            flag = getEventFlag(flag);   // (reusing flag: the ROM xors the result with visible in this order)
            visible = flag ^ visible;
        }
    }
    return run_voxelFuncs2(vox, map) & visible;
}

// Set a reference point's event flag (flagB) from its bit 9 (inverted).
void set_refObj_flag(voxelObject* vox) {
    setEventFlag(vox->header.flagB, ((vox->header.Bitfeild >> 9) & 1) ^ 1);
}

// Decide which map objects of a map part are active, then set up the chests.
void VoxelObjects_Activate(Borg9Data* map, u8 index) {
    u16 i;
    set_ranger_float();
    GlobalsSub* vars = &gGlobals.gameVars;
    for (i = 0; i < map->voxelObjCount; i++) {
        voxelObject* vox = &map->voxelObjs[i];
        if (only_TP_active) {
            // only teleporters work
            if (vox->header.type == VOXEL_Teleporter) SetVoxelActive(vox, true);
            else SetVoxelActive(vox, false);
        } else {
            u8 visible = run_voxelFuncs2(vox, map) != 0;
            u16 needsPak;
            if (gExpPakFlag == 0) needsPak = vox->header.Bitfeild & VOXEL_EXPPak;
            else needsPak = vox->header.Bitfeild & VOXEL_JumperPak;
            if (needsPak) visible = false;
            // a scene that was already played
            if (vox->header.type == VOXEL_Scene
                && some_ref_obj_lookup_func(i, vars->mapDatA, vars->mapShort1, vars->mapShort2, index, 0)) {
                visible = false;
            }
            SetVoxelActive(vox, visible);
        }
    }
    for (i = 0; i < map->voxelObjCount; i++) render_container(&map->voxelObjs[i], map);
}

// Make a map object active (visible) or not.
void SetVoxelActive(voxelObject* vox, bool on) {
    if (!on) vox->header.Bitfeild &= ~VOXEL_Active;
    else vox->header.Bitfeild |= VOXEL_Active;
}
