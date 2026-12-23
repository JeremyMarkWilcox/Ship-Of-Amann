// =============================================================================
// Engine: camera voxels and script cameras
//
// A camera voxel is a map object that takes over the camera while the player
// (or another point) is inside it: it can move the camera's position and/or
// aim from where they are to a new place (instantly, by panning, or along a
// sine or quarter-circle curve), make the camera track the player, change
// its distance or pitch. Dialogue scripts create such cameras too (script
// cameras, up to 8, each with a timer). This file also gives the camera to
// a player character and moves the whole camera by a velocity.
// (The original file name was ./src/playerCamera.cpp.)
//
// Used by: the zone engine (voxel objects), dialogue scripts, the player.
//
// ROM: 0x16870-0x17700 (Rev 1); yaml name "cameraVoxel"
// BUILD: cameraVoxel 16870
// All 16 functions match.
// Data: cameraVoxelPointer, cameraVec3Ptr and camera_dat belong to this file,
//   but build_rom.sh can't place .data yet; they are only declared here.
// =============================================================================

#include "port/port_log.h"   // PORT (U26)
#include "engine/camera/Camera.h"
#include "globals.h"
#include "engine/heapN64.h"
#include "lib/stringN64.h"
#include "engine/crash.h"
#include "dialogue/dialoug.h"
#include "game/game.h"
#include "world/ZoneEngine.h"
#include "ui/GuiAnimation.h"

#define FILENAME "./src/playerCamera.cpp"

// Let a camera voxel steer the camera around `pos` for 60 frames (or stop, if NULL).
void set_camera_voxel_pointer(voxelObject* vox, vec3f* pos) {
    cameraVoxelPointer = vox;
    cameraVec3Ptr = pos;
    camera_dat = 60;
    if (vox == NULL) camera_dat = 0;
}

// Stop the voxel camera.
void clear_camera_voxel_pointer(void) {
    cameraVoxelPointer = NULL;
    cameraVec3Ptr = NULL;
    camera_dat = 0;
}

// Set up the game camera and empty its list of positions.
void passto_camera_init(Camera_struct* cam, Borg9Data* map, vec3f* pos, u16 mode) {
    Camera::Init(cam, map, pos, mode);
    gGlobals.gameVars.camPtrArraySize = 0;
}

// The camera follows no player character.
void ClearPlayerCamFocus(void) {
    PHANDLE.cameraFocus = -1;
}

// Take the camera away from a player character.
void TakeCameraFromPlayer(playerData* player) {
    PlayerHandler* handler = &PHANDLE;
    if (player->flags & ACTOR_ISPLAYER) {
        Actor::UnsetFlag(player, ACTOR_ISPLAYER);
        handler->cameraFocus = -1;
        ClearPlayerCamFocus();
    }
}

// Make the camera follow a player character.
void GiveCameraToPlayer(playerData* player) {
    PlayerHandler* handler = &PHANDLE;
    Camera_struct* camera = &gCamera;
    if (player == NULL) CRASH("GiveCameraToPlayer", "Player Pointer is NULL!");
    if (handler->cameraFocus != -1) TakeCameraFromPlayer(handler->combatActors + handler->cameraFocus);
    camera->borg_9 = GetCollisionZone(player->zoneDatByte);
    camera->yaw = 0.0f;
    camera->pitch = camera->pitchDefault;
    Actor::SetFlag(player, ACTOR_ISPLAYER);
    handler->cameraFocus = player->ID;
}

// Move the whole camera (all its positions) by `vel`.
void Camera::ApplyVelocity(Camera_struct* cam, vec3f* vel) {
    cam->collide.pos.x += vel->x;
    cam->collide.pos.y += vel->y;
    cam->collide.pos.z += vel->z;
    cam->pos.x += vel->x;
    cam->pos.y += vel->y;
    cam->pos.z += vel->z;
    cam->aim.x += vel->x;
    cam->aim.y += vel->y;
    cam->aim.z += vel->z;
    cam->posTarget.x += vel->x;
    cam->posTarget.y += vel->y;
    cam->posTarget.z += vel->z;
    cam->aimTarget.x += vel->x;
    cam->aimTarget.y += vel->y;
    cam->aimTarget.z += vel->z;
    cam->restPoint.x += vel->x;
    cam->restPoint.y += vel->y;
    cam->restPoint.z += vel->z;
}

