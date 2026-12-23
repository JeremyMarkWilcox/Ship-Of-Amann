// =============================================================================
// World: the zone engine (the 3x3 map cells around the player)
//
// The world is a grid of cells. The zone engine keeps the cell the player is
// in and its 8 neighbours loaded (gGlobals.gameVars.ZoneDatMtx[3][3]: scene
// models, collision Borg9 data), moves the models into place, streams the
// neighbours in and out (more carefully without the Expansion Pak), renders
// them with their "scene" voxel objects, handles teleporters and triggers, the
// background music, and saves the player's recent positions (for fleeing a
// battle). handleZoneEngineFrame runs it all once a frame.
//
// Used by: the game loop (trek, combat, title screen), battles, dialogue.
//
// ROM: 0xA440-0xF720 (Rev 1; splat name gfx, the last part of it)
// BUILD: zoneEngine a440
// =============================================================================

#include "include_rom.h"
#include "port/mouse_menu.h"   // PORT (U46e)
#include "globals.h"
#include "world/ZoneEngine.h"
#include "port/map_guard.h"   // PORT (K11a, B23)
#include "port/port_log.h"
#include "game/game.h"
#include "world/skyObjects.h"
#include "world/voxelChart.h"
#include "world/vobjects.h"
#include "combat/CombatStruct.h"
#include "combat/Visuals.h"
#include "ui/sundial.h"
#include "engine/mathN64.h"
#include "debug/N64Print.h"
#include "port/picture.h"   // PORT (stage H3): the view's width
#include "port/draw_distance.h"   // PORT (stage N1, Q08): the far plane, scenery reach, far cells
#include "port/seam_weld.h"   // PORT (N7b)
#include "port/autosave.h"    // PORT (O2): a door taken
#include "port/cart_travel.h"   // PORT (U33, Q36)
#include "port/pad.h"   // PORT (U35): the room cameras

#define FILENAME "./src/zoneengine.cpp"

// A transparent scene or Borg7 model to draw after everything else.
struct TransparentModel {
    union {
        SceneData *SceneDat;
        Borg7Header *b7;
    };
    u16 flags;
};
TransparentModel gTransparentModels[kPortTransparentModels];   // in the data block (not split yet)  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too; 0x20 on the N64, more for DRAW DISTANCE (N1)

// Without the Expansion Pak: when memory runs low, free all actors (at most
// every 180 frames). Returns true when it did.
u8 FreeActorsIfLowMemory() {
    u16 freeObjects = get_obj_free();
    float memFree = get_MemFree();
    float memFree2 = get_memFree_2();
    if (gFreeActorsCooldown) gFreeActorsCooldown--;
    if (gExpPakFlag) return false;
    if (gFreeActorsCooldown) return false;
    if (freeObjects <= 40) return false;
    if (!(memFree > 40 * 0x1000)) return false;
    if (!(memFree2 < 24 * 0x1000)) return false;
    gFreeActorsCooldown = 180;
    doubleGlobalTickerFlag = 2;
    noop_800969a4();
    FreeAllActors();
    return true;
}

// The saved position on map <mapDatA> nearest to (farthest from, if not
// <nearest>) <position> in cell (cellX, cellY). Cells are 100 units wide.
mapFloatDat *FindSavedPosition(vec3f *position, s16 cellX, s16 cellY, s16 mapDatA, u16 nearest) {
    mapFloatDat *found = NULL;
    float best = 0.0f;
    if (nearest) best = 100000.0f;
    vec3f globalPos;
    STACK_PAD(globalPos);
    Vec3Set(&globalPos, position->x + (float)(cellX * 100), position->y, position->z + (float)(cellY * 100));
    for (u16 i = 0; i < 15; i++) {
        mapFloatDat *saved = &gGlobals.gameVars.MapFloatDats[i];
        if (mapDatA == saved->mapDatA) {
            vec3f savedPos;
            STACK_PAD(savedPos);
            vec3f pos;
            STACK_PAD(pos);
            CLEAR(&pos);
            // written this way to match the original (last resorts): the empty asm emits nothing
            // but ranks offX's register like the original; the barrier keeps the pos.x store before
            // the later loads (the original's compiler didn't move them above it); the z offset is
            // pinned to the register the original gives it
            float offX = (float)(saved->MapShort1 * 100);
            pos.x = saved->playerVec3.x + offX;
            COMPILER_BARRIER();
            pos.y = saved->playerVec3.y;
            float z = saved->playerVec3.z;
            float offZ = (float)(saved->MapShort2 * 100);
            pos.z = z + offZ;
            savedPos = pos;
            float dist = Vec3Dist(&globalPos, &savedPos);
            if (!(!nearest ? dist < best : best < dist)) { // better than the best so far
                found = saved;
                best = dist;
            }
        }
    }
    return found;
}

// Without the Expansion Pak: should the zone engine's memory be freed now
// (on the overworld when memory is low, or when a check asked for it)?
u8 ShouldFreeZoneEngine() {
    u16 freeObjects = get_obj_free();
    float memFree = get_MemFree();
    float memFree2 = get_memFree_2();
    float ratio = memFree2 / memFree;
    if (gFreeZoneEngineTimer) {
        gFreeZoneEngineTimer--;
        return false;
    }
    if (gZoneMemCheckCooldown) gZoneMemCheckCooldown--;
    if (gExpPakFlag) return false;
    if (gZoneMemCheckCooldown) return false;
    if (((s16)gGlobals.gameVars.mapDatA == MAPA_Overworld && freeObjects > 40 && ratio < 0.5) ||
        no_ExpPak_memcheck_flag) {
        no_ExpPak_memcheck_flag = 0;
        no_TP_vec3 = 1;
        gZoneMemCheckCooldown = 180;
        doubleGlobalTickerFlag = 2;
        return true;
    }
    return false;
}

// Without the Expansion Pak: is there memory for something of <type>
// (MemCheckType)? If not, ask for the zone engine memory to be freed.
u8 NoExpPak_memCheck(u16 type) {
    u32 freeNeeded[5] = {0x18000, 0x10000, 0xC000, 0x28000, 0x18000};
    STACK_PAD(freeNeeded);
    u32 free2Needed[5] = {0x10000, 0xC000, 0x6000, 0x18000, 0x10000};
    STACK_PAD(free2Needed);
    if (gExpPakFlag) return true;
    if (get_MemFree() > freeNeeded[type]) return true;
    if (get_memFree_2() > free2Needed[type]) return true;
    no_ExpPak_memcheck_flag = 1;
    return false;
}

// Make the environment properties (gravity, speed) the collision shapes use.
void InitEnvProps() {
    u16 i;
    ALLOCS(gGlobals.gameVars.zoneEnginePtr1, sizeof(collisionTypeA) * 2, 456);
    ALLOCS(gGlobals.gameVars.zoneEnginePtr2, sizeof(SpeedProperty) * 2, 457);
    ALLOCS(gGlobals.gameVars.EnvProps, sizeof(EnvProp) * 26, 458);
    for (i = 0; i < 2; i++) {
        collisionTypeA *col = &gGlobals.gameVars.zoneEnginePtr1[i];
        CLEAR(col);
        switch (i) {
        case 0:
            col->friction = 0.0f;
            col->bounce = 0.0f;
            break;
        case 1: // "Collision Player" and "Collision Player And Camera"
            col->friction = 0.0f;
            col->bounce = 1.0f;
            break;
        }
    }
    for (i = 0; i < 2; i++) {
        SpeedProperty *speed = &gGlobals.gameVars.zoneEnginePtr2[i];
        CLEAR(speed);
        switch (i) {
        case 0:
            speed->velScale = 1.0f;
            speed->gravity.y = -0.06f;
            break;
        case 1: // water: slower, and almost no gravity
            speed->velScale = 0.5f;
            speed->gravity.y = -0.0015f;
            break;
        }
    }
    for (i = 0; i < 26; i++) {
        EnvProp *prop = &gGlobals.gameVars.EnvProps[i];
        CLEAR(prop);
        prop->colA = &gGlobals.gameVars.zoneEnginePtr1[EnvPropBools[i][0]];
        prop->Speed = &gGlobals.gameVars.zoneEnginePtr2[EnvPropBools[i][1]];
    }
}

// Free the environment properties.
void FreeEnvProps() {
    HFREE(gGlobals.gameVars.zoneEnginePtr1, 558);
    HFREE(gGlobals.gameVars.zoneEnginePtr2, 559);
    HFREE(gGlobals.gameVars.EnvProps, 560);
    gGlobals.gameVars.zoneEnginePtr1 = NULL;
    gGlobals.gameVars.zoneEnginePtr2 = NULL;
    gGlobals.gameVars.EnvProps = NULL;
}

// Give each collision shape of <map> its environment property, and set up
// its trigger/toggle bits.
void attachPhysicsProperties(Borg9Data *map) {
    u16 i = 0;
    if (map->borghpys_count != 0) {
        bool more;
        borg9_phys *physList = map->phys_pointer; // (read once, before the loop, as in the ROM)
        do {
            borg9_phys *phys = &physList[i];
            u16 ground = phys->GroundType;
            u16 prop = phys->physProp;
            switch (ground & B9Ground_mf000) {
            case B9Ground_VoxTrigger:
                phys->GroundType = ((ground & 0x7F) << 5) | B9Ground_VoxTrigger | (prop & 0x1F);
                phys->flags |= B9Phys_DefaultCallback;
                break;
            case B9Ground_CanToggle:
                phys->GroundType = (((ground + 1) & 0x7F) << 5) | B9Ground_CanToggle | (prop & 0x1F);
                phys->flags |= B9Phys_DefaultCallback;
                break;
            case 0:
                phys->GroundType = prop | (B9Ground_CanToggle | B9Ground_VoxTrigger);
                phys->flags |= B9Phys_DefaultCallback;
                break;
            case B9Ground_ExpPak: // only with the Expansion Pak
                if (gExpPakFlag) {
                    phys->GroundType = prop | (B9Ground_CanToggle | B9Ground_VoxTrigger);
                    phys->flags |= B9Phys_DefaultCallback;
                }
                else {
                    phys->flags = B9Phys_0001;
                    phys->GroundType = 0;
                }
                break;
            }
            i++;
            more = i < map->borghpys_count;
            phys->envProperty = &gGlobals.gameVars.EnvProps[prop];
        } while (more);
    }
}

// The collision data of the cell with index <index> (row << 4 | column).
Borg9Data *GetCollisionZone(u8 index) {
    u32 row = index >> 4;
    u32 column = index & 3;
    Borg9Header *map = gGlobals.gameVars.ZoneDatMtx[row][column].mapPointer;
    if (map == NULL) return NULL; // (the debug build crashes: "No Zone at Grid")
    return &map->dat;
}

// Use teleporter <tp> (next frame), fading the screen out.
void set_teleport_pointer(voxelObject *tp) {
    gGlobals.gameVars.teleVox = tp;
    gGlobals.gameVars.tpVec3 = NULL;
    if ((gGlobals.screenFadeMode == ScreenFade_None && gGlobals.brightness > 0.0f) ||
        gGlobals.ticker - initZoneTimestamp < 3) {
        gGlobals.screenFadeMode = ScreenFade_Out;
        gGlobals.screenFadeSpeed = 1.0f / 15;  // (the ROM's constant)
    }
}

