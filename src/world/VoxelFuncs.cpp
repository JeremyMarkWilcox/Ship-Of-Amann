// =============================================================================
// World: voxel object helpers ("voxelFuncs")
//
// Two helpers for the map's "voxel objects" (cameras, dialogue triggers,
// teleporters, triggers...): follow an object's link chain to the linked
// object of a given type, and run the objects near the player every frame
// (the closest interactable object for the leader, and the camera, dialogue,
// teleporter and trigger objects the player is inside).
//
// Used by: the zone engine (every frame), the voxel object functions.
//
// ROM: 0x842D0-0x84630 (Rev 1)
// =============================================================================
// BUILD: voxelFuncs 842d0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "world/vobjects.h"
#include "port/no_return.h"   // PORT (U21): the one-way warning
#include "port/last_battle.h"   // PORT
#include "port/portal.h"   // PORT (U77): the stone portals
#include "port/cart_travel.h"   // PORT (U33, Q36)
#include "port/pad.h"   // PORT (U35): the room cameras

// Follow v's links (up to 52 steps) to the first linked object of `type`.
// Crashes when there is none.
voxelObject* GetVoxelFromObjectLink(Borg9Data* map, voxelObject* v, u16 type) {
    u16 i = 0;
    do {
        if (v->header.LinkID[0] == 0xFFFF) break;
        v = &map->voxelObjs[v->header.LinkID[0]];
        if (v->header.type == type) return v;
    } while (i++ < 51);
    if (v->header.type != type) {
        char message[64];
        sprintf(message, "Type: %d Not Found.\n", type);
        CRASH("GetVoxelObjectFromLink", message);
    }
    return v;
}

// Run the voxel objects of the map section the player is in: remember the
// closest one the leader can interact with, and trigger the camera,
// dialogue, teleporter and trigger objects the player is inside.
void ProcessVoxelObjects(playerData* player) {
    s16 x;
    s16 z;
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    player->voxelReach = 100.0f;
    Port_NoReturnFrame(player);   // PORT (U21): a one-way spot answered Stay holds until the player steps off it
    Port_LastBattleFrame();   // PORT: the guard room's door opens once its save is made
    Port_PortalFrame(player);   // PORT (U77): standing in an open portal asks whether to travel
    Port_CartFrame();   // PORT (U33, Q36): a cart trip chosen starts once the carter's box has closed
    getZonePositionShorts(map, &player->collision.pos, &x, &z);
    CollideSection* section = getCollideSection(map, x, z);
    for (u16 i = 0; i < section->voxelSceneCount; i++) {
        voxelObject* vox = &map->voxelObjs[section->voxelIndecies[i]];
        if (player->isAlaron && (vox->header.Bitfeild & VOXEL_Flag400)) {
            float dist = Vec3Dist(&player->collision.pos, &vox->header.pos);
            if (dist < vox->header.size && dist < player->voxelReach) {
                player->voxelReach = dist;
                Vec3Copy(&vox->header.pos, &player->voxelCoords);
            }
        }
        if (!(vox->header.Bitfeild & VOXEL_Active)) continue;
        if (vox->header.timestamp >= gGlobals.ticker) continue;
        // only teleporters, cameras, dialogue and triggers
        if ((u32)(vox->header.type - VOXEL_Teleporter) >= 4) continue;
        if (Vec3Dist(&player->collision.pos, &vox->header.pos) > vox->header.size) continue;
        switch (vox->header.type) {
            case VOXEL_Teleporter:
                if (!isDialougeMode() && (vox->header.Bitfeild & VOXEL_Tangible) &&
                    teleporter_obj_check(vox, player))
                    teleporter_func(vox, 0, i);
                break;
            case VOXEL_Camera:
                if (Port_PadRoomCamerasOff()) break;   // PORT (U35): walking, the camera stays the player's (port/pad.h)
                processVoxelCamera(&player->collision.pos, vox, &gGlobals.gameVars.camera, gGlobals.delta);
                break;
            case VOXEL_Dialouge:
                if (!isDialougeMode() && (vox->header.Bitfeild & VOXEL_Tangible) && Voxel_CheckProc(vox, player))
                    dialouge_vobject_func(vox, 0, i);
                break;
            case VOXEL_Trigger:
                if (!isDialougeMode() && (vox->header.Bitfeild & VOXEL_Tangible) && Voxel_CheckProc(vox, player))
                    trigger_vobject_func(vox, 0, i);
                break;
        }
    }
}
