// PORT (stage N2, Q18): ONE-WAY WARNING. See include/port/no_return.h.
#include "port/no_return.h"
#include "port/last_battle.h"
#include "port/enhance.h"
#include "port/port_log.h"
#include "globals.h"
#include "borg/borg9.h"
#include "world/vobjects.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/WidgetText.h"
#include "ui/widgets/handler.h"
#include "gameclasses/PlayerData.h"   // (U21)
#include "engine/mathN64.h"
#include "borg/borg9.h"
#include <cstring>
#include <cstdio>

namespace {

struct OneWay {
    u16 kind;                         // VOXEL_Teleporter or VOXEL_Dialouge
    u16 toRegion, toCellX, toCellY;   // a teleporter's destination (a scene: unused)
    const char* name;                 // a teleporter's name (the ROM's, 16 characters at most)
    u16 dialogue;                     // a scene's dialogue file
    u16 wayBackFlag;                  // the way back is open once this flag is set (0: never)
    const char* text;                 // the question
};
const char* kTower = "Shamsuk's Tower: there's no way out until it's done. Go on?";
const char* kChaos = "The ship won't sail back from Chaos Island until your business there is done. Go on?";
const char* kNamer = "The ship won't sail back from the Namer's Isle until your business there is done. Go on?";
const OneWay kOneWays[] = {
    { VOXEL_Teleporter, 12, 3, 9, "climbtop", 0, 0, kTower },
    { VOXEL_Dialouge, 0, 0, 0, NULL, 1062, 5031, kChaos },   // the storm voyage (scene 1062 at the dock)
    { VOXEL_Teleporter, 0, 5, 22, "beacha", 0, 5031, kChaos },   // the later trips
    { VOXEL_Dialouge, 0, 0, 0, NULL, 1057, 5088, kNamer },   // the voyage to the Namer's Isle (scene 1057)
    { VOXEL_Teleporter, 0, 1, 22, "beach", 0, 5088, kNamer },
    { VOXEL_Dialouge, 0, 0, 0, NULL, PORT_LAST_BATTLE_SCENE, 0, NULL },   // Sheridan: the last battles, the ending (its text: port/last_battle.h)
};

voxelObject* sAsking = NULL;    // the teleporter the box is about
voxelObject* sApproved = NULL;  // answered Go on: let through
u32 sApprovedAt = 0;
voxelObject* sDeclined = NULL;  // answered Stay: held while the player stays on it

const OneWay* Find(voxelObject* v) {
    for (const OneWay& w : kOneWays) {
        if (w.kind != v->header.type) continue;
        if (w.kind == VOXEL_Teleporter) {
            const teleport_dat& t = v->teleport;
            if (t.MapDatA == w.toRegion && t.MapShort1 == w.toCellX && t.MapShort2 == w.toCellY && strncmp(t.name, w.name, 16) == 0) return &w;
        }
        else if (v->dialoug.borg_13 == w.dialogue) return &w;
    }
    return NULL;
}
const char* NameOf(voxelObject* v, char* buf) {
    if (v->header.type == VOXEL_Teleporter) snprintf(buf, 32, "%.16s", v->teleport.name);
    else snprintf(buf, 32, "scene %u", v->dialoug.borg_13);
    return buf;
}

BaseWidget* GoOn(BaseWidget*, BaseWidget*) {
    if (!sAsking) return NULL;
    sApproved = sAsking;
    sApprovedAt = gGlobals.ticker;
    sDeclined = NULL;
    char name[32];
    Port_Log("one-way warning: Go on (%s)", NameOf(sAsking, name));
    voxelObject* v = sAsking;
    sAsking = NULL;
    // as the trap menu goes on with its door; a scene gets its object's number (its random lines' memory)
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    u16 index = 0x7FFF;
    if (map && map->voxelObjs && v >= map->voxelObjs && v < map->voxelObjs + map->voxelObjCount) index = (u16)(v - map->voxelObjs);
    run_voxelFuncs0(v, index, 0);
    return NULL;
}

BaseWidget* Stay(BaseWidget*, BaseWidget*) {
    if (!sAsking) return NULL;
    sDeclined = sAsking;
    char name[32];
    Port_Log("one-way warning: Stay (%s)", NameOf(sAsking, name));
    sAsking = NULL;
    return NULL;
}

}   // namespace

// U21: the Stay holds until a frame of the map sees the player outside the spot (ProcessVoxelObjects runs on every map
// frame, paused or not). Before, the hold was "checked again within 5 frames", but a pause (the box after Stay, the
// pause menu) stops the objects' checks, so closing it asked again though the player hadn't moved.
void Port_NoReturnFrame(playerData* player) {
    if (!sDeclined || !player) return;
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    if (!map || !map->voxelObjs || sDeclined < map->voxelObjs || sDeclined >= map->voxelObjs + map->voxelObjCount) {
        sDeclined = NULL;   // another cell or map
        return;
    }
    if (Vec3Dist(&player->collision.pos, &sDeclined->header.pos) > sDeclined->header.size) sDeclined = NULL;   // off it
}

bool Port_NoReturnHold(voxelObject* v) {
    if (!Port_Enhanced(PORT_ENH_NO_RETURN)) return false;
    const OneWay* w = Find(v);
    if (!w) return false;
    if (w->wayBackFlag && getEventFlag(w->wayBackFlag)) return false;   // the way back is open
    if (sApproved == v && gGlobals.ticker - sApprovedAt < 300) return false;
    sApproved = NULL;
    if (sAsking) return true;   // the box is up
    if (sDeclined == v) return true;   // still standing on it since Stay (U21: until a map frame sees him off it)
    sDeclined = NULL;
    sAsking = v;
    char name[32];
    Port_Log("one-way warning: asking (%s)", NameOf(v, name));
    Color32 color = { 0xE1, 0xFF, 0xE1, 0xFF };   // the trap menu's light green
    WidgetChoiceDia* menu = new WidgetChoiceDia(2, w->text ? w->text : Port_LastBattleText(), 180, &color, &color, 0, 10, 0);   // (no B: an answer is needed)
    BaseWidget* goOn = WTextSafe("Go on");
    goOn->AButtonFunc = GoOn;
    menu->AppendScrollMenu(goOn);
    BaseWidget* stay = WTextSafe("Stay");
    stay->AButtonFunc = Stay;
    menu->AppendScrollMenu(stay);
    menu->Update();
    WHANDLE->AddWidget(menu);
    return true;
}