// Teleport into cell (cellX, cellY) of map <mapA>, moving by <offset>.
void set_teleport_obj_A(s16 mapA, s16 cellX, s16 cellY, vec3f *offset) {
    gGlobals.gameVars.teleVox = &bss_tele_obj;
    gGlobals.gameVars.tpVec3 = &vec3_800f5210;
    Vec3Copy(offset, &vec3_800f5210);
    CLEAR(&bss_tele_obj);
    bss_tele_obj.header.type = VOXEL_Teleporter;
    bss_tele_obj.teleport.MapDatA = mapA;
    bss_tele_obj.teleport.MapShort1 = cellX;
    bss_tele_obj.teleport.MapShort2 = cellY;
}

// Teleport to <pos> in cell (cellX, cellY) of map <mapA> (loading a game).
void set_teleport_obj_loadgame(s16 mapA, s16 cellX, s16 cellY, vec3f *pos) {
    gGlobals.gameVars.teleVox = &loadgame_tp_obj;
    gGlobals.gameVars.tpVec3 = NULL;
    CLEAR(&loadgame_tp_obj);
    loadgame_tp_obj.header.type = VOXEL_Teleporter;
    loadgame_tp_obj.teleport.MapDatA = mapA;
    loadgame_tp_obj.teleport.MapShort1 = cellX;
    loadgame_tp_obj.teleport.MapShort2 = cellY;
    loadgame_tp_obj.teleport.refPoint_Pos = 0x7FF8; // use header.pos
    Vec3Copy(pos, &loadgame_tp_obj.header.pos);
}

// A collision sphere touched shape <phys>: note the ground type, and run a
// trigger voxel object (camera, teleporter, dialogue).
void check_trigger(collisionSphere *sphere, borg9_phys *phys) {
    playerData *player = (playerData *)sphere->link;
    playerData *actor = NULL;
    if (player) {
        actor = player;
        player->Ground_type = phys->GroundType & 0x1F;
        s32 ground = player->Ground_type;
        if (ground < 26) {
            if (ground >= 14) { // water: draw the player later
                if (player->isAlaron) gPlayerRenderTimer = 20;
            }
        }
    }
    if ((phys->GroundType & B9Ground_mf000) != B9Ground_VoxTrigger) return;
    if (sphere->flags & CSPHERE_NoTriggers) return;
    if (gGlobals.playerCharStruct.gameStateB != GameStateB_3) return;
    if (gTrekStateAfterFade != -1) return;
    voxelObject *obj = &gGlobals.gameVars.borg9DatPointer->voxelObjs[(phys->GroundType >> 5) & 0x7F];
    if (!(obj->header.Bitfeild & VOXEL_Active)) return;
    switch (obj->header.type) {
    case VOXEL_Camera:
        if (Port_PadRoomCamerasOff()) break;   // PORT (U35): walking, the camera stays the player's (port/pad.h)
        set_camera_voxel_pointer(obj, &sphere->pos);
        break;
    case VOXEL_Teleporter:
        set_teleport_pointer(obj);
        return;
    case VOXEL_Dialouge:
        if (!dialoug_obj_func(obj, actor, 0)) return;
        dialouge_vobject_func(obj, 0, 0x7FFF);
        return;
    }
}

// Clear cell <dat> and give it its index (row << 4 | column).
void SetZoneDatIndex(ZoneDat *dat, s16 row, s16 column) {
    CLEAR(dat);
    dat->flag = 7;
    dat->index = (row << 4) + column;
}

// Give all 9 cells their indices.
void SetZoneDatIndices() {
    ZoneDat (*cells)[3] = gGlobals.gameVars.ZoneDatMtx;
    for (s16 i = 0; i < 3; i++)
        for (s16 j = 0; j < 3; j++) SetZoneDatIndex(&cells[i][j], i, j);
}

// Free cell <dat>: its scenes (if <freeScenes>), the models of its scene
// voxel objects, and (unless <keepMap>) its collision data and wanderers.
void Zonedat_clear(ZoneDat *dat, u16 freeScenes, u16 keepMap) {
    Borg9Data *map = &dat->mapPointer->dat;
    if (dat->sceneDat0x4 && freeScenes) {
        FREEQSCENE(dat->sceneDat0x4);
        dat->flag |= 1;
    }
    if (dat->SceneDat0x14 && freeScenes) {
        FREEQSCENE(dat->SceneDat0x14);
        dat->flag |= 2;
    }
    if (dat->mapPointer) {
        if (!keepMap) {
            FreeWandererFromZone(&gGlobals.wander, dat->MapTally);
            clear_sfx_on_map(&gGlobals.SFXStruct, dat->MapTally);
        }
        for (u16 i = 0; i < map->voxelObjCount; i++) {
            voxelObject *obj = &map->voxelObjs[i];
            if (obj->header.type == VOXEL_Scene) {
                for (u16 j = 0; j < obj->scene.BorgCount; j++) {
                    if (obj->scene.borgArray[j].b7) {
                        if (obj->scene.sceneflags & SceneObj_B7) FREEQB7(obj->scene.borgArray[j].b7);
                        else FREEQSCENE(obj->scene.borgArray[j].sceneDat);
                        obj->scene.borgArray[j].b7 = NULL;
                    }
                }
            }
        }
        if (keepMap) return;
        // PORT FIX: a camera voxel steers the camera for a second after it was last touched (set_camera_voxel_pointer).
        // Leaving the map in that second (from the pause menu: camp, a scene) left the pointer to the freed map's object,
        // and back on a map the camera read it and wrote its times and places into whatever had the memory by then.
        if (cameraVoxelPointer && cameraVoxelPointer >= map->voxelObjs && cameraVoxelPointer < map->voxelObjs + map->voxelObjCount)
            clear_camera_voxel_pointer();
        remove_borg_9(dat->mapPointer);
        dat->mapPointer = NULL;
    }
    if (!keepMap) {
        dat->borg5_ID = 0;
        dat->borg9_id = 0;
        dat->borg5_ID2 = 0;
    }
}

// Unused: free all cells (and, by mistake, the cells' memory itself).
void ofunc_zoneengine_free() {
    ZoneDat (*cells)[3] = gGlobals.gameVars.ZoneDatMtx;
    for (s16 i = 0; i < 3; i++) {
        for (s16 j = 0; j < 3; j++) Zonedat_clear(&cells[i][j], 1, 0);
        HFREE(cells[i], 1034);
    }
    HFREE(cells, 1036);
}

// If the old cells <old> already have <cell>'s models, move them over.
void move_zonedat(ZoneDat old[3][3], ZoneDat *cell) {
    if (!cell->borg5_ID) return;
    for (s16 i = 0; i < 3; i++) {
        for (s16 j = 0; j < 3; j++) {
            ZoneDat *x = &old[i][j];
            if (x->borg5_ID == cell->borg5_ID && x->borg9_id == cell->borg9_id) {
                cell->sceneDat0x4 = x->sceneDat0x4;
                cell->mapPointer = x->mapPointer;
                cell->SceneDat0x14 = x->SceneDat0x14;
                cell->alpha = x->alpha;
                cell->MapTally = x->MapTally;
                cell->flag = 3;
                CLEAR(x);
                return;
            }
        }
    }
}

// The lighthouse cells get their lit models once the lighthouse is lit.
void checkToggleZoneScene(ZoneDat *cell) {
    if (cell->sceneDat0x4) CRASH("CheckToggleZoneScene", "Scene already loaded!!\n");
    switch (cell->borg5_ID) {
    case BORG5_Overworld_A15: // overworld A15: the lighthouse outside
        if (getEventFlag(FLAG_LighthouseLit)) cell->borg5_ID = BORG5_Overworld_A15_Lit;
        break;
    case BORG5_Lighthouse_A05: // map 3 A5: the beacon
        if (getEventFlag(FLAG_LighthouseLit)) cell->borg5_ID = BORG5_Lighthouse_A05_Lit;
        break;
    }
}

// Set up the 9 cells around cell (cellX, cellY) from the map's tables.
void MakeGameZoneNames(s16 cellX, s16 cellY) {
    s16 i, j;
    gGlobals.gameVars.mapShort1 = cellX;
    gGlobals.gameVars.mapShort2 = cellY;
    for (i = 0; i < 3; i++) {
        s16 x = cellX + i - 1;
        for (j = 0; j < 3; j++) {
            ZoneDat *cell = &gGlobals.gameVars.ZoneDatMtx[i][j];
            SetZoneDatIndex(cell, i, j);
            s16 y = cellY + j - 1;
            // cells outside the map (row/column 0 or past the end) stay empty
            if ((u32)(x - 1) < 21 && (u32)(y - 1) < 29) {
                // the ROM reads this table as signed here
                cell->borg5_ID = (s16)gLoadedMapIndecies[x][y][0];
                cell->borg9_id = (s16)gLoadedMapIndecies[x][y][1];
                cell->borg5_ID2 = (s16)gLoadedMapIndecies[x][y][2];
                checkToggleZoneScene(cell);
            }
        }
    }
}

// Put cell model <scene> in place for cell index <index>.
void ZoneMoveSceneDat(SceneData *scene, u8 index) {
    if (!scene) return;
    scene->flags = 0;
    guMtxIdentF(scene->matrixA);
    guMtxIdentF(scene->matrixB);
    Scene::SetFlag10(scene);
    Scene::SetFogFlag(scene);
    Scene::SetFlag8(scene);
    if (index == ZoneCenter) Scene::UnsetFlag4(scene);
    else Scene::SetFlag4(scene);
    // cell index 0xRC (row R, column C; ZoneCenter = 0x11) sits at (R - 1, C - 1) cells from the centre
#define CELL_X gGlobals.gameVars.mapCellSize.x
#define CELL_Z gGlobals.gameVars.mapCellSize.y
    switch (index) {
    case 0x00:
        Scene::MatrixASetPos(scene, -CELL_X, 0.0f, -CELL_Z);
        break;
    case 0x01:
        Scene::MatrixASetPos(scene, -CELL_X, 0.0f, 0.0f);
        break;
    case 0x02:
        Scene::MatrixASetPos(scene, -CELL_X, 0.0f, CELL_Z);
        break;
    case 0x10:
        Scene::MatrixASetPos(scene, 0.0f, 0.0f, -CELL_Z);
        break;
    case ZoneCenter:
        Scene::MatrixASetPos(scene, 0.0f, 0.0f, 0.0f);
        break;
    case 0x12:
        Scene::MatrixASetPos(scene, 0.0f, 0.0f, CELL_Z);
        break;
    case 0x20:
        Scene::MatrixASetPos(scene, CELL_X, 0.0f, -CELL_Z);
        break;
    case 0x21:
        Scene::MatrixASetPos(scene, CELL_X, 0.0f, 0.0f);
        break;
    case 0x22:
        Scene::MatrixASetPos(scene, CELL_X, 0.0f, CELL_Z);
        break;
    }
#undef CELL_X
#undef CELL_Z
}