// Add a position to the camera's list.
void Camera::AddPosToList(vec3f* pos) {
    gGlobals.gameVars.camPtrArray[gGlobals.gameVars.camPtrArraySize++] = pos;
}

// Copy the camera's aim or position (whichever `flags` says) into `out`.
void Camera::CopyPosAim(Camera_struct* cam, u16 flags, vec3f* out) {
    if (flags & CamOBJ_CopyAim) Vec3Copy(&cam->aim, out);
    if (flags & CamOBJ_CopyPos) Vec3Copy(&cam->pos, out);
}

// Set the camera's aim or position (whichever `flags` says) to `v`.
void Camera::CopyPosAim2(Camera_struct* cam, u16 flags, vec3f* v) {
    if (flags & CamOBJ_CopyAim) Vec3Copy(v, &cam->aim);
    if (flags & CamOBJ_CopyPos) Vec3Copy(v, &cam->pos);
}

#define PI_F 3.141593f
// Half of PI_F, as a double (the ROM's constant is the float PI_F / 2 widened; GuiAnimation.h's
// HALF_PI has slightly different low bits)
#define HALF_PI ((double)(PI_F / 2))

// Run a camera voxel for this frame, if `target` (usually the player) is inside it.
void processVoxelCamera(vec3f* target, voxelObject* vox, Camera_struct* cam, float delta) {
    vec3f v;
    STACK_PAD(v);
    vec3f step;
    STACK_PAD(step);
    vec3f aimAt;
    STACK_PAD(aimAt);
    bool moving = false;  // still away from the end point
    bool done = false;    // the move is finished
    voxelCamera* camVox = &vox->camera;

    if (vox->header.type == VOXEL_Camera && vox->header.timestamp < gGlobals.ticker
        && (vox->header.Bitfeild & VOXEL_Active) && !(Vec3Dist(target, &vox->header.pos) > vox->header.size)) {
        if (gGlobals.gameStateA == GameStateA_Dialog && (camVox->CameraFlags & CamObj_M001f))
            gGlobals.scene.scriptcamera.counter0++;
        if (camVox->CameraFlags & (CamOBJ_CopyPos | CamOBJ_CopyAim)) {
            Camera::SetMode(cam, 2);
            // just entered: start a new move from where the camera is (from vec3_b to vec3_C)
            if (camVox->timestamp < gGlobals.ticker) {
                Camera::CopyPosAim(cam, camVox->CameraFlags, &v);
                Vec3Copy(&v, &camVox->vec3_b);
                // PORT FIX: a point the map doesn't have: the camera stays where it is (the original read its place at NULL:
                // a crash here)
                voxelObject* point = camVox->refpoint_ID ? FindReferncePoint(gGlobals.gameVars.borg9DatPointer, camVox->refpoint_ID) : NULL;
                if (camVox->refpoint_ID && !point) {
                    Port_Log("camera: reference point %u isn't on this map (region %d, cell (%d, %d)): the camera stays",
                             camVox->refpoint_ID, gGlobals.gameVars.mapDatA, gGlobals.gameVars.mapShort1, gGlobals.gameVars.mapShort2);
                    Vec3Copy(&v, &camVox->vec3_C);
                } else if (point) {
                    Vec3Copy(&point->header.pos, &camVox->vec3_C);
                } else {
                    Vec3Copy(target, &camVox->vec3_C);
                    if (gPlayer) camVox->vec3_C.y -= gPlayer->scaleRad;
                    else camVox->vec3_C.y -= 0.5;
                    if (isDialougeMode()) camVox->vec3_C.y += 0.5;
                    else camVox->vec3_C.y += cam->camHeight;
                }
                camVox->moveProgress = 0.0f;
                if (camVox->CameraFlags & CamOBJ_TrackOn) {
                    aimAt = *target;
                    aimAt.y += cam->camHeight;
                    Camera::SetAim(cam, &aimAt);
                }
                if (camVox->CameraFlags & CamOBJ_MoveCut) {
                    Vec3Copy(&camVox->vec3_C, &camVox->vec3_b);
                    Camera::CopyPosAim2(cam, camVox->CameraFlags, &camVox->vec3_C);
                }
                if (camVox->CameraFlags & CamOBJ_MovePan) {
                    // from now on vec3_b holds the pan's speed per frame
                    Vec3Sub(&v, &camVox->vec3_C, &camVox->vec3_b);
                    Vec3Scale(&v, Vec3Normalize(&v) / camVox->vec3_A.z);
                    Vec3Copy(&v, &camVox->vec3_b);
                    camVox->moveProgress = camVox->vec3_A.z;
                }
            }
            // (written this way to match the original: the pointers set only here, which
            // decides the registers of the timestamp test above)
            vec3f* from = &camVox->vec3_b;
            vec3f* to = &camVox->vec3_C;
            if (Vec3Dist(from, to) > 0.5) moving = true;
            if (!(camVox->CameraFlags & CamObj_M001f)) moving = false;
            if (camVox->CameraFlags & CamOBJ_MovePan) {
                if (camVox->moveProgress > 0.0f) {
                    camVox->moveProgress -= delta;
                    Camera::CopyPosAim(cam, camVox->CameraFlags, &v);
                    Vec3Copy(from, &step);
                    Vec3Scale(&step, delta);
                    Vec3Sum(&v, &v, &step);
                    Camera::CopyPosAim2(cam, camVox->CameraFlags, &v);
                } else if (moving) done = true;
            }
            if (camVox->CameraFlags & CamOBJ_MoveSine) {
                if (camVox->moveProgress < PI_F) {
                    camVox->moveProgress += PI_F / camVox->vec3_A.z * delta;
                    if (camVox->moveProgress > PI_F) camVox->moveProgress = PI_F;
                    Vec3Sub(&v, to, from);
                    float length = Vec3Normalize(&v);
                    Vec3Scale(&v, -(length * ((__cosf(camVox->moveProgress) - 1.0f) * 0.5f)));
                    Vec3Sum(&v, &v, from);
                    Camera::CopyPosAim2(cam, camVox->CameraFlags, &v);
                } else if (moving) done = true;
            }
            if (camVox->CameraFlags & CamOBJ_0008) {
                if (camVox->moveProgress < HALF_PI) {
                    camVox->moveProgress = camVox->moveProgress + HALF_PI / camVox->vec3_A.z * delta;
                    if (camVox->moveProgress > HALF_PI) camVox->moveProgress = (float)HALF_PI;
                    Vec3Sub(&v, to, from);
                    float length = Vec3Normalize(&v);
                    Vec3Scale(&v, length * (1.0f - __cosf(camVox->moveProgress)));
                    Vec3Sum(&v, &v, from);
                    Camera::CopyPosAim2(cam, camVox->CameraFlags, &v);
                } else if (moving) done = true;
            }
            if (camVox->CameraFlags & CamOBJ_0010) {
                if (camVox->moveProgress < HALF_PI) {
                    camVox->moveProgress = camVox->moveProgress + HALF_PI / camVox->vec3_A.z * delta;
                    if (camVox->moveProgress > HALF_PI) camVox->moveProgress = (float)HALF_PI;
                    Vec3Sub(&v, to, from);
                    float length = Vec3Normalize(&v);
                    Vec3Scale(&v, length * __sinf(camVox->moveProgress));
                    Vec3Sum(&v, &v, from);
                    Camera::CopyPosAim2(cam, camVox->CameraFlags, &v);
                } else if (moving) done = true;
            }
            if (done) camVox->timestamp = 0;
        }
        if (camVox->CameraFlags & CamOBJ_TrackOn) {
            Vec3Copy(target, &cam->aimTarget);
            cam->aimTarget.y += cam->camHeight;
            Camera::AdjustAim(&cam->aim, &cam->aimTarget, 24.0f, delta, 0.25f);
        }
        if (camVox->CameraFlags & CamOBJ_0100) {
            float distance = camVox->vec3_A.y;
            cam->distance = distance;
            if (distance < cam->distanceMin) cam->distance = cam->distanceMin;
            cam->distanceTimer = 30;
        }
        if (camVox->CameraFlags & CamOBJ_0200) {
            cam->pitch = camVox->vec3_A.x;
            Camera::SetRestPoint(cam, target);
        }
        if (camVox->CameraFlags & (CamOBJ_CopyPos | CamOBJ_CopyAim)) Camera::Orient(cam);
        camVox->timestamp = gGlobals.ticker + 2;
    }
}

