// PORT (U77): the stone portals' notes. See include/port/portal.h.
#include "port/portal.h"
#include "port/port_log.h"
#include "globals.h"
#include "borg/borg9.h"
#include "world/vobjects.h"
#include "game/game.h"
#include "game/eventFlag.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/WidgetText.h"
#include "ui/widgets/handler.h"
#include "gameclasses/PlayerData.h"
#include "engine/mathN64.h"
#include <cstring>

namespace {

struct Gate {
    s16 region, cellX, cellY;
    u16 foundFlag;       // set by the gate's trigger (0: the gate has none)
    const char* door;    // its door's name (the ROM's, 16 characters at most)
};
const Gate kGates[] = {
    { 4, 17, 3, 2135, "fromcastle" },        // Gwernia Castle -> Erromon (opens with 2136)
    { 7, 3, 12, 2136, "fromErromon" },       // Erromon -> Gwernia Castle (2135)
    { 6, 1, 5, 2132, "fromKEEPportal" },     // the keep -> Shamsuk's Tower (4300)
    { 6, 1, 5, 2132, "arrival" },            // the keep -> the Jundar halls (3644)
    { 11, 13, 1, 3644, "portalarrive" },     // the Jundar halls -> the keep (2132)
    { 12, 7, 17, 0, "portalarrive" },        // Shamsuk's Tower -> the keep (5542)
    { 12, 7, 17, 0, "fromehudstower" },      // Shamsuk's Tower -> the forest clearing (open)
    { 15, 3, 1, 3267, "smallisland" },       // Chaos Island's cave -> the island (open)
    { 0, 6, 23, 0, "teleChaosSub" },         // Chaos Island -> its cave (3267)
    { 0, 9, 8, 2134, "DeadEhud" },           // the forest clearing -> the tower's foot (458: the story)
    { 0, 16, 17, 0, "fromehudstower" },      // the tower's foot -> the forest clearing (458)
};

voxelObject* sAsking = NULL;     // the door the question is about
voxelObject* sHeld = NULL;       // answered Stay or just arrived: no question until the player is off it
Borg9Data* sMap = NULL;          // the map (cell) the frame last looked at

bool Here(const Gate& g) {
    return gGlobals.gameVars.mapDatA == g.region && gGlobals.gameVars.mapShort1 == g.cellX &&
           gGlobals.gameVars.mapShort2 == g.cellY;
}
voxelObject* DoorOf(Borg9Data* map, const Gate& g) {
    if (!map || !map->voxelObjs) return NULL;
    for (u32 i = 0; i < map->voxelObjCount; i++) {
        voxelObject* v = &map->voxelObjs[i];
        if (v->header.type == VOXEL_Teleporter && strncmp(v->teleport.name, g.door, 16) == 0) return v;
    }
    return NULL;
}
// the door works and is shown (as the game decides it when A is pressed there)
bool Open(voxelObject* v) {
    if (!(v->header.Bitfeild & VOXEL_Active)) return false;
    if (!trigger_event_flag_check(v->header.flagC, v->header.Bitfeild, VOXEL_CheckFlagC)) return false;
    return trigger_event_flag_check(v->header.flagA, v->header.Bitfeild, VOXEL_Flag100) != 0;
}
bool Inside(playerData* p, voxelObject* v) {
    return Vec3Dist(&p->collision.pos, &v->header.pos) <= v->header.size;
}

BaseWidget* Travel(BaseWidget*, BaseWidget*) {
    if (!sAsking) return NULL;
    voxelObject* v = sAsking;
    sAsking = NULL;
    sHeld = v;   // (answered: he stands in the gate until the fade is over, and it asked again just before he left: the
                 // question was still up on the other side)
    Port_Log("portal: travel (%.16s)", v->teleport.name);
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    u16 index = 0x7FFF;
    if (map && map->voxelObjs && v >= map->voxelObjs && v < map->voxelObjs + map->voxelObjCount) index = (u16)(v - map->voxelObjs);
    run_voxelFuncs0(v, index, 0);   // (as A at the door: teleporter_func)
    return NULL;
}
BaseWidget* Stay(BaseWidget*, BaseWidget*) {
    if (!sAsking) return NULL;
    Port_Log("portal: stay (%.16s)", sAsking->teleport.name);
    sHeld = sAsking;
    sAsking = NULL;
    return NULL;
}

}   // namespace

void Port_PortalTriggered(u16 flag, bool wasSet) {
    if (wasSet || flag == 0) return;
    for (const Gate& g : kGates) {
        if (g.foundFlag != flag || !Here(g)) continue;
        voxelObject* door = DoorOf(gGlobals.gameVars.borg9DatPointer, g);
        bool open = door && Open(door);
        Port_Log("portal: found (flag %u, %s, %s)", flag, g.door, open ? "its twin found: open" : "its twin not found yet");
        if (open) TrekTextPopup("Portal found. Its twin is found too: step into it to travel between them.");
        else TrekTextPopup("Portal found. Find its twin, and you can travel between them.");
        return;
    }
}

void Port_PortalFrame(playerData* player) {
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    if (!player || !map) return;
    bool fresh = map != sMap;   // a new cell or map: arriving inside a gate doesn't ask
    sMap = map;
    if (fresh) {
        sHeld = NULL;
        sAsking = NULL;
    }
    if (sHeld && (sHeld < map->voxelObjs || sHeld >= map->voxelObjs + map->voxelObjCount || !Inside(player, sHeld)))
        sHeld = NULL;   // off it
    if (sAsking || isPaused() || gGlobals.playerCharStruct.gameStateB != GameStateB_3) return;
    for (const Gate& g : kGates) {
        if (!Here(g)) continue;
        voxelObject* door = DoorOf(map, g);
        if (!door || !Inside(player, door) || !Open(door)) continue;
        if (fresh) {
            sHeld = door;
            continue;
        }
        if (sHeld == door) continue;
        // (not while the map is about to be left: a conversation that ends in a battle fades out first; a box opened then
        // stayed up into the battle, and the battle's pause menu crashed)
        if (check_some_toggle() || gGlobals.screenFadeMode != ScreenFade_None) return;
        sAsking = door;
        Port_Log("portal: asking (%.16s)", door->teleport.name);
        Color32 color = { 0xE1, 0xFF, 0xE1, 0xFF };   // (the one-way question's: the trap menu's light green)
        WidgetChoiceDia* menu = new WidgetChoiceDia(2, "Travel through the portal?", 180, &color, &color, 0, 10, 0);
        BaseWidget* go = WTextSafe("Travel");
        go->AButtonFunc = Travel;
        menu->AppendScrollMenu(go);
        BaseWidget* stay = WTextSafe("Stay");
        stay->AButtonFunc = Stay;
        menu->AppendScrollMenu(stay);
        menu->Update();
        WHANDLE->AddWidget(menu);
        return;
    }
}