// Free all 9 cells.
void zonedat_clear_all() {
    ZoneDat (*cells)[3] = gGlobals.gameVars.ZoneDatMtx;
    Port_FarCellsClear();   // PORT (N1)
    for (s16 i = 0; i < 3; i++)
        for (s16 j = 0; j < 3; j++) Zonedat_clear(&cells[i][j], 1, 0);
}

// Free the zone engine's memory (models of the cells, all actors) to make room.
void FreeZoneEngineMemory() {
    ZoneDat (*cells)[3] = gGlobals.gameVars.ZoneDatMtx;
    N64PRINT("FreeZoneEngineMemory\n");   // PORT: \n escapes (were raw newlines inside the string)
    gFreeZoneEngineTimer = 120;
    no_TP_vec3 = 1;
    if (FreeZoneEngineTimestamp == handeZoneEngineTimestamp)
        CRASH("FreeZoneEngineMemory", "HandleZoneEngineFrame AND\nFreeZoneEngineMemory called on\nthe same frame!");
    FreeZoneEngineTimestamp = gGlobals.ticker;
    Port_FarCellsClear();   // PORT (N1)
    for (s16 i = 0; i < 3; i++) {
        for (s16 j = 0; j < 3; j++) {
            if (i == j) Zonedat_clear(&cells[i][i], 0, 1); // (meant only the centre: [1][1])
            else Zonedat_clear(&cells[i][j], 1, 1);
        }
    }
    noop_800969a4();
    FreeAllActors();
}

// Load cell <cell>'s collision data and set up its objects.
void loading_map_data(ZoneDat *cell) {
    if (cell->mapPointer == NULL && cell->borg9_id) {
        cell->MapTally = gGlobals.maptally++;
        cell->mapPointer = loadBorg9(cell->borg9_id);
        attachPhysicsProperties(&cell->mapPointer->dat);
        VoxelObjects_Activate(&cell->mapPointer->dat, cell->index);
        look_for_monsterparties(&gGlobals.wander, &cell->mapPointer->dat, cell->MapTally, cell->index);
        audio_ref_objs(&gGlobals.SFXStruct, &cell->mapPointer->dat, cell->MapTally, cell->index);
    }
}

// Load the 9 cells around (cellX, cellY), keeping what is already loaded.
void loadGameBorgScenes(s16 cellX, s16 cellY) {
    GlobalsSub *vars = &gGlobals.gameVars;
    s16 i, j;
    ZoneDat old[3][3];
    STACK_PAD(old);
    u16 noVec = no_TP_vec3;
    u16 neighbours[8][2] = {{0, 0}, {1, 0}, {2, 0}, {0, 1}, {2, 1}, {0, 2}, {1, 2}, {2, 2}};
    STACK_PAD(neighbours);
    no_TP_vec3 = 0;
    u16 queueFlag = noVec == 0;
    Process_queue_B(&gGlobals.QueueB, 1);
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++) {
            ZoneDat *to = &old[i][j];
            ZoneDat *from = &vars->ZoneDatMtx[i][j];
            to->borg5_ID = from->borg5_ID;
            to->sceneDat0x4 = from->sceneDat0x4;
            to->borg9_id = from->borg9_id;
            to->mapPointer = from->mapPointer;
            to->borg5_ID2 = from->borg5_ID2;
            to->SceneDat0x14 = from->SceneDat0x14;
            to->alpha = from->alpha;
            to->MapTally = from->MapTally;
        }
    MakeGameZoneNames(cellX, cellY);
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++) move_zonedat(old, &vars->ZoneDatMtx[i][j]);
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++) Zonedat_clear(&old[i][j], 1, 0);
    ZoneDat *center = &vars->ZoneDatMtx[1][1];
    // written this way to match the original (last resort, no code): the empty asm keeps the
    // centre's address in its own saved register for the load and the borg9_id test
    loading_map_data(center);   // the centre cell
    if (vars->ZoneDatMtx[1][1].borg5_ID == 0 || center->borg9_id == 0) {
        vec3f *pos;
        if (gGlobals.gameStateA == GameStateA_Combat)
            pos = &gGlobals.combatActors[gCombatP->current_Ent->index]->collision.pos;
        else pos = &gPlayer->collision.pos;
        Gsprintf("Center scene not in Borg.\nPlayer Pos: (%3.4f, %3.4f)\nNew Grid: %d-%c%02d", pos->x,
                 pos->z, (s16)gGlobals.gameVars.mapDatA, (char)(vars->mapShort1 - 1) + 'A',
                 vars->mapShort2);
        CRASH("LoadGameBorgScenes", gGlobals.text);
    }
    // the map can hide some neighbours (bit i: neighbour i)
    ZoneDat *centerCell = &vars->ZoneDatMtx[1][1];   // (the centre again: written this way to match the original)
    u32 hidden = centerCell->mapPointer->dat.byte0x1a;
    u8 bit = 1;
    for (u16 i = 0; i < 8; i++) {
        if (hidden & bit) Zonedat_clear(&vars->ZoneDatMtx[neighbours[i][0]][neighbours[i][1]], 1, 0);
        bit <<= 1;
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            ZoneDat *cell = &vars->ZoneDatMtx[i][j];
            if (cell->borg5_ID && cell->sceneDat0x4 == NULL) {
                cell->alpha = 0xFF;
                if (cell->index == ZoneCenter) cell->sceneDat0x4 = BorgAnimLoadScene(cell->borg5_ID);
                else if (NoExpPak_memCheck(MEMCHECK_MapSceneA))
                    AllocAllocQueueItem(&gGlobals.QueueB, (void **)&cell->sceneDat0x4, 0, cell->borg5_ID, 1, queueFlag);
            }
            if (cell->borg5_ID2 && cell->SceneDat0x14 == NULL) {
                if (cell->index == ZoneCenter) cell->SceneDat0x14 = BorgAnimLoadScene(cell->borg5_ID2);
                else if (NoExpPak_memCheck(MEMCHECK_MapSceneB))
                    AllocAllocQueueItem(&gGlobals.QueueB, (void **)&cell->SceneDat0x14, 0, cell->borg5_ID2, 1, queueFlag);
            }
            loading_map_data(cell);
            if (cell->index == ZoneCenter) {
                vars->borg9DatPointer = &cell->mapPointer->dat;
                vars->particleHead.borg9dat = vars->borg9DatPointer;
                u16 skyType = gGlobals.sky.Type;
                BorgMaps::GetMapTerrain(vars->mapShort1, vars->mapShort2);
                if (gGlobals.sky.Type == SkyTypeOutdoor && skyType == SkyTypeOutdoor) {
                    if (*(u32 *)&gGlobals.gameVars.weather.rainShortA == 0) // no rain, none coming
                        Sky::SetBackgroundType(SkyTypeOutdoor, gGlobals.gameVars.weather.skyBgdat, 600.0f);
                    else N64PRINT("Different Precip types, Don't set sky\n");   // PORT: \n escapes (were raw newlines inside the string)
                }
                else {
                    u16 background = gGlobals.gameVars.weather.skyBgdat;
                    if (gGlobals.sky.Type == SkyTypeOutdoor && gGlobals.gameVars.weather.rainShortA < 3 &&
                        gGlobals.gameVars.weather.rainShortA > 0)
                        background = 2;
                    Sky::SetBackgroundType(gGlobals.sky.Type, background, 0.0f);
                    gGlobals.gameVars.weather.fogTime = TerrainPointer->FogFloat;
                }
            }
        }
    }
    if (gGlobals.gameVars.gamemodeType == GameMode_Trek && !MINIMAP.active && gGlobals.sky.Type == SkyTypeOutdoor)
        set_map_event_flag(vars->mapShort1, vars->mapShort2);
    Port_FarCellsCentre(cellX, cellY);   // PORT (N1): the cells outside the 3 x 3, when DRAW DISTANCE asks for them
}

// Move <player>, the camera and the particles by <v> (into a neighbouring cell).
void ApplyZoneVelocity(vec3f *v, playerData *player) {
    player->collision.pos.x += v->x;
    player->collision.pos.y += v->y;
    player->collision.pos.z += v->z;
    if (player->flags & ACTOR_ISPLAYER) GiveCameraToPlayer(player);
    Camera::ApplyVelocity(&gCamera, v);
    ShiftAllParticles(&gGlobals.gameVars.particleHead, v);
}

// The reference point object <id> of <map>, or NULL.
voxelObject *FindReferncePoint(Borg9Data *map, u16 id) {
    for (u16 i = 0; i < map->voxelObjCount; i++) {
        voxelObject *obj = &map->voxelObjs[i];
        if (obj->header.type == VOXEL_ReferencePoint && obj->refpoint.refpointID == id) return obj;
    }
    return NULL;
}

// The same as FindReferncePoint (used by dialogue).
voxelObject *get_map_referencepoint(Borg9Data *map, u16 id) {
    for (u16 i = 0; i < map->voxelObjCount; i++) {
        voxelObject *obj = &map->voxelObjs[i];
        if (obj->header.type == VOXEL_ReferencePoint && obj->refpoint.refpointID == id) return obj;
    }
    return NULL;
}

// The reference point named <name> of <map> (battle spawn and retreat
// points). Crashes when it's missing and <cantFail>.
voxelObject *FindReferncePointName(Borg9Data *map, char *name, bool cantFail) {
    u16 len = strlen(name);
    for (u16 i = 0; i < map->voxelObjCount; i++) {
        voxelObject *obj = &map->voxelObjs[i];
        if (obj->header.type == VOXEL_ReferencePoint) {
            if (len == strlen(obj->refpoint.name)) {
                u16 same = 0;
                for (u16 j = 0; j < len; j++)
                    if (name[j] == obj->refpoint.name[j]) same++;
                if (same == len) return obj;
            }
        }
    }
    if (cantFail) CRASH("FindReferencePointName", "Point Not Found");
    return NULL;
}

// Cell index <index> as seen from the new centre cell (cellX, cellY); the
// centre when it falls outside. (One variable holds the old cell byte and then
// the result: written this way to match the original.)
u32 get_zoneDatByte(s16 cellX, s16 cellY, u32 index) {
    u32 cell = (u8)index;
    u16 row = cell >> 4;
    u16 column = cell & 0xF;
    GlobalsSub *vars = &gGlobals.gameVars;
    row += vars->mapShort1 - cellX;
    column += vars->mapShort2 - cellY;
    if (row >= 3 || column >= 3) cell = ZoneCenter;
    else cell = (u8)(row << 4 | column);
    return cell;
}

// Move the actors' cell indices for the new centre cell (cellX, cellY).
void set_playerdata_zoneDatByte(s16 cellX, s16 cellY) {
    for (s16 i = 0; i < PHANDLE.max_player; i++) {
        playerData *p = &PHANDLE.combatActors[i];
        if (p->state && !p->combatAlly) p->zoneDatByte = get_zoneDatByte(cellX, cellY, p->zoneDatByte);
    }
}