// Set up the 8 script cameras.
void InitScriptCameras(ScriptCamera_struct* sc) {
    if (sc->dataActive) CRASH("InitScriptCameras", "Data already Active\n");
    sc->dataActive = true;
    ALLOCS(sc->cameras, 8 * sizeof(ScriptCam), 567);
    sc->cameraCount = 0;
    for (s16 i = 0; i < 8; i++) {
        CLEAR(&sc->cameras[i]);
        sc->cameraIndecies[i] = i;
        sc->cameras[i].index = i;
    }
}

// Stop and free the script cameras.
void FreeScriptCameras(ScriptCamera_struct* sc) {
    if (!sc->dataActive) CRASH("FreeScriptCameras", "Data is not Active!\n");
    for (s16 i = 0; i < 8; i++) freeScriptCamera(sc, &sc->cameras[i]);
    sc->dataActive = false;
    FREE(sc->cameras, 601);
}

// Start a script camera for `time` frames.
ScriptCam* AllocScriptCamera(ScriptCamera_struct* sc, s16 time) {
    if (sc->cameraCount >= 7) {   // PORT (U26, the dialogue tour DL-04): all seven in use: the one nearest its end
        ScriptCam* old = NULL;    // goes (the game stopped with "No Free Cameras!" at an eighth: Baird's rhyme, two answers of its
        for (int i = 0; i < 8; i++)   // first node, allocate eight in one frame: a line of two camera commands into a
            if (sc->cameras[i].active && (!old || (s16)sc->cameras[i].timer < (s16)old->timer)) old = &sc->cameras[i];   // node of three options with two each)
        if (old) {
            Port_Log("script camera: all 7 in use: camera %u (%d frames left) retired for the new one", old->index, (s16)old->timer);
            freeScriptCamera(sc, old);
        }
    }
    ScriptCam* cam = &sc->cameras[(u16)sc->cameraIndecies[sc->cameraCount++]];
    if (sc->cameraCount > 7) CRASH("AllocScriptCamera", "No Free Cameras!\n");
    u16 index = cam->index;
    CLEAR(cam);
    cam->active = true;
    cam->timer = time;
    cam->voxel.header.type = VOXEL_Camera;
    cam->voxel.camera.vec3_A.z = time;
    cam->voxel.header.Bitfeild = VOXEL_Active;
    cam->index = index;
    cam->voxel.header.size = 1000.0f;
    return cam;
}

