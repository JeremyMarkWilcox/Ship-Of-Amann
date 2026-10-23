// The combat camera.
// Code: src/combat/CombatCamera.cpp

#pragma once

#include "gameclasses/PlayerData.h"
#include "engine/camera/Camera.h"

extern playerData* camera_PlayerData_A;
extern playerData* camera_PlayerData_B;
extern u16 camera_PlayerData_flag;
extern u16 gCameraCombatStartFlag;
extern u16 combatCameraFlag2;
extern float FLOAT_800f1de0;
extern s16 SHORT_800f1de4;

void set_camera_playerdata_focus(playerData *a, playerData *b);
void clear_camera_playerdata_focus(void);
void camera_collision_far(vec3f *a,vec3f *b);
void combat_camera_func(Camera_struct *cam, Borg9Data *map);
void calc_camera_playerdata_focus(Camera_struct *camera, float height);
u32 FindNearestEnemy(PlayerHandler *handler, playerData *actor, vec3f *pos);
void CameraBehindActor(PlayerHandler *handler, playerData *actor, vec3f *pos, Camera_struct *cam, u16 now);
void processCombatCamera(PlayerHandler *handler);