// Put newly loaded cell models in place.
void some_zoneDat_func() {
    for (s16 i = 0; i < 3; i++) {
        for (s16 j = 0; j < 3; j++) {
            ZoneDat *cell = &gGlobals.gameVars.ZoneDatMtx[i][j];
            if (cell->sceneDat0x4 && (cell->flag & 1)) {
                cell->flag &= ~1;
                ZoneMoveSceneDat(cell->sceneDat0x4, cell->index);
            }
            if (cell->SceneDat0x14 && (cell->flag & 2)) {
                cell->flag &= ~2;
                ZoneMoveSceneDat(cell->SceneDat0x14, cell->index);
            }
            if (cell->mapPointer && gZoneAudioReload)
                audio_ref_objs(&gGlobals.SFXStruct, &cell->mapPointer->dat, cell->MapTally, cell->index);
        }
    }
    gZoneAudioReload = 0;
}

// Teleport <player> with teleporter <tp>: load the new map and cells, place
// the player at the reference point (or move by <offset>) and the camera.
void TeleportPlayer(playerData *player, voxelObject *tp, vec3f *offset) {
    voxelObject *camPoint = NULL;
    voxelObject *refPoint = NULL;
    GlobalsSub *vars = &gGlobals.gameVars;
    u16 posPoint = tp->teleport.refPoint_Pos;
    u16 camRef = tp->teleport.refPoint_Cam;
    const vec3f doorPlace = tp->header.pos;   // PORT: read here (the door's map is freed below)
    s32 oldSky = gGlobals.sky.Type;
    teleport_dat *door = &tp->teleport;
    memset_voxelChart_entries();
    clear_camera_voxel_pointer();
    Port_PadRoomCameraArrival();   // PORT (U35): the room places the camera first
    bool moved = false;
    set_playerdata_zoneDatByte(door->MapShort1, door->MapShort2);
    set_SFX_ZoneDatByte(&gGlobals.SFXStruct, door->MapShort1, door->MapShort2);
    vars->mapDatA = door->MapDatA;
    vars->mapShort1 = door->MapShort1;
    vars->mapShort2 = door->MapShort2;
    vars->mapDatB = 0xFFFF;
    vars->mapDatC = 0xFFFF;
    BorgMaps::LoadMap(vars->mapDatA, -1, -1, false);
    clear_music_no_expPak();
    if (offset == NULL) no_TP_vec3 = 1;
    loadGameBorgScenes(door->MapShort1, door->MapShort2);
    vec3f move;
    STACK_PAD(move);
    if (offset != NULL) {
        Vec3Copy(offset, &move);
        moved = true;
    }
    else {
        if (gGlobals.sky.Type == SkyType4) Camera::SetMode(&gCamera, 1);
        if (gGlobals.sky.Type == SkyTypeOutdoor) Camera::SetMode(&gCamera, 0);
        if (posPoint != 0x7FF8) {
            refPoint = FindReferncePoint(&vars->ZoneDatMtx[1][1].mapPointer->dat, posPoint);
            // PORT FIX: a point the map doesn't have (one door's, out of a patio nothing leads to): the door's own place
            move = refPoint ? refPoint->header.pos : doorPlace;
        }
        else move = tp->header.pos;
        if (camRef) camPoint = FindReferncePoint(&vars->ZoneDatMtx[1][1].mapPointer->dat, camRef);
        if (player) Vec3Sub(&move, &move, &player->collision.pos);
        move.y = 0.0f;
        if (refPoint) {
            refPoint->refpoint.position.y = 0.0f;
            Vec3Normalize(&refPoint->refpoint.position);
            if (Vec3Length(&refPoint->refpoint.position) > 0.5)
                Vec2Set(&player->facing, -refPoint->refpoint.position.x, -refPoint->refpoint.position.z);
        }
    }
    if (player) {
        ApplyZoneVelocity(&move, player);
        Vec3Copy(&player->collision.pos, &move);
        float groundY;
        if (refPoint != NULL) groundY = refPoint->header.pos.y;
        else groundY = player->collision.pos.y;
        if (!moved) {
            if (!Actor::CheckCollision(player, groundY - player->collision.radius, 1, 0))
                Actor::CheckCollision(player, 0.0f, 0, 0);
            gGlobals.gameVars.weather.rainParticles = NULL;
            Particle::ResetEmmiters(&gGlobals.gameVars.particleHead);
        }
        Camera::SetRestPoint(&gCamera, &player->collision.pos);
    }
    if (camPoint != NULL) Camera::SetPos(&gCamera, &camPoint->header.pos);
    else if (player && offset == NULL) {
        Camera_struct *cam = &gCamera;
        if (gGlobals.sky.Type == SkyType4) {
            vec3f pos = player->collision.pos;
            STACK_PAD(pos);
            vec3f aim = player->collision.pos;
            STACK_PAD(aim);
            aim.y += cam->camHeight;
            pos.x -= player->facing.x * 4.0f;
            pos.y += 3.0f;
            pos.z -= player->facing.y * 4.0f;
            Camera::SetPos(cam, &pos);
            Camera::SetAim(cam, &aim);
        }
        else {
            vec3f aim = player->collision.pos;
            STACK_PAD(aim);
            aim.y += cam->camHeight;
            Camera::SetAim(cam, &aim);
            cam->rotationXZ = player->facing;
            Vec2Scale(&cam->rotationXZ, -1.0f);
            Camera::GetFollowPos(cam, &aim);
            Camera::SetPos(cam, &aim);
        }
    }
    gCamera.snapCount = 5;
    if (offset == NULL || refPoint != NULL) {
        for (s16 i = 0; i < 9; i++) vars->ZoneDatMtx[i / 3][i % 3].alpha = 0xFF;
    }
    if (oldSky != gGlobals.sky.Type) {
        if (gGlobals.sky.Type == SkyType4) { // indoors: no sun and moon
            Sundial::ToggleMoon(0);
            Sundial::ToggleSun(0);
        }
        else {
            Sundial::ToggleMoon(1);
            Sundial::ToggleSun(1);
        }
    }
    if (MINIMAP.active) {
        MINIMAP.savedPlayerPos.x = gPlayer->collision.pos.x;
        MINIMAP.savedPlayerPos.y = gPlayer->collision.pos.y;
        MINIMAP.savedPlayerPos.z = gPlayer->collision.pos.z;
        MINIMAP.UpdateSection(vars->mapShort1, vars->mapShort2);
    }
}

// Catch a player that fell out of the world, and move into the next cell
// when the player walks out of this one.
void ConfirmPlayerWithinZone(playerData *player, Borg9Data *map) {
    vec3f *pos = &player->collision.pos;
    if (!player->isAlaron) {
        if (pos->y < -50.0f || player->collision.vel.y < -0.3) {
            player->collision.pos.y = 50.0f;
            Vec3Set(&player->collision.vel, 0.0f, 0.0f, 0.0f);
            if (!Actor::CheckCollision(player, 0.0f, 0, 0)) player->collision.vel.y = -0.054f;
            N64PRINT("Where's the player??\n");   // PORT: \n escapes (were raw newlines inside the string)
            return;
        }
    }
    if (pos->x < 0.0f || pos->z < 0.0f || gGlobals.gameVars.mapCellSize.x < pos->x ||
        gGlobals.gameVars.mapCellSize.y < pos->z) {
        s16 x = gGlobals.gameVars.mapShort1;
        s16 y = gGlobals.gameVars.mapShort2;
        vec3f move;
        STACK_PAD(move);
        move.x = move.y = move.z = 0.0f;
        if (pos->x < 0.0f) {
            x--;
            move.x = gGlobals.gameVars.mapCellSize.x;
        }
        if (pos->x > gGlobals.gameVars.mapCellSize.x) {
            x++;
            move.x = -gGlobals.gameVars.mapCellSize.x;
        }
        if (pos->z < 0.0f) {
            y--;
            move.z = gGlobals.gameVars.mapCellSize.y;
        }
        if (pos->z > gGlobals.gameVars.mapCellSize.y) {
            y++;
            move.z = -gGlobals.gameVars.mapCellSize.y;
        }
        // PORT (K11a, B23): no cell there (the world's edge, reached through a wall): the player stays in his cell,
        // held at its edge. The ROM went on and CRASHed ("LoadGameBorgScenes: Center scene not in Borg"), and a save
        // made in that spot crashed on every load.
        if (!Port_MapCellExists(gGlobals.gameVars.mapDatA, x, y)) {
            static u32 sLogged;
            if (sLogged++ < 8)
                Port_Log("map: no cell (%d, %d) in region %d beyond the player's (%d, %d): held at the edge", x, y,
                         gGlobals.gameVars.mapDatA, gGlobals.gameVars.mapShort1, gGlobals.gameVars.mapShort2);
            const float in = 1.0f;   // (0.05 left him wedged against the edge)
            if (pos->x < 0.0f) pos->x = in;
            if (pos->x > gGlobals.gameVars.mapCellSize.x) pos->x = gGlobals.gameVars.mapCellSize.x - in;
            if (pos->z < 0.0f) pos->z = in;
            if (pos->z > gGlobals.gameVars.mapCellSize.y) pos->z = gGlobals.gameVars.mapCellSize.y - in;
            player->collision.vel.x = 0.0f;
            player->collision.vel.z = 0.0f;
            return;
        }
        set_teleport_obj_A(gGlobals.gameVars.mapDatA, x, y, &move);
    }
}

// Load scene <b5> for a cell.
SceneData *load_borg_5_func(u32 b5) {
    SceneData *scene = BorgAnimLoadScene(b5);
    Scene::SetFlag4(scene);
    Scene::SetFlag40(scene);
    Scene::SetFogFlag(scene);
    return scene;
}

// Set a scene's fog and tint (<tint>: also the map's main colour; <col>: an
// extra colour mixed in), with <alpha>.
void SetSceneColors(SceneData *scene, u8 alpha, u8 tint, u32 col) {
    Scene::SetFlag40(scene);
    float fog = gGlobals.gameVars.weather.fogTime;
    if (dialoug_active) fog = 0.0f;
    Scene::SetFogPlane(scene, 996 - (s16)(fog * 40.0f), 1000);
    Scene::SetFogColor(scene, gFogColor.R, gFogColor.G, gFogColor.B, gFogColor.A);
    if (tint) {
        if (col) { // halfway between the main colour and <col>
            Color32 mix;
            STACK_PAD(mix);
            Color32 extra = *(Color32 *)&col;
            STACK_PAD(extra);
            mix.R = (gMainColor.R + extra.R) >> 1;
            mix.G = (gMainColor.G + extra.G) >> 1;
            mix.B = (gMainColor.B + extra.B) >> 1;
            tint_color_with_screenfade(&mix, gGlobals.brightness);
            Scene::SetModelTint(scene, mix.R, mix.G, mix.B, alpha);
            return;
        }
        Scene::SetModelTint(scene, gMainColor.R, gMainColor.G, gMainColor.B, alpha);
    }
    if (col) {
        Color32 c = *(Color32 *)&col;
        STACK_PAD(c);
        tint_color_with_screenfade(&c, gGlobals.brightness);
        Scene::SetModelTint(scene, c.R, c.G, c.B, alpha);
    }
}