// Stop a script camera.
void freeScriptCamera(ScriptCamera_struct* sc, ScriptCam* cam) {
    if (cam->active) {
        if (cam->flag & 1) ClearPlayerCamFocus();
        sc->cameraIndecies[--sc->cameraCount] = cam->index;
        cam->active = false;
        if ((cam->flag & 2) && sc->cameraCount == 0) ClearPlayerCamFocus();
    }
}

// Run the script cameras and the voxel camera for this frame.
void ProcessScriptCamera(ScriptCamera_struct* sc, float delta) {
    vec3f aimAt;
    STACK_PAD(aimAt);
    u16 last = sc->counter0;
    sc->counter0 = 0;
    sc->counter1 = last;
    if (sc->dataActive) {
        for (s16 i = 0; i < 8; i++) {
            ScriptCam* cam = &sc->cameras[i];
            if (cam->active) {
                if (gGlobals.gameStateA == GameStateA_Dialog) sc->counter0++;
                vec3f* target = cam->aim;
                if (target) {
                    Vec3Set(&aimAt, target->x, target->y + cam->height, target->z);
                    target = &aimAt;
                }
                processVoxelCamera(target, &cam->voxel, &gCamera, delta);
                cam->timer -= (s32)delta;
                if ((s16)cam->timer <= 0) freeScriptCamera(sc, cam);
            }
        }
        if (gTrekStateAfterFade != -1) camera_dat = 0;
        if (camera_dat) {
            camera_dat -= (s32)delta;
            if (camera_dat < 0) camera_dat = 0;
            if (cameraVoxelPointer) processVoxelCamera(cameraVec3Ptr, cameraVoxelPointer, &gCamera, delta);
        }
    }
}
