// The zone engine: loading the map cells around the player and drawing them.
// Code: src/world/ZoneEngine.cpp, src/game/Camp.cpp

#pragma once

#include "borg/SceneData.h"
#include "world/borgMaps.h"
struct playerData;
struct collisionSphere;
struct mapFloatDat;
class BaseWidget;

struct ZoneDat {
    int borg5_ID;
    SceneData *sceneDat0x4;
    u32 borg9_id;
    Borg9Header *mapPointer;
    u32 borg5_ID2;
    SceneData *SceneDat0x14;
    u32 MapTally;
    u8 alpha;
    u8 index; /* BCD of mtxIndex */
    u8 flag;
    u8 unk1f;
};

enum MemCheckType{
    MEMCHECK_Borg7,
    MEMCHECK_SceneObj,
    MEMCHECK_Sound,
    MEMCHECK_MapSceneA,
    MEMCHECK_MapSceneB,
};

#define ZoneCenter 0x11 //BCD index of MapZoneData[1][1]

#define MAPCENTER gGlobals.gameVars.ZoneDatMtx[1][1]

extern s16 gPlayerRenderTimer;
extern s32 FreeZoneEngineTimestamp;
extern s32 handeZoneEngineTimestamp;
extern u16 engineZone_flag;
#if DEBUGVER
extern u16 gLoadOneZone; //Will force only the center map chunk to load.
extern u16 gSceneBoulder; // will replace "Scene" voxels with a boulder if set.
extern u16 voxel_index;
#endif 
extern u16 voxel_counter;
extern u32 initZoneTimestamp;
extern u16 gZoneAudioReload;   // set after a Theatre-menu replay: re-add the map cells' sound objects once
extern u16 gFreeActorsCooldown;    // frames until FreeActorsIfLowMemory may free the actors again
extern u16 no_ExpPak_memcheck_flag;
extern u16 no_TP_vec3;
extern u16 gFreeZoneEngineTimer;
extern u16 gZoneMemCheckCooldown;  // frames until ShouldFreeZoneEngine may ask to free the zone engine again
extern char** ground_labels;
extern u8 EnvPropBools[][2];
#if DEBUGVER
extern u16 voxel_index_number;
extern s16 voxel_index_timer;
extern voxelObject* voxel_index_pointer;
#else
extern u16 retailTpFlag;
#endif

extern voxelObject bss_tele_obj;
extern vec3f vec3_800f5210;
extern voxelObject loadgame_tp_obj;


//Camp.cpp

void checking_camping_safety();
void dialoug_ref_obj_func();
void SetWidgetBounds(BaseWidget *w,u16 x0,u16 y0,u16 x1,u16 y1);
u8 isCampfireScene(u32 b13ID);
u8 Camp_CheckDialougFlags(u16 flag);
void campfire_func();

//ZoneEngine.cpp 

u8 FreeActorsIfLowMemory();
mapFloatDat* FindSavedPosition(vec3f *position,s16 cellX,s16 cellY,s16 mapDatA,u16 nearest);
u8 ShouldFreeZoneEngine();
u8 NoExpPak_memCheck(u16 x);
void InitEnvProps();
void FreeEnvProps();
void attachPhysicsProperties(Borg9Data *b9);
Borg9Data * GetCollisionZone(u8 x);
void set_teleport_pointer(voxelObject *tp);
void set_teleport_obj_A(s16 mapA,s16 Short1,s16 Short2,vec3f *pos);
void set_teleport_obj_loadgame(s16 mapA,s16 Short1,s16 Short2,vec3f *pos);  // s16: passed unmasked
void check_trigger(collisionSphere *sphere,borg9_phys *phys);
void SetZoneDatIndex(ZoneDat *dat,s16 row,s16 column);
void SetZoneDatIndices();
void Zonedat_clear(ZoneDat *cell,u16 freeScenes,u16 keepMap);
void ofunc_zoneengine_free();
void move_zonedat(ZoneDat old[3][3],ZoneDat *cell);
void checkToggleZoneScene(ZoneDat *cell);
void MakeGameZoneNames(s16 cellX,s16 cellY);
void ZoneMoveSceneDat(SceneData *scene,u8 index);
void zonedat_clear_all();
void FreeZoneEngineMemory();
void loading_map_data(ZoneDat *cell);
void loadGameBorgScenes(s16 ShortA,s16 ShortB);
void ApplyZoneVelocity(vec3f *v,playerData *player);
voxelObject * FindReferncePoint(Borg9Data *map,u16 id);
voxelObject * get_map_referencepoint(Borg9Data *map,u16 id);
voxelObject * FindReferncePointName(Borg9Data *map,char *name,bool cantFail);
u32 get_zoneDatByte(s16 cellX,s16 cellY,u32 index);
void set_playerdata_zoneDatByte(s16 cellX,s16 cellY);
void some_zoneDat_func();
void TeleportPlayer(playerData *player,voxelObject *tp,vec3f *offset);
void ConfirmPlayerWithinZone(playerData *player,Borg9Data *map);
SceneData * load_borg_5_func(u32 b5);
void SetSceneColors(SceneData *scene,u8 alpha,u8 tint,u32 col);
u8 get_scene_obj_proximity(vec2f *obj,vec2f *cam,vec2f *aim,float *outx,float *outy);
void NoExpPak_ClearSceneVoxelIndex(Scene_obj_dat *scene,u16 index);
void NoExpPak_ClearSceneVoxel(Scene_obj_dat *scene);
Gfx * RenderVoxelScenes(Gfx *gfx,Borg9Data *borg9,vec3f *v3,s16 secX,s16 secY,float posx,float posz);
Gfx * RenderVoxelScenesList(Gfx *gfx,Borg9Data *borg9,vec3f *v3,CollideSection *section,float posx,float posz);   // PORT (N1)
void RenderZones(Gfx **GG,vec3f *pos,s16 delta);
void RenderTransZones__(Gfx **GG);
void renderTransZones_(Gfx**GG);
void mapFloatDat_copy(mapFloatDat *pos);
void InitZoneEngine(s16 mode,s16 restore);
void SaveEngineZone(playerData *player,mapFloatDat *saved);
void clear_music_values(u16 ClearAll);
void clear_music_no_expPak();
void update_BGM_();
void FreeZoneEngine(u16 keepMusic);
#if DEBUGVER
void ClearVoxelFlags(Borg9Data *map);
void VoxelIndexPosition(s16 delta,playerData *player);
#endif
void handleZoneEngineFrame(Gfx **GG,s16 delta,playerData *player);