// Is <obj> nearer to the camera than its aim point? Then *outx is <obj>'s
// distance from the camera's line and *outy the aim's distance from that point.
u8 get_scene_obj_proximity(vec2f *obj, vec2f *cam, vec2f *aim, float *outx, float *outy) {
    vec2f toObj;
    STACK_PAD(toObj);
    vec2f toAim;
    STACK_PAD(toAim);
    *outx = *outy = 0.0f;
    Vec2Sub(&toAim, aim, cam);
    Vec2Sub(&toObj, obj, cam);
    float objDist = Vec2Normalize(&toObj);
    float aimDist = Vec2Normalize(&toAim);
    if (aimDist < objDist) return false;
    Vec2Scale(&toAim, objDist);
    Vec2Sum(&toObj, cam, &toAim); // the point on the camera's line nearest to <obj>
    *outx = Vec2Dist(&toObj, obj);
    *outy = Vec2Dist(&toObj, aim);
    return true;
}

// Without the Expansion Pak: free model <index> of scene object <scene>.
void NoExpPak_ClearSceneVoxelIndex(Scene_obj_dat *scene, u16 index) {
    if (!gExpPakFlag && scene->borgArray[index].b7) {
        if (scene->sceneflags & SceneObj_B7) FREEQB7(scene->borgArray[index].b7);
        else FREEQSCENE(scene->borgArray[index].sceneDat);
    }
}

// Without the Expansion Pak: free all models of scene object <scene>.
void NoExpPak_ClearSceneVoxel(Scene_obj_dat *scene) {
    if (!gExpPakFlag) {
        for (u16 i = 0; i < scene->BorgCount; i++) {
            if (scene->borgArray[i].b7) {
                if (scene->sceneflags & SceneObj_B7) FREEQB7(scene->borgArray[i].b7);
                else FREEQSCENE(scene->borgArray[i].sceneDat);
            }
        }
    }
}

// Render the scene objects (trees, houses...) of the collision section
// (secX, secY) of <map>, whose cell is at (cellX, cellZ) from the centre:
// pick the level of detail by distance, fade objects at the edge of the view
// and those between the camera and its aim, and load models as needed.
Gfx *RenderVoxelScenes(Gfx *gfx, Borg9Data *map, vec3f *posLocal, s16 secX, s16 secY, float cellX, float cellZ) {
    return RenderVoxelScenesList(gfx, map, posLocal, getCollideSection(map, secX, secY), cellX, cellZ);
}

// PORT (N1): the body of RenderVoxelScenes over a given list of objects (<section>), so DRAW DISTANCE can run it
// once per cell over every scenery object (Port_FarSceneryRender) instead of once per section.
Gfx *RenderVoxelScenesList(Gfx *gfx, Borg9Data *map, vec3f *posLocal, CollideSection *section, float cellX, float cellZ) {
    float viewEdge = Port_PictureViewCos(__cosf(0.6544875f), 0.6544875f);   // PORT (stage H3): wider in a wide window
    float viewFade = Port_PictureViewCos(__cosf(0.7417525f), 0.7417525f);
    vec3f pos;
    STACK_PAD(pos);
    vec2f camPos;
    STACK_PAD(camPos);
    vec2f camAim;
    STACK_PAD(camAim);
    camPos.x = gCamera.pos.x;
    camPos.y = gCamera.pos.z;
    camAim.x = gCamera.aim.x;
    camAim.y = gCamera.aim.z;
    pos.x = posLocal->x + cellX;
    pos.y = posLocal->y;
    pos.z = posLocal->z + cellZ;
    for (s16 n = 0; n < section->voxelSceneCount; n++) {
        u16 objIndex = section->voxelIndecies[n];
        voxelObject *obj = &map->voxelObjs[objIndex];
        Gsprintf("RenderVoxelScenes\nIndex: %d\ntype: %d\nScenes: (%d, %d, %d)\nAddress: %08x", objIndex,
                 obj->header.type, obj->scene.borgArray[0].borgIndex, obj->scene.borgArray[1].borgIndex,
                 obj->scene.borgArray[2].borgIndex, (u32)(uintptr_t)obj);   // PORT: %08x shows the pointer's low 32 bits
        if (obj->header.type != VOXEL_Scene) continue;
        if (!(obj->header.Bitfeild & VOXEL_Active)) continue;
        Scene_obj_dat *sceneObj = &obj->scene;
        if (obj->header.timestamp >= gGlobals.ticker) continue;
        obj->header.timestamp = gGlobals.ticker;
        float dist = Vec3Dist(&pos, &obj->header.pos);
        float reach = Port_DrawDistanceScenery();   // PORT (N1): 1 as shipped
        float size = obj->header.size * reach;
        if (dist < size) {
            vec2f objPos2;   // (for the camera test below)
            STACK_PAD(objPos2);
            u8 alpha = 0xFF;
            if (!(obj->scene.sceneflags & SceneObj_0004) || size * 0.5 < dist) {
                vec2f objPos;
                STACK_PAD(objPos);
                Vec2Set(&objPos, obj->header.pos.x, obj->header.pos.z);
                objPos.x -= cellX;
                objPos.y -= cellZ;
                float facing = three_vec2_proximities(&camPos, &camAim, &objPos);
                if (facing <= viewEdge) {
                    if (facing <= viewFade) alpha = 0;
                    else alpha = ((facing - viewFade) / (viewEdge - viewFade)) * 255.0;
                }
            }
            if (alpha == 0) {
                NoExpPak_ClearSceneVoxel(sceneObj);
                continue;
            }
            if (!(sceneObj->sceneflags & 1)) { // fade objects that stand in the camera's way
                float sideDist, aimDist;
                objPos2.x = obj->header.pos.x;
                objPos2.y = obj->header.pos.z;
                if (get_scene_obj_proximity(&objPos2, &camPos, &camAim, &sideDist, &aimDist) &&
                    sideDist < (float)(aimDist * 0.35)) {
                    float f = (sideDist / (float)(aimDist * 0.35)) * 159.0f;
                    alpha = (u8)f + 0x60;
                }
            }
            u16 shownLevel = 0;
            for (s16 level = sceneObj->BorgCount - 1; level >= 0; level--) {
                float nearDist = 0.0f;
                float farDist = sceneObj->borgArray[level].renderProx * reach;   // PORT (N1)
                if (level != 0) nearDist = sceneObj->borgArray[level - 1].renderProx * reach;
                nearDist -= 2.0f;   // (overlap the previous level by 2)
                if (nearDist <= dist && dist <= farDist) {
                    u8 levelAlpha = 0xFF; // fade between the levels of detail
                    if (farDist - 1.0f < dist) levelAlpha = (farDist - dist) * 255.0f;
                    float fadeStart = nearDist + 1.0f;
                    if (dist < fadeStart) levelAlpha = (1.0f - (fadeStart - dist)) * 255.0f;
                    u8 drawAlpha = (levelAlpha < alpha) ? levelAlpha : alpha;
                    TransparentModel *later;   // drawn after the opaque ones
                    if ((drawAlpha < 0xFF || (sceneObj->sceneflags & SceneObj_0040)) && voxel_counter < kPortTransparentModels) {   // PORT (N1): the table full: drawn in place
                        later = &gTransparentModels[voxel_counter++];
                        later->SceneDat = NULL;
                        later->flags = 0;
                    }
                    else later = NULL;
                    // this level's model slot (3 words per level); written this way to match the
                    // original: the byte offset is worked out first and added to the slots' base
                    // PORT: was the slots' base plus level * 12, the N64 size of a SceneVoxelModel (16 on PC: an
                    // 8-byte pointer); the same slot, indexed (A4 M5: the title's fly-through crashed here)
                    Borg7Header **model = &sceneObj->borgArray[level].b7;
                    SceneData *scene;
                    if (*model == NULL) { // load it
                        if (sceneObj->sceneflags & SceneObj_B7) {
                            if (!NoExpPak_memCheck(MEMCHECK_Borg7)) continue;
                            Borg7Header *b7 = loadBorg7(sceneObj->borgArray[0].borgIndex, &gGlobals.gameVars.particleHead);
                            sceneObj->borgArray[0].b7 = b7;
                            scene = b7->sceneDat;
                            Borg7_SetAnimation(b7, 0);
                            if (obj->header.flagB) {
                                if ((getEventFlag(obj->header.flagB) && !(obj->header.Bitfeild & VOXEL_Used)) ||
                                    (!getEventFlag(obj->header.flagB) && (obj->header.Bitfeild & VOXEL_Used))) {
                                    Borg7_SetAnimation(sceneObj->borgArray[0].b7, 1);
                                    Borg7_TickAnimation(sceneObj->borgArray[0].b7, 2);
                                }
                            }
                        }
                        else {
                            if (!NoExpPak_memCheck(MEMCHECK_SceneObj)) continue;
                            SceneData *loaded = BorgAnimLoadScene(sceneObj->borgArray[level].borgIndex);
                            *model = (Borg7Header *)loaded;
                            scene = loaded;
                        }
                        guMtxIdentF(scene->matrixA);
                        guMtxIdentF(scene->matrixB);
                        Scene::SetFlag10(scene);
                        Scene::SetFlag4(scene);
                        Scene::SetFlag40(scene);
                        Scene::SetFogFlag(scene);
                        Scene::MatrixARotate(scene, sceneObj->rotation.y * RadInDeg_f, sceneObj->rotation.x * RadInDeg_f,
                                             sceneObj->rotation.z * RadInDeg_f);
                        Scene::MatrixANormalizeScale(scene, sceneObj->scale.x, sceneObj->scale.y, sceneObj->scale.z);
                        if (sceneObj->sceneflags & SceneObj_B7) {
                            Scene::SetLightData(scene);
                            Scene::SceneSetMaxDynamicDirLights(scene, 2);
                        }
                    }
                    if (sceneObj->sceneflags & SceneObj_B7) scene = sceneObj->borgArray[0].b7->sceneDat;
                    else {
                        // (the slots' base again, as its own value: written this way to match the
                        // original, which keeps a copy of the base for this read)
                        // PORT: indexed, as above (level * 12 was the N64 element size)
                        scene = sceneObj->borgArray[level].sceneDat;
                    }
                    // written this way to match the original: these dead stores are dropped later, but
                    // the game's compiler still counted them when it sized its common-subexpression
                    // table, which decides the stack slots of three values kept across the calls
                    u32 tint;
                    tint = 1; tint = 2; tint = 3; tint = 4; tint = 5; tint = 6; tint = 7; tint = 8; tint = 9; tint = 10; tint = 11; tint = 12;
                    tint = 0;
                    if (sceneObj->sceneflags & SceneObj_Tint) tint = *(u32 *)&sceneObj->tint;
                    Scene::MatrixASetPos(scene, obj->header.pos.x - cellX, obj->header.pos.y, obj->header.pos.z - cellZ);
                    if (sceneObj->borgArray[1].borgIndex == BORG5_OrianaLight && level == 0 && shownLevel == 0) {
                        // Oriana's path lights: gone once the last level is reached
                        obj->header.Bitfeild &= ~VOXEL_Active;
                        GlobalsSub *vars = &gGlobals.gameVars;
                        passto_WriteTo_VoxelChart(section->voxelIndecies[n], vars->mapDatA, vars->mapShort1,
                                                  vars->mapShort2, ZoneCenter, VOXEL_Scene, 0x10);
                    }
                    shownLevel = level;
                    if (sceneObj->sceneflags & SceneObj_B7) {
                        Borg7_TickAnimation(sceneObj->borgArray[0].b7, (u16)gGlobals.delta);
                        set_sun_light(scene, obj->scene.sceneflags, obj, (levelAlpha < alpha) ? levelAlpha : alpha, (s16)gGlobals.delta);
                        passto_InitLight_2(&gGlobals.gameVars.DynamicLights, scene, &obj->header.pos, gGlobals.delta);
                        passto_initLight(scene, map, obj, gGlobals.delta);
                        if (later != NULL) {
                            later->b7 = sceneObj->borgArray[0].b7;
                            later->flags |= SceneObj_B7;
                        }
                        else gfx = Borg7_Render(gfx, sceneObj->borgArray[0].b7);
                    }
                    else {
                        SetSceneColors(scene, (levelAlpha < alpha) ? levelAlpha : alpha, 1, tint);
                        if (later != NULL) later->SceneDat = scene;
                        else gfx = BorgAnimDrawScene(gfx, scene);
                    }
                }
                else NoExpPak_ClearSceneVoxelIndex(sceneObj, level);
            }
        }
        else NoExpPak_ClearSceneVoxel(sceneObj);
    }
    Gsprintf("Finished RenderVoxelScenesInZone\n");
    return gfx;
}

