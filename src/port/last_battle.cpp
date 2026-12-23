// PORT: a save of its own before the last battle. See include/port/last_battle.h.
#include "port/last_battle.h"
#include "port/autosave.h"
#include "globals.h"
#include "borg/borg9.h"
#include "world/vobjects.h"
#include "game/eventFlag.h"
#include "gameclasses/PlayerData.h"
#include "engine/mathN64.h"
#include <cstring>

namespace {
const u16 kSheridanWaits = 5199;   // (computed: 595, the castle's gate reached, and not 597, his battle)
const u16 kRegion = 4, kCellX = 1, kCellY = 1;   // the courtyard of Gwernia Castle
const char* const kGuardRoomDoor = "battleEnter3";   // the teleporter's name (its arrival lies inside the scene's spot)

voxelObject* sDoor = NULL;   // the door waiting for its save
bool sThrough = false;       // the save is made: the door is run again and let through

bool IsGuardRoomDoor(const voxelObject* v) {
    if (v->header.type != VOXEL_Teleporter) return false;
    const teleport_dat& t = v->teleport;
    return t.MapDatA == kRegion && t.MapShort1 == kCellX && t.MapShort2 == kCellY &&
           strncmp(t.name, kGuardRoomDoor, sizeof(t.name)) == 0;
}
}   // namespace

bool Port_LastBattleHere() {
    return gGlobals.gameVars.mapDatA == kRegion && gGlobals.gameVars.mapShort1 == kCellX &&
           gGlobals.gameVars.mapShort2 == kCellY && getEventFlag(kSheridanWaits);
}

bool Port_LastBattleKeeps() {
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    if (!Port_LastBattleHere() || !map || !gPlayer) return false;
    for (u16 i = 0; i < map->voxelObjCount; i++) {
        voxelObject& v = map->voxelObjs[i];
        if (v.header.type == VOXEL_Dialouge && v.dialoug.borg_13 == PORT_LAST_BATTLE_SCENE &&
            Vec3Dist(&gPlayer->collision.pos, &v.header.pos) <= v.header.size) return false;
    }
    return true;
}

bool Port_LastBattleHold(voxelObject* v) {
    if (sThrough || !IsGuardRoomDoor(v) || !getEventFlag(kSheridanWaits)) return false;
    if (!sDoor) {
        sDoor = v;
        Port_AutosaveKeep();   // (made at the next controller read)
    }
    return true;
}

void Port_LastBattleFrame() {
    if (!sDoor || Port_AutosaveKeeping()) return;
    voxelObject* v = sDoor;
    sDoor = NULL;
    if (isDialougeMode()) return;   // (a talk has begun since: a door under it would free the talker)
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    if (!map || !map->voxelObjs || v < map->voxelObjs || v >= map->voxelObjs + map->voxelObjCount || !IsGuardRoomDoor(v))
        return;   // (another map by now)
    sThrough = true;
    run_voxelFuncs0(v, (u16)(v - map->voxelObjs), 0);
    sThrough = false;
}

const char* Port_LastBattleText() {
    return Port_AutosaveKeptNow() ? "The story's end is just ahead. The game has been saved. Go on?"
                                  : "The story's end is just ahead. Go on?";
}
