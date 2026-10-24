// Map object behaviour: chests, doors, traps, teleporters, lights and monster parties.
// Code: src/world/ObjectJumpTables.cpp, src/world/Light.cpp, src/world/ChestBoom.cpp, src/world/VoxObjects.cpp, src/world/ZoneEngine1.cpp, src/world/Lockpick.cpp

#pragma once

#include "gameclasses/PlayerData.h"
#include "borg/n64Borg.h"
struct ParticleHeadStruct;
struct ParticleEmmiter;
struct Wanderer;

// header for funcs used by Voxel Objects

//voxObjects.cpp
void set_ranger_float(void);
u8 VoxelObjectIsVisible(voxelObject* vox, Borg9Data* map);
void set_refObj_flag(voxelObject* vox);
void VoxelObjects_Activate(Borg9Data *dat,u8 index);
void SetVoxelActive(voxelObject *a,bool b); // (no andi 0xFF in the ROM: not a u8)

//objectJumpTables.cpp

void replace_container_voxel(voxelObject*cont,u16 index,Borg9Data*map);
void play_countainer_sound(voxelObject*cont,Borg9Data*map);
void open_explosive_chest(voxelObject*cont,Borg9Data*map);
void NOOP_tp(voxelObject *v); // teleporter_func passes the door (unused)
void run_voxelFuncs0(voxelObject*v,u16 A, u32 B);
u8 run_voxelFuncs2(voxelObject *v,Borg9Data*map);
u8 Voxel_CheckProc(voxelObject *v,playerData *p);
void Voxel_func_NOOP(voxelObject* v,u16 A, u16 B);
u8 teleport_trap(voxelObject* v);
void teleporter_func(voxelObject* v,u16 A, u16 B);
void get_loot_reagent(voxelObject* v,container_Dat * cont);
void loot_func(voxelObject *v,u16 A, u16 B);
void monsterpary_func(voxelObject *v,u16 A,u16 B);
void trigger_vobject_func(voxelObject *v,u16 A,u16 B);
void savepoint_func(voxelObject *v,u16 A,u16 B);
u8 vobject_pause_check(void);
void dialouge_vobject_func(voxelObject *v,u16 A,u16 B);
u8 check_reference_object(voxelObject *v,Borg9Data* map);
u8 scene_object_check(voxelObject *v,Borg9Data* map);
u8 exploding_container_sub(voxelObject* v,Borg9Data *map);
u8 exploding_container_check(voxelObject *v,Borg9Data *map);
u8 TP_lock_secret_check(voxelObject* v,Borg9Data* map);
u8 some_monster_check(voxelObject *v,Borg9Data* map);
u8 some_trigger_check(voxelObject *v,Borg9Data* map);
u8 some_dialouge_trigger_check(voxelObject *v,Borg9Data*map);
u8 savepoint_appear_check(voxelObject *v,Borg9Data*map);
u8 container_obj_check(voxelObject* v,playerData *arg1);
u8 IsPointInVoxel(voxelObject *v,vec3f *arg1);
u8 Teleporter_DistCheck(voxelObject* v,playerData *arg1,bool istrue);
u8 teleporter_obj_check(voxelObject* v,playerData *arg1);
u8 monsterparty_obj_check(voxelObject* v,playerData *arg1);
u8 trigger_obj_check_prox(voxelObject *v, playerData *arg1, bool checkDist);
u8 trigger_obj_check(voxelObject *v,playerData *arg1);
u8 dialouge_trigger_check(voxelObject *v,vec3f *arg1,bool getProx);
u8 dialoug_obj_func(voxelObject *v,playerData *arg1,u8 unused); // dialoug_obj_check passes a 3rd argument (1)
u8 dialoug_obj_check(voxelObject* v,playerData *arg1);
u8 savepoint_prox_check(voxelObject *v,playerData *arg1);
u8 VoxelObj_Ret0(voxelObject *v,playerData *arg1);
void render_container(voxelObject* v, Borg9Data *map);
void set_container_obj_visible(voxelObject* v, Borg9Data *map);
BaseWidget* textbox_func_AB(BaseWidget* self, BaseWidget *w);
BaseWidget* secretdoor_widget_AB(BaseWidget* self, BaseWidget *w);
BaseWidget* TrekTextPopup(const char* txt);
u8 container_open_check(u16 flag);
u8 container_explode_check(u16 flag);
u8 Teleport_lock_check(u16 flag);
u8 teleport_trap_check(u16 flag);
u8 teleport_secret_check(u16 flag);
u8 IsObjectShown(u16 flag, u32 bits);
u8 trigger_event_flag_check(u16 eFlag,u16 vFlag,u16 mask);
void ref_obj_bitmask_flag(u16 flag, u16 bits, u16 mask);
u8 IsUnfoundSecretDoor(voxelObject* v);
void secret_door_func(voxelObject* v);