// Draw cell <cell>'s main model.
Gfx *RenderCellModel(Gfx *g, ZoneDat *cell) {
    if (cell->sceneDat0x4) {
        SetSceneColors(cell->sceneDat0x4, cell->alpha, 1, 0);
        g = BorgAnimDrawScene(g, cell->sceneDat0x4);
        Port_SeamWeldCell(cell);   // PORT (N7b): once drawn (its matrices computed), the cell's edges are welded to its neighbours'
    }
    return g;
}

// Draw cell <cell>'s second (transparent) model.
Gfx *RenderCellModel2(Gfx *g, ZoneDat *cell) {
    if (cell->SceneDat0x14 && cell->sceneDat0x4) {
        SetSceneColors(cell->SceneDat0x14, cell->alpha, 1, 0);
        g = BorgAnimDrawScene(g, cell->SceneDat0x14);
    }
    return g;
}

// Does the line a-b cross the edge c-d (horizontal; vertical with <swap>)?
u8 LineCrossesEdge(vec2f *a, vec2f *b, vec2f *c, vec2f *d, s16 swap) {
    s16 below = 0; // how many ends lie below the edge
    vec2f p1;
    STACK_PAD(p1);
    vec2f p2;
    STACK_PAD(p2);
    vec2f edge0;
    STACK_PAD(edge0);
    vec2f edge1;
    STACK_PAD(edge1);
    if (swap) {
        p1.x = a->y;
        p1.y = a->x;
        p2.x = b->y;
        p2.y = b->x;
        edge0.x = c->y;
        edge0.y = c->x;
        edge1.x = d->y;
        edge1.y = d->x;
    }
    else {
        Vec2Copy(a, &p1);
        Vec2Copy(b, &p2);
        Vec2Copy(c, &edge0);
        Vec2Copy(d, &edge1);
    }
    // written this way to match the original (last resorts): p1.y is pinned to the register the
    // original loads it into, and the empty asm (emits nothing) keeps the p2.y load before the
    // first test, where the original has it
    float firstY = p1.y;
    float edgeY = edge1.y;
    float d1 = firstY - edgeY;
    float y2 = p2.y;
    float d2 = y2 - edgeY;
    if (d1 < 0.0f) below = 1;
    if (d2 < 0.0f) below++;
    if (below != 1) return false;  // both ends on the same side
    // One on each side: where does the line meet the edge?
    // (last resort: total, the first absolute value, is pinned to the original's register)
    float total = d1;
    if (total < 0.0f) total = -total;
    float part = d1 < 0.0f ? -d1 : d1;
    if (d2 < 0.0f) total -= d2;
    else total += d2;
    u8 crosses = false;
    // (d2 is now the ratio; written this way to match the original: the do-while (0) makes
    // no code but weighs the ratio's uses more)
    do d2 = part / total; while (0);
    float x = p1.x - (p1.x - p2.x) * d2;
    if (edge0.x <= x && x <= edge1.x) crosses = true;
    return crosses;
}

// Is cell (row, column) out of the camera's view?
u8 IsCellOutOfView(s16 row, s16 column) {
    vec2f corner[4];  // the cell's corners, 20 units further out
    STACK_PAD(corner);
    struct {
        vec2f cam;
        vec2f rays[3];  // the view: straight ahead, and the cone's two edges
    } view;
    STACK_PAD(view);
    float left = (float)(row - 1) * gGlobals.gameVars.mapCellSize.x;
    float top = (float)(column - 1) * gGlobals.gameVars.mapCellSize.y;
    float far = 200.0f;  // how far the view reaches
    view.rays[0].x = gCamera.rotationXZ.x * far;
    view.rays[0].y = gCamera.rotationXZ.y * far;
    float right = left + gGlobals.gameVars.mapCellSize.x;
    float bottom = top + gGlobals.gameVars.mapCellSize.y;
    corner[0].x = left - 20.0f;
    view.cam.x = gCamera.pos.x;
    corner[0].y = top - 20.0f;
    view.cam.y = gCamera.pos.z;
    corner[1].x = right + 20.0f;
    corner[2].y = bottom + 20.0f;
    corner[1].y = corner[0].y;
    corner[2].x = corner[0].x;
    corner[3].x = corner[1].x;
    corner[3].y = corner[2].y;
    float angle = 42.5f;  // half the view cone
    Vec2Copy(&view.rays[0], &view.rays[1]);
    Vec2Rot(&view.rays[1], -angle);
    Vec2Sum(&view.rays[1], &view.cam, &view.rays[1]);
    Vec2Copy(&view.rays[0], &view.rays[2]);
    Vec2Rot(&view.rays[2], angle);
    Vec2Sum(&view.rays[2], &view.cam, &view.rays[2]);
    Vec2Sum(&view.rays[0], &view.rays[0], &view.cam);
    Vec2Sum(&view.rays[1], &view.rays[1], &view.cam);
    Vec2Sum(&view.rays[2], &view.rays[2], &view.cam);
    for (s16 i = 1; i <= 3; i++) {
        vec2f *ray = &view.rays[i - 1];
        if (LineCrossesEdge(&view.cam, ray, &corner[0], &corner[1], false)) return false;
        if (LineCrossesEdge(&view.cam, ray, &corner[2], &corner[3], false)) return false;
        if (LineCrossesEdge(&view.cam, ray, &corner[0], &corner[2], true)) return false;
        if (LineCrossesEdge(&view.cam, ray, &corner[1], &corner[3], true)) return false;
        if (i > 1) {
            if (LineCrossesEdge(&view.rays[0], ray, &corner[0], &corner[1], false)) return false;
            if (LineCrossesEdge(&view.rays[0], ray, &corner[2], &corner[3], false)) return false;
            if (LineCrossesEdge(&view.rays[0], ray, &corner[0], &corner[2], true)) return false;
            if (LineCrossesEdge(&view.rays[0], ray, &corner[1], &corner[3], true)) return false;
        }
    }
    return true;
}

// Render the cells: the neighbours in view (loading or freeing their models)
// with their scene objects, the centre cell, particles and players.
void RenderZones(Gfx **GG, vec3f *pos, s16 delta) {
    bool cameraInside = true;
    GlobalsSub *vars = &gGlobals.gameVars;
    s16 neighbours[8][2] = {{0, 0}, {2, 0}, {0, 2}, {2, 2}, {1, 0}, {1, 2}, {0, 1}, {2, 1}};
    STACK_PAD(neighbours);
    Gfx *g = *GG;
    Scene::UnsetFlag40(vars->ZoneDatMtx[1][1].sceneDat0x4);
    // PORT (U80, Jeremy's report 2026-11-30-171147: the land past the menu gone after a conversation gave him items):
    // a conversation draws to 125, the walking view to 180 as shipped; DRAW DISTANCE's far cells reach 240 or 330, so
    // in a conversation (and in the menu's picture taken from it) everything past 125 vanished. Its far plane now
    // grows with the setting: 125 x far / 180 (125 at ORIGINAL)
    if (gGlobals.gameStateA == GameStateA_Dialog)
        Scene::SetNearFarPlanes(vars->ZoneDatMtx[1][1].sceneDat0x4, 0.1f, 125.0f * Port_DrawDistanceFar() / 180.0f);
    // PORT (U35d, B89): indoors the free camera can rest 0.6 from a wall; a near plane of 1.0 cut the side walls
    // away and showed the void behind them. Off the Overworld (U35g: also the walled open-air cells, Ehud's Tower's
    // top, courtyards) on the map it is 0.2 (dialogue already uses 0.1); on the Overworld 1.0.
    else if (gGlobals.gameStateA == GameStateA_1 && (s16)gGlobals.gameVars.mapDatA != MAPA_Overworld)
        Scene::SetNearFarPlanes(vars->ZoneDatMtx[1][1].sceneDat0x4, 0.2f, Port_DrawDistanceFar());
    else Scene::SetNearFarPlanes(vars->ZoneDatMtx[1][1].sceneDat0x4, 1.0f, Port_DrawDistanceFar());   // PORT (N1): 180 as shipped
    TickSceneAnimation(vars->ZoneDatMtx[1][1].sceneDat0x4);
    g = gsAnimationDataMtx(g, vars->ZoneDatMtx[1][1].sceneDat0x4);
    Port_FarCellsTick(delta);   // PORT (N1): the far cells, drawn first (behind everything)
    g = Port_FarCellsRender(g);
    if (gPlayerRenderTimer) g = renderPlayers(&vars->playerHandler, g, delta, true, false);
    // is the camera inside the centre cell?
    float camX = gCamera.pos.x;
    float camZ = gCamera.pos.z;
    if (camX < 0.0f || camZ < 0.0f || vars->mapCellSize.x < camX || vars->mapCellSize.y < camZ)
        cameraInside = false;
    if (!cameraInside) g = RenderCellModel(g, &vars->ZoneDatMtx[1][1]);
    u32 hidden = vars->borg9DatPointer->byte0x1b; // bit i: neighbour i is drawn even when out of view
    u8 bit = 1;
    s16 sectionX, sectionY; // (two variables, not an array: an array would take 8 stack bytes)
    ZoneDat *cell; // (one variable for both branches, as in the original)
    for (s16 i = 0; i < 8; i++) {
        u8 thisBit = bit;
        bit <<= 1;
        if (!IsCellOutOfView(neighbours[i][0], neighbours[i][1]) || (hidden & thisBit)) {
            cell = &vars->ZoneDatMtx[neighbours[i][0]][neighbours[i][1]];
            if (!gExpPakFlag && gGlobals.QueueB.items == 0) {
                if (cell->borg5_ID && cell->sceneDat0x4 == NULL && NoExpPak_memCheck(MEMCHECK_MapSceneA)) {
                    cell->flag |= 1;
                    AllocAllocQueueItem(&gGlobals.QueueB, (void **)&cell->sceneDat0x4, 0, cell->borg5_ID, QueueType_Scene, 0);
                }
                if (cell->borg5_ID2 && cell->SceneDat0x14 == NULL && NoExpPak_memCheck(MEMCHECK_MapSceneB)) {
                    cell->flag |= 2;
                    AllocAllocQueueItem(&gGlobals.QueueB, (void **)&cell->SceneDat0x14, 0, cell->borg5_ID, QueueType_Scene, 0);
                }
            }
            if (cell->alpha < 0xFF) { // fade in
                u16 a = cell->alpha + delta * 2;
                if (a > 0xFF) a = 0xFF;
                cell->alpha = a;
            }
            if (cell->sceneDat0x4) g = RenderCellModel(g, cell);
            if (cell->mapPointer) {
                GetPosCell(&cell->mapPointer->dat, pos, &sectionX, &sectionY);
                s16 lastX = vars->mapCellSize.x / cell->mapPointer->dat.floatsB.x;
                s16 lastY = vars->mapCellSize.y / cell->mapPointer->dat.floatsB.y;
                // the cell's offset from the centre, and its section nearest to the player (written this
                // way to match the original: the offset reuses camX and camZ, as the ROM's registers do)
                camX = 0.0f;
                camZ = 0.0f;
                s16 secY = 0;
                s16 secX = 0;
                switch (cell->index) { // 0xRC: row, column (cases in the ROM's order)
                case 0x00:
                    camX = vars->mapCellSize.x;
                    camZ = vars->mapCellSize.y;
                    secX = lastX;
                    secY = lastY;
                    break;
                case 0x10:
                    camX = 0.0f;
                    camZ = vars->mapCellSize.y;
                    secX = sectionX;
                    secY = lastY;
                    break;
                case 0x20:
                    camX = -vars->mapCellSize.x;
                    camZ = vars->mapCellSize.y;
                    secX = 0;
                    secY = lastY;
                    break;
                case 0x01:
                    camX = vars->mapCellSize.x;
                    camZ = 0.0f;
                    secX = lastX;
                    secY = sectionY;
                    break;
                case 0x21:
                    camX = -vars->mapCellSize.x;
                    camZ = 0.0f;
                    secX = 0;
                    secY = sectionY;
                    break;
                case 0x02:
                    camX = vars->mapCellSize.x;
                    camZ = -vars->mapCellSize.y;
                    secX = lastX;
                    secY = 0;
                    break;
                case 0x12:
                    camX = 0.0f;
                    camZ = -vars->mapCellSize.y;
                    secX = sectionX;
                    secY = 0;
                    break;
                case 0x22:
                    camX = -vars->mapCellSize.x;
                    camZ = -vars->mapCellSize.y;
                    secX = 0;
                    secY = 0;
                    break;
                }
                g = RenderVoxelScenes(g, &cell->mapPointer->dat, pos, secX, secY, camX, camZ);
            }
        } else if (!gExpPakFlag && get_MemFree() < 0x18000) { // out of view: free its models if memory is short
            cell = &vars->ZoneDatMtx[neighbours[i][0]][neighbours[i][1]];
            if (cell->sceneDat0x4) FREEQSCENE(cell->sceneDat0x4);
            if (cell->SceneDat0x14) FREEQSCENE(cell->SceneDat0x14);
        }
    }
    if (cameraInside) g = RenderCellModel(g, &vars->ZoneDatMtx[1][1]);
    Gsprintf("ParticleHead\n");
    Particle::ProcessAndRenderParticleHead(&g, &vars->particleHead, &vars->camera.rotation, delta,
                                           Graphics::GetBufferChoice(), false);
    Gsprintf("Render Player Shadows\n");
    g = renderPlayerShadows(&PHANDLE, g);
    Gsprintf("Render Players (Water)\n");
    if (gPlayerRenderTimer == 0) g = renderPlayers(&vars->playerHandler, g, delta, true, false);
    Gsprintf("RenderVoxelScenesInZone[1][1]\n");
    getZonePositionShorts(&vars->ZoneDatMtx[1][1].mapPointer->dat, pos, &sectionX, &sectionY);
    g = RenderVoxelScenes(g, &vars->ZoneDatMtx[1][1].mapPointer->dat, pos, sectionX, sectionY, 0.0f, 0.0f);
    g = Port_FarSceneryRender(g, pos);   // PORT (N1): every section's scenery when it reaches farther (nothing as shipped)
    g = Port_CartRender(g, pos);   // PORT (U33, Q36): CART TRAVEL's carts (not in the sections' lists)
    Gsprintf("Render Players(trans)\n");
    g = renderPlayers(&vars->playerHandler, g, delta, true, true);
    Gsprintf("Finished Render Zones\n");
    *GG = g;
}

// Draw the transparent models saved by RenderVoxelScenes.
void RenderTransZones__(Gfx **GG) {
    Gfx *g = *GG;
    for (u16 i = 0; i < voxel_counter; i++) {
        if (gTransparentModels[i].flags & SceneObj_B7) g = Borg7_Render(g, gTransparentModels[i].b7);
        else g = BorgAnimDrawScene(g, gTransparentModels[i].SceneDat);
    }
    *GG = g;
    voxel_counter = 0;
}

// Draw the cells' second (transparent) models.
void renderTransZones_(Gfx **GG) {
    GlobalsSub *vars = &gGlobals.gameVars;
    s16 cells[9][2] = {{0, 0}, {2, 0}, {0, 2}, {2, 2}, {1, 0}, {1, 2}, {0, 1}, {2, 1}, {1, 1}};
    STACK_PAD(cells);
    Gfx *g = *GG;
    u8 bit = 1;
    u8 alwaysShown = vars->borg9DatPointer->byte0x1b; // bit i: cell i is drawn even out of view
    g = Port_FarCellsRenderTrans(g);   // PORT (N1)
    for (s16 i = 0; i < 9; i++) {
        if (!IsCellOutOfView(cells[i][0], cells[i][1]) || (alwaysShown & bit)) {
            ZoneDat *cell = &vars->ZoneDatMtx[cells[i][0]][cells[i][1]];
            if (cell->SceneDat0x14) g = RenderCellModel2(g, cell);
        }
        bit <<= 1;
    }
    *GG = g;
}

// Fill all 15 saved positions with <pos>.
void mapFloatDat_copy(mapFloatDat *pos) {
    gGlobals.gameVars.combatFlee = false;
    gGlobals.gameVars.mapDatFloatInd = 0;
    gGlobals.gameVars.savePosTimer = 0;
    for (u16 i = 0; i < 15; i++) COPY(&gGlobals.gameVars.MapFloatDats[i], pos);
}

// Start the zone engine in <mode> (trek, combat, title). <restore>: go back
// to the saved position (after a battle; when fleeing, the saved one nearest).
void InitZoneEngine(s16 mode, s16 restore) {
    GlobalsSub *vars = &gGlobals.gameVars; // (the map fields, camera and particles go through vars)
    s32 particleTextures[] = {BORG1_PlayerShadow, Borg1_Particle0, Borg1_Particle1, -1, Borg1_Particle2, -1,
                              Borg1_Particle4, Borg1_Particle5, Borg1_Particle6, Borg1_Particle7, Borg1_Particle8,
                              Borg1_Particle9, Borg1_Particle10, Borg1_Particle11, -1, -1, Borg1_Particle12};
    STACK_PAD(particleTextures);
    s16 maxActors = 0;
    u16 camMode = 0;
    s16 particleCount = ParticleMAX;
    gZoneEngineFreed = 0;
    engineZone_flag = 1;
    initZoneTimestamp = gGlobals.ticker;
    if (gGlobals.gameVars.zoneEngineInit) CRASH("InitZoneEngine", "Zone Engine already Initialized");
    gGlobals.gameVars.zoneEngineInit = true;
    gGlobals.gameVars.gamemodeType = mode;
    InitEnvProps();
    set_checktrigger_pointer(check_trigger);
    gGlobals.gameVars.teleVox = NULL;
    gGlobals.gameVars.tpVec3 = NULL;
    Weather::Init(&gGlobals.gameVars.weather);
    InitScriptCameras(&gGlobals.scene.scriptcamera);
    switch (gGlobals.gameVars.gamemodeType) {
    case GameMode_Combat:
        maxActors = 14;
        if (!gExpPakFlag) particleCount = ParticleJ1;
        break;
    case GameMode_Trek:
        maxActors = PLAYER_ABS_MAXPLAYERS;
        if (!gExpPakFlag) particleCount = ParticleJ0;
        break;
    case GameMode_Title:
        maxActors = 0;
        camMode = 3;
        if (!gExpPakFlag) particleCount = ParticleJ2;
        break;
    }
    mapFloatDat *saved = &gGlobals.gameVars.MapFloatDatEntry;
    if (restore) {
        // back from combat or a saved game: the saved position (when fleeing, the
        // nearest safe one)
        if (gGlobals.gameVars.combatFlee) {
            mapFloatDat *entry = saved; // (saved takes the nearest one, or falls back to the entry)
            saved = FindSavedPosition(&entry->playerVec3, entry->MapShort1, entry->MapShort2, entry->mapDatA, 0);
            if (saved) COPY(&vars->MapFloatDatEntry, saved);
            else saved = entry;
        }
        vars->mapDatA = saved->mapDatA;
        vars->mapDatB = saved->mapDatB;
        vars->mapDatC = saved->mapDatC;
        vars->mapShort1 = saved->MapShort1;
        vars->mapShort2 = saved->MapShort2;
        BorgMaps::LoadMap(vars->mapDatA, vars->mapDatB, vars->mapDatC, false);
        clear_music_no_expPak();
        vars->playerPos2d.x = saved->playerVec3.x;
        vars->playerPos2d.y = saved->playerVec3.z;
    }
    else {
        BorgMaps::LoadMap(vars->mapDatA, vars->mapDatB, vars->mapDatC, false);
        clear_music_no_expPak();
    }
    InitPlayerHandler(&vars->camera, maxActors, BORG1_PlayerShadow);
    Particle::InitParticleHead(&vars->particleHead, gGlobals.gameVars.borg9DatPointer, particleCount, ARRAY_COUNT(particleTextures),
                               particleTextures);
    SetZoneDatIndices();
    no_TP_vec3 = 1;
    loadGameBorgScenes(vars->mapShort1, vars->mapShort2);
    if (restore) {
        passto_camera_init(&vars->camera, vars->borg9DatPointer, &saved->cameraVec3, camMode);
        if (gPlayer) {
            gPlayer->facing = saved->playerVec2;
            Camera::SetAim(&vars->camera, &gPlayer->collision.pos);
        }
    }
    else {
        vec3f camPos;
        STACK_PAD(camPos);
        CLEAR(&camPos);
        passto_camera_init(&vars->camera, vars->borg9DatPointer, &camPos, camMode);
        if (gPlayer && gPlayer->state == 0) {
            Camera::SetAim(&vars->camera, &gPlayer->collision.pos);
            Camera::GetFollowPos(&vars->camera, &camPos);
            Camera::SetPos(&vars->camera, &camPos);
        }
    }
    init_dynamic_light(&gGlobals.gameVars.DynamicLights);
    switch (mode) {
    case GameMode_Combat:
        PHANDLE.float_0x68 = 128.0f;
        PHANDLE.shadowDist = 128.0f;
        break;
    case GameMode_Trek:
        PHANDLE.float_0x68 = 30.0f;
        PHANDLE.shadowDist = 20.0f;
        break;
    case GameMode_Title:
        PHANDLE.float_0x68 = 0.0f;
        PHANDLE.shadowDist = 0.0f;
        break;
    default:
        CRASH("ZoneEngineInit", "Unknown Engine Mode");
    }
    if (MINIMAP.active) {
        if (gPlayer) {
            MINIMAP.savedPlayerPos.x = gPlayer->collision.pos.x;
            MINIMAP.savedPlayerPos.y = gPlayer->collision.pos.y;
            MINIMAP.savedPlayerPos.z = gPlayer->collision.pos.z;
        }
        MINIMAP.UpdateSection(vars->mapShort1, vars->mapShort2);
    }
}