u16 FindUsableWanderer(Wanderer **w);
float func_checking_monsterparty(voxelObject *v,vec3f *pos);
void Voxel_Get2DPos(voxelObject *v,vec2f *pos);
void obj_ref_func(void);

// (types from the Rev 1 ROM: signed lifespans, u16 flags)
void chest_explode_particles(voxelObject *chest,float height,vec4f *color,s16 lifespan,s16 texture,s16 count
               ,float velLo,float velHi,float gravity,u16 addLight);
void SmokeUnusedPartFuncB(ParticleHeadStruct* head, ParticleEmmiter* emmi);
void SmokeUnusedPart(voxelHeader* vox, vec3f *vel, vec4f *color, float maxHeight, s16 lifespan, s16 texture, float rise);
void EmberBurstTick(ParticleHeadStruct* head, ParticleEmmiter* emmi);
ParticleEmmiter *
StartEmberBurst(vec3f *pos, s16 lifespan, s16 texture, s16 count, s16 emberLife, float grow, vec4f *colorStart, vec4f *colorEnd, vec4f *colorRandom, vec3f *vel, vec3f *unused); // callers pass an 11th vector it never reads
void alloc_explosion_light(vec3f* pos, float size, s16 lifespan, u16 moving);
void EmberTrail(vec3f* pos, vec2f* dir, s16 lifespan);
void UNK_NOOP(void *unusedA,u16 unusedB);
void ShiftAllParticles(ParticleHeadStruct* head, vec3f* delta);


void lockpicking_check(voxelObject *v);
BaseWidget * lockpicking_widget_ABfunc(BaseWidget *b0,BaseWidget *b1);

//light.cpp

void InitLight_(voxelObject* vox,vec3f *pos,float size,u16 type,float f1,Color32 colB,Color32 colC);
void color_magnitude(Color32 *cols,Color32 *out,float amp);
float WrapIntoRange(float x,float y);
void color_XOR(Color32 *colA,Color32 *colB);
void tint_color_with_screenfade(Color32 *col,float fade);
void SetVoxelObjFlags(voxelObject* v,u16 flags);
void ClearVoxelObjFlags(voxelObject* v,u16 flags);
void InitLight(SceneData *scene,Borg9Data *borg9,vec3f *pos,voxelObject *lightObj,s16 count,s16 delta);
void light_init_func(playerData *player,SceneData *scene,s16 delta);
void passto_initLight(SceneData *scene,Borg9Data *map,voxelObject *obj,s16 delta);
void passto_InitLight_2(DynamicLightHead *head,SceneData *scene,vec3f *pos,s16 delta);
void init_dynamic_light(DynamicLightHead *head);
void dynamic_lights_free_all(DynamicLightHead *head);
voxelObject*  AllocDynamicLight(DynamicLightHead *head,s16 lifespan,vec3f *pos,float size,u16 type,
                 float f1,Color32 colb,Color32 colc); // colours by value (copied with lwl/lwr in the callers)
void FreeDynamicLight(DynamicLightHead *head,s16 index);
void DymanicLightTimers(DynamicLightHead *head,s16 delta);

voxelObject* GetVoxelFromObjectLink(Borg9Data* map, voxelObject* v, u16 type);
void ProcessVoxelObjects(playerData* player);

typedef void (*VoxelUse)(voxelObject*,u16,u16);
typedef u8 (*VoxelProx)(voxelObject*,playerData*);
typedef u8 (*VoxelFunc2)(voxelObject*,Borg9Data*);

extern VoxelUse gVoxelUseFuncs[];
extern VoxelProx gVoxelProxFuncs[];
extern VoxelFunc2 gVoxelFuncs2[];
extern float RangerIngredientFloat;
extern u32 pad800e8f04; //4 bytes between global vars. unused.
extern u32 only_TP_active; //disables any non-teleporting map objects if set. still in retail game
extern u32 teleportTimestamp;