// Save the current map, cell, <player>'s position and the camera into <saved>.
void SaveEngineZone(playerData *player, mapFloatDat *saved) {
    GlobalsSub *vars = &gGlobals.gameVars;
    if (!engineZone_flag) {
        N64PRINT("SaveZoneEngine Aborted");
        return;
    }
    saved->mapDatA = vars->mapDatA;
    saved->mapDatB = vars->mapDatB;
    saved->mapDatC = vars->mapDatC;
    saved->MapShort1 = vars->mapShort1;
    saved->MapShort2 = vars->mapShort2;
    if (player) {
        saved->playerVec3 = player->collision.pos;
        saved->playerVec2 = player->facing;
    }
    else {
        Vec3Set(&saved->playerVec3, 0.0f, 0.0f, 0.0f);
        Vec2Set(&saved->playerVec2, 1.0f, 0.0f);
    }
    saved->cameraVec3 = gCamera.pos;
}

// Stop and free the music; <clearAll>: forget the queued music too.
void clear_music_values(u16 clearAll) {
    if (gGlobals.gameVars.BGM) {
        DCM::Remove(gGlobals.gameVars.BGMIndex, gGlobals.gameVars.BGMID);
        free_borg_12(gGlobals.gameVars.BGM);
        gGlobals.gameVars.BGM = NULL;
    }
    if (clearAll) {
        gGlobals.gameVars.Borg12Next2 = 0;
        gGlobals.gameVars.Borg12Next = 0;
        gGlobals.gameVars.BGMID = 0;
        gGlobals.gameVars.BGMIndex = 0;
    }
}

// Without the Expansion Pak: free the music now when other music comes next.
void clear_music_no_expPak() {
    if (!gExpPakFlag && gGlobals.gameVars.Borg12Next &&
        gGlobals.gameVars.Borg12Next != gGlobals.gameVars.Borg12Next2)
        clear_music_values(false);
}

// Start the queued music (if it's new), and keep the music playing.
void update_BGM_() {
    if (gGlobals.gameVars.Borg12Next) {
        if (gGlobals.gameVars.Borg12Next != gGlobals.gameVars.Borg12Next2) {
            clear_music_values(0);
            if (gGlobals.gameVars.Borg12Next > 0) {
                gGlobals.gameVars.BGM = loadBorg12(gGlobals.gameVars.Borg12Next);
                DCM::Add(&gGlobals.gameVars.BGMIndex, &gGlobals.gameVars.BGMID, &gGlobals.gameVars.BGM->dat->sub,
                         gGlobals.VolBGM * 255.0f, 0x80, 1, -1, 0);
            }
        }
        gGlobals.gameVars.Borg12Next2 = gGlobals.gameVars.Borg12Next;
        gGlobals.gameVars.Borg12Next = 0;
    }
    if (gGlobals.gameVars.BGM)
        DCM::Start(gGlobals.gameVars.BGMIndex, gGlobals.gameVars.BGMID, gGlobals.VolBGM * 255.0f);
}

// Stop the zone engine. <keepMusic>: the music goes on.
void FreeZoneEngine(u16 keepMusic) {
    Process_queue_B(&gGlobals.QueueB, 1);
    if (gGlobals.gameVars.zoneEngineInit == 0) CRASH("FreeZoneEngine", "Zone Engine Not Initialized");
    gGlobals.gameVars.zoneEngineInit = 0;
    if (!keepMusic) clear_music_values(true);
    Particle::FreeEmmiters(&gGlobals.gameVars.particleHead);
    Weather::Free(&gGlobals.gameVars.weather);
    zonedat_clear_all();
    clear_camera_voxel_pointer();   // PORT FIX: (its target too, an actor's place: the actors go below)
    FreeScriptCameras(&gGlobals.scene.scriptcamera);
    ClearPlayerCamFocus();
    FreePlayerHandler();
    dynamic_lights_free_all(&gGlobals.gameVars.DynamicLights);
    FreeEnvProps();
    Sky::SetBackgroundType(2, 0, 0.0f);
}

// One frame of the zone engine: triggers, teleporting, music, players,
// saving the position, the camera, then rendering sky, cells and particles.
void handleZoneEngineFrame(Gfx **GG, s16 delta, playerData *player) {
    GlobalsSub *vars = &gGlobals.gameVars;
    Gfx *g = *GG;
    s32 iDelta = delta;
    Gsprintf("Handle Zone Engine Frame");
    if (player) ProcessVoxelObjects(player);
    if (FreeZoneEngineTimestamp == handeZoneEngineTimestamp)
        CRASH("HandleZoneEngineFrame", "HandleZoneEngineFrame AND\nFreeZoneEngineMemory called on\nthe same frame!");
    handeZoneEngineTimestamp = gGlobals.ticker;
    if (player) ConfirmPlayerWithinZone(player, vars->borg9DatPointer);
    if (gGlobals.screenFadeMode == ScreenFade_None) update_BGM_();
    if (vars->teleVox != NULL && gGlobals.screenFadeMode == ScreenFade_None) {
        u8 overworldToOverworld = false;
        if (vars->tpVec3 == NULL) {
            gGlobals.screenFadeMode = ScreenFade_In;
            gGlobals.screenFadeSpeed = 1.0f / 15;
            // PORT (O2): a door of the map (a cell crossing has an offset; a load, a warp or a fall's rescue
            // uses loadgame_tp_obj: none of them is a door)
            if (vars->teleVox != &loadgame_tp_obj) Port_AutosaveRequest("door");
        }
        s16 map = gGlobals.gameVars.mapDatA;   // (read once)
        if (map == 0) overworldToOverworld = vars->teleVox->teleport.MapDatA == 0;
        Gsprintf("pZ->map: %d\npT->map: %d\ndoReset: %d - %d\n", map,
                 vars->teleVox->teleport.MapDatA, overworldToOverworld, 0);
        N64PRINT(gGlobals.text);
        TeleportPlayer(player, vars->teleVox, vars->tpVec3);
        vars->teleVox = NULL;
        vars->tpVec3 = NULL;
        if (!gExpPakFlag && overworldToOverworld && retailTpFlag) {
            no_ExpPak_memcheck_flag = 1;
            gFreeZoneEngineTimer = 3;
            gZoneMemCheckCooldown = 0;
        }
        retailTpFlag = 0;
    }
    some_zoneDat_func();
    ZoneDat *center = &vars->ZoneDatMtx[1][1];   // (the cell the player is in)
    if (gPlayerRenderTimer) {
        gPlayerRenderTimer -= iDelta;
        if (gPlayerRenderTimer < 0) gPlayerRenderTimer = 0;
    }
    if (vars->gamemodeType != GameMode_Title) ProcessPlayers(&vars->playerHandler, delta);
    if (player && vars->gamemodeType == GameMode_Trek) { // save the position every 2 seconds
        vars->savePosTimer -= iDelta;
        if (vars->savePosTimer <= 0) {
            bool save = true;
            vec3f *position = &player->collision.pos;
            vars->savePosTimer = 120;
            mapFloatDat *nearest = FindSavedPosition(position, vars->mapShort1, vars->mapShort2,
                                                vars->mapDatA, 1);
            if (nearest && Vec3Dist(&nearest->playerVec3, position) < 10.0f) save = false;
            if (save) {
                SaveEngineZone(player, &vars->MapFloatDats[vars->mapDatFloatInd]);
                vars->mapDatFloatInd = (vars->mapDatFloatInd + 1) % 15;
            }
        }
    }
    if (vars->gamemodeType != GameMode_Title) ProcessScriptCamera(&gGlobals.scene.scriptcamera, (float)delta);
    if (Vec3Dist(&vars->camera.pos, &vars->camera.aim) < 0.05) {
        // PORT FIX: the camera a little back from what it looks at, for this frame's picture (the original stopped the game:
        // "SceneSetCameraLookAt: Focus, and Camera at same Spot!"). Seen when a talk's shots miss their points.
        static u32 told = 0;
        if (told++ < 5) Port_Log("camera: on the spot it looks at (%.2f, %.2f, %.2f): a step back", vars->camera.aim.x, vars->camera.aim.y, vars->camera.aim.z);
        vars->camera.pos.x = vars->camera.aim.x + 0.5f;
        vars->camera.pos.y = vars->camera.aim.y + 0.25f;
        vars->camera.pos.z = vars->camera.aim.z + 0.5f;
    }
    vec3f view;   // PORT (U35f, B89): indoors the view short of the walls, over the head when close
    Port_CameraViewPos(&vars->camera, (float)delta, &view);
    SceneSetCameraLookAt(center->sceneDat0x4, view.x, view.y, view.z, vars->camera.aim.x, vars->camera.aim.y,
                         vars->camera.aim.z);
    Port_MouseBattleCamera(center->sceneDat0x4, &view, &vars->camera.aim);   // PORT (U46e): where the fighters are on screen
    if (vars->gamemodeType != GameMode_Title) g = Sky::RenderSky(g, delta);
    if (gGlobals.sky.Type == SkyTypeOutdoor) {
        g = Skyobjects::Render(g);
        g = Clouds::Render(g);
    }
    Gsprintf("RenderZones");
    if (player) RenderZones(&g, &player->collision.pos, delta);
    else RenderZones(&g, &vars->camera.aim, delta);
    if (vars->gamemodeType != GameMode_Title) g = renderPlayers(&vars->playerHandler, g, delta, false, false);
    Gsprintf("RenderTransZones");
    renderTransZones_(&g);
    RenderTransZones__(&g);
    gGlobals.text[0] = '\0';
    if (vars->gamemodeType != GameMode_Title)
        Particle::ProcessAndRenderParticleHead(&g, &vars->particleHead, &vars->camera.rotation, delta,
                                               Graphics::GetBufferChoice(), true);
    if (player) ProcessAudioBubbles(&gGlobals.SFXStruct, &player->collision.pos, delta);
    Weather::ProcessWeather(&vars->weather, delta);
    DymanicLightTimers(&vars->DynamicLights, delta);
    Gsprintf("End Zone Engine Frame");
    *GG = g;
}
